#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

mkdir -p test-mix/tmp
tmp=test-mix/tmp
cleanup() {
  rm -f "$tmp/test-emulator" "$tmp/test-program.mixal" "$tmp/test-output" \
    "$tmp/test-error" "$tmp/test-expected" "$tmp/test-actual"
}
trap cleanup 0
${CXX:-c++} -std=c++17 -O2 ../mix.cc -o "$tmp/test-emulator"
sh test-mix/run-script.sh

check_image() {
  if ! awk '
    NR == 1 { if ($1 != "ORIG") exit 1; location = $2; next }
    /^\*/ || /^[[:space:]]*$/ { next }
    /^[[:space:]]/ { op = $1; arg = $2 }
    !/^[[:space:]]/ { op = $2; arg = $3 }
    op == "END" { ended = 1; exit }
    op == "EQU" { next }
    op == "ORIG" {
      if (arg !~ /^\*\+[0-9]+$/) exit 1
      location += substr(arg, 3)
      next
    }
    { location++ }
    END { if (!ended || location != 4000) exit 1 }
  ' "$tmp/test-program.mixal"; then
    echo "generated program image does not end at word 3999" >&2
    exit 1
  fi
}

run() {
  name=$1
  expected=$2
  input=${3-"A MIX TEST"}
  source=${4-"test-mix/$name.c"}
  run_timeout=${5-10}
  expected_status=${6-0}
  [ "$expected" != 'MIX ERROR' ] || expected_status=1
  for opt in ${7-default -O1 -O2}; do
    if [ "$opt" = default ]; then
      ./mixcc "$source" > "$tmp/test-program.mixal"
    else
      ./mixcc "$opt" "$source" > "$tmp/test-program.mixal"
    fi
    check_image
    status=0
    printf '%s\n' "$input" |
      timeout "$run_timeout" "$tmp/test-emulator" "$tmp/test-program.mixal" > "$tmp/test-output" 2> "$tmp/test-error" || status=$?
    if [ "$status" -ne "$expected_status" ]; then
      echo "$name ($opt): expected exit status $expected_status, got $status" >&2
      cat "$tmp/test-error" >&2
      exit 1
    fi
    if [ -s "$tmp/test-error" ]; then
      cat "$tmp/test-error" >&2
      exit 1
    fi
    printf '%s\n' "$expected" > "$tmp/test-expected"
    if ! cmp -s "$tmp/test-expected" "$tmp/test-output"; then
      echo "$name ($opt): unexpected output" >&2
      cat "$tmp/test-output" >&2
      exit 1
    fi
  done
}

reject() {
  name=$1
  message=$2
  if ./mixcc "test-mix/$name.c" > "$tmp/test-output" 2> "$tmp/test-error"; then
    echo "$name: compilation unexpectedly succeeded" >&2
    exit 1
  fi
  if [ -s "$tmp/test-output" ] || ! grep -q "$message" "$tmp/test-error"; then
    echo "$name: missing diagnostic or partial output" >&2
    cat "$tmp/test-error" >&2
    exit 1
  fi
}

run example 0000000034
run bytes 0000000001
run fgets 0000000001 "$(printf ' A C  \n%sB' "$(printf '%070d' 0 | tr 0 A)")"
run fgets-sizes 0000000001 "$(printf 'ABCD\n%sRS\n%s\n%sZ\nTAIL' "$(printf '%070d' 0 | tr 0 Q)" "$(printf '%070d' 0 | tr 0 X)" "$(printf '%070d' 0 | tr 0 Y)")"
run fgets-side-effect 0000000001 'ABC'
run fgets-invalid-stream 0000000001
run bool '1
0
0000000001'
run bool-ops 0000000001
run bool-packed 0000000001
run bool-wide 0000000001
run ctype '1'
run functions 0000000001
run variadic 0000000001
run function-pointer 0000000001
run function-pointer-extra 0000000001
run pointer-opt 0000000001
run pointer-update-alias 0000000001
run word-pointers 0000000001
run register-loops 0000737557
run register-calls 0549922795
run register-sharing 0123020151
for opt in -O1 -O2; do
  ./mixcc "$opt" test-mix/pointer-opt.c > "$tmp/test-program.mixal"
  if ! awk '
    /^\* [0-9]+: int walk\(/ { inside = 1; next }
    inside && /^\* [0-9]+: } \/\/ walk$/ { found = 1; inside = 0 }
    inside && / CMP[A1-6] / { compare = 1 }
    inside && / INC[A1-6] 1$/ { increment = 1 }
    inside && / (DIV|MUL|DEC6|INC6) / { extra = 1 }
    END { exit !(found && compare && increment && !extra) }
  ' "$tmp/test-program.mixal"; then
    echo "pointer-opt ($opt): expected direct pointer comparison and increment" >&2
    exit 1
  fi
  if ! awk '
    /^\* [0-9]+: int setget\(/ { inside = 1; next }
    inside && /^\* [0-9]+: } \/\/ setget$/ { found = 1; inside = 0 }
    inside && / STA POINTERS,1$/ { store = 1 }
    inside && / LDA POINTERS,1$/ { load = 1 }
    inside && / LDA POINTERS\+1,1$/ { offset = 1 }
    inside && / (DIV|MUL) / { extra = 1 }
    END { exit !(found && store && load && offset && !extra) }
  ' "$tmp/test-program.mixal"; then
    echo "pointer-opt ($opt): expected indexed pointer array accesses" >&2
    exit 1
  fi
done
run unsigned-int 0000000001
run bsearch 0000000001
run bsearch-large 0000000001
run bsearch-reentrant 0000000001
run parameter-slots 0000000001
run static-leaf 0000000001
run unused-static 0000000001
run unused-static-vars 0000000001
run storage-layout 0000000001
for opt in default -O1 -O2; do
  if [ "$opt" = default ]; then
    ./mixcc test-mix/storage-layout.c > "$tmp/test-program.mixal"
  else
    ./mixcc "$opt" test-mix/storage-layout.c > "$tmp/test-program.mixal"
  fi
  if ! awk -v opt="$opt" '
    /^\* BEGIN PROGRAM CODE$/ { code = 1 }
    /^\* [0-9]+: int first_state\[2\];$/ { first_state = code }
    /^\* [0-9]+: int second_state\[3\];$/ { second_state = code }
    /^\* [0-9]+: int first_local;$/ { first_local = code }
    /^\* [0-9]+: int second_local;$/ { second_local = code }
    /^\* [0-9]+: int first\(void\) \{$/ {
      if (!first_state || second_state || (opt != "default" && !first_local)) exit 1
      first_found = 1; first_state = first_local = 0
    }
    /^\* [0-9]+: int second\(void\) \{$/ {
      if (!second_state || first_state || (opt != "default" && !second_local)) exit 1
      second_found = 1; second_state = second_local = 0
    }
    END { if (!first_found || !second_found) exit 1 }
  ' "$tmp/test-program.mixal"; then
    echo "storage-layout ($opt): function storage is not adjacent to its function" >&2
    exit 1
  fi
done
for opt in default -O1 -O2; do
  if [ "$opt" = default ]; then
    ./mixcc test-mix/unused-static-vars.c > "$tmp/test-program.mixal"
  else
    ./mixcc "$opt" test-mix/unused-static-vars.c > "$tmp/test-program.mixal"
  fi
  if grep -Eq ' ORIG \*\+(17|19|23|29|31)$' "$tmp/test-program.mixal" ||
     ! grep -Eq '^PUBLICBUFF +ORIG \*\+2$' "$tmp/test-program.mixal" ||
     ! grep -Eq '^LIVEBUFFER +ORIG \*\+3$' "$tmp/test-program.mixal"; then
    echo "unused-static-vars ($opt): incorrect static storage elimination" >&2
    exit 1
  fi
done
for opt in default -O1 -O2; do
  if [ "$opt" = default ]; then
    ./mixcc test-mix/unused-static.c > "$tmp/test-program.mixal"
  else
    ./mixcc "$opt" test-mix/unused-static.c > "$tmp/test-program.mixal"
  fi
  if grep -Fq 'static int unused(void)' "$tmp/test-program.mixal" ||
     ! grep -Fq 'static int used(void)' "$tmp/test-program.mixal"; then
    echo "unused-static ($opt): incorrect static function elimination" >&2
    exit 1
  fi
done
./mixcc -O1 test-mix/static-leaf.c > "$tmp/test-program.mixal"
if ! awk '
  /^\* BEGIN PROGRAM CODE$/ { code = 1 }
  code && /^\* [0-9]+: int local_array\(int value\) \{$/ { inside = 1; next }
  inside && /^\* [0-9]+: } \/\/ local_array$/ { inside = 0; found = 1 }
  inside && / (ST5|ENT5) / { frame = 1 }
  END { exit !(found && !frame) }
' "$tmp/test-program.mixal"; then
  echo "static-leaf: expected static locals without a stack frame" >&2
  exit 1
fi
run register-parameter 0000000042
./mixcc -O1 test-mix/register-parameter.c > "$tmp/test-program.mixal"
if grep -Eq '^BOOT | (ENT6|DEC6|INC6|CMP6|LD6|ST6)( |$)|,6([(: ]|$)|^LIMIT ' "$tmp/test-program.mixal"; then
  echo "register-parameter: unexpected stack setup or access" >&2
  exit 1
fi
run void-return 0000000001
./mixcc -O1 test-mix/void-return.c > "$tmp/test-program.mixal"
if ! awk '
  /^\* BEGIN PROGRAM CODE$/ { code = 1 }
  code && /^\* [0-9]+: void (setone|early|nonleaf)\(/ { inside = 1; count++ }
  inside && / ENTA 0$/ { zero = 1 }
  inside && /^\* [0-9]+: } \/\/ (setone|early|nonleaf)$/ { inside = 0 }
  END { exit !(count == 3 && !zero) }
' "$tmp/test-program.mixal"; then
  echo "void-return: unnecessary zero return value" >&2
  exit 1
fi
run optimize 0000000001
run direct-builtins 0000000001
run direct-char 0000000001
run dynamic-char 0000000001
run shorter-code 0000000001
for opt in -O1 -O2; do
  ./mixcc "$opt" test-mix/shorter-code.c > "$tmp/test-program.mixal"
  if ! awk '
    !seen && /^\* [0-9]+: if \(input\[i\] ==/ { inside = 1; seen = 1; next }
    inside && /^\* [0-9]+: ok = ok && value == 2;/ { found = 1; inside = 0 }
    inside && / DIV / { divisions++ }
    inside && / STZ VALUE$/ { zero = 1 }
    END { exit !(found && divisions == 1 && !zero) }
  ' "$tmp/test-program.mixal"; then
    echo "shorter-code ($opt): expected one character load and no redundant initializer" >&2
    exit 1
  fi
  if ! awk '
    /^\* [0-9]+: if \(negative != -1\)/ { inside = 1; next }
    inside && /^\* [0-9]+: ok =/ { found = 1; inside = 0 }
    inside && / CMPA CM1$/ { compare = 1 }
    inside && / (LDAN|STA TMPV|ENTA 1)$/ { extra = 1 }
    END { exit !(found && compare && !extra) }
  ' "$tmp/test-program.mixal"; then
    echo "shorter-code ($opt): expected direct negative comparison" >&2
    exit 1
  fi
  if ! awk '
    /^\* [0-9]+: int decode\(char c\) \{/ { inside = 1; next }
    inside && /^\* [0-9]+: } \/\/ decode$/ { found = 1; inside = 0 }
    inside && / STJ TMPA$/ { leaf = 1 }
    inside && / (ST5|ENT5) / { frame = 1 }
    END { exit !(found && leaf && !frame) }
  ' "$tmp/test-program.mixal"; then
    echo "shorter-code ($opt): expected a leaf frame for exit" >&2
    exit 1
  fi
  if ! awk '
    /^\* [0-9]+: int normalize\(int code\) \{/ { inside = 1; next }
    inside && /^\* [0-9]+: } \/\/ normalize$/ { found = 1; inside = 0 }
    inside && / STA CODE$/ { argument = 1 }
    inside && / LDA 1,6$/ { stack_argument = 1 }
    inside && / ENTA [01]$/ { boolean = 1 }
    END { exit !(found && argument && !stack_argument && !boolean) }
  ' "$tmp/test-program.mixal"; then
    echo "shorter-code ($opt): expected register argument and direct conditional branch" >&2
    exit 1
  fi
done
run compound-scalar 0000000001
for opt in -O1 -O2; do
  ./mixcc "$opt" test-mix/compound-scalar.c > "$tmp/test-program.mixal"
  if ! awk '
    /^\* [0-9]+: value \*= 10;/ { inside = 1; next }
    /^\* [0-9]+: value -= 5;/ { found = 1; inside = 0 }
    inside && / DIV / { division = 1 }
    inside && / MUL / { multiply = 1 }
    inside && / ADD VALUE$/ { addition = 1 }
    END { exit !(found && multiply && addition && !division) }
  ' "$tmp/test-program.mixal"; then
    echo "compound-scalar ($opt): expected direct scalar updates" >&2
    exit 1
  fi
done
run word-array 0000000001
run array-address 0000000001
for opt in -O1 -O2; do
  ./mixcc "$opt" test-mix/array-address.c > "$tmp/test-program.mixal"
  if ! awk '
    /^\* [0-9]+: rows\[0\] = &values\[0\];/ { section = 1; found1 = 1; next }
    /^\* [0-9]+: rows\[index\] = &values\[index \+ 1\];/ { section = 2; found2 = 1; next }
    /^\* [0-9]+: int written = \(values\[index\+\+\] = value\);/ { section = 3; found3 = 1; next }
    /^\* [0-9]+:/ { section = 0 }
    section && $1 != "" { count[section]++ }
    END { exit !(found1 && found2 && found3 &&
                 count[1] <= 4 && count[2] <= 7 && count[3] <= 7) }
  ' "$tmp/test-program.mixal"; then
    echo "array-address ($opt): expected compact indexed address and store sequences" >&2
    exit 1
  fi
done
run indexed-offset 0000000001
run small-loop 0000000001
run dead-loop-index 0000000001
./mixcc -O2 test-mix/dead-loop-index.c > "$tmp/test-program.mixal"
if grep -Eq '^I +ORIG | (LDA|STA) I$' "$tmp/test-program.mixal"; then
  echo "dead-loop-index: unused unrolled index was retained" >&2
  exit 1
fi
./mixcc -O1 test-mix/small-loop.c > "$tmp/test-program.mixal"
if [ "$(grep -c 'if (values\[j + 1\] > values\[j\])' "$tmp/test-program.mixal")" -ne 1 ] ||
   ! grep -Eq ' CMPA VALUES\+1,1$' "$tmp/test-program.mixal"; then
  echo "small-loop: -O1 must retain the indexed loop" >&2
  exit 1
fi
./mixcc -O2 test-mix/small-loop.c > "$tmp/test-program.mixal"
if [ "$(grep -c 'if (values\[j + 1\] > values\[j\])' "$tmp/test-program.mixal")" -ne 2 ] ||
   ! grep -Eq ' CMPA VALUES\+2$' "$tmp/test-program.mixal" ||
   ! grep -Eq ' CMPA VALUES\+1$' "$tmp/test-program.mixal"; then
  echo "small-loop: expected two specialized loop iterations" >&2
  exit 1
fi
./mixcc -O2 test-mix/unroll-limit.c > "$tmp/test-program.mixal"
check_image
./mixcc -O1 test-mix/unroll-limit.c > "$tmp/test-expected"
if [ "$(grep -c 'for (int i = 0; i < 2; i++)' "$tmp/test-program.mixal")" -ne 1 ] ||
   ! cmp -s "$tmp/test-expected" "$tmp/test-program.mixal"; then
  echo "unroll-limit: expected retry without unrolling" >&2
  exit 1
fi
"$tmp/test-emulator" "$tmp/test-program.mixal" > "$tmp/test-output" 2> "$tmp/test-error"
printf '0000000060\n' > "$tmp/test-expected"
if [ -s "$tmp/test-error" ] || ! cmp -s "$tmp/test-expected" "$tmp/test-output"; then
  echo "unroll-limit: incorrect output after retry" >&2
  exit 1
fi
./mixcc -O1 test-mix/indexed-offset.c > "$tmp/test-program.mixal"
if ! awk '
  /^\* [0-9]+: if \(values\[j \+ 1\] <= values\[j\]\)/ { inside = 1; next }
  inside && /^\* [0-9]+:/ { found = 1; inside = 0 }
  inside && / LDA VALUES\+1,[1-6]$/ { load = 1 }
  inside && / CMPA VALUES,[1-6]$/ { compare = 1 }
  inside && / DIV / { division = 1 }
  END { exit !(found && load && compare && !division) }
' "$tmp/test-program.mixal"; then
  echo "indexed-offset: expected direct indexed comparison" >&2
  exit 1
fi
run postfix 0000000001
./mixcc -O1 test-mix/postfix.c > "$tmp/test-program.mixal"
if grep -Eq '^M[0-9]+ +ORIG ' "$tmp/test-program.mixal"; then
  echo "postfix: unused temporary storage was not eliminated" >&2
  exit 1
fi
if ! awk '
  /^\* [0-9]+: } \/\/ for$/ { loop = 1; next }
  loop && /^\* [0-9]+:/ { found = 1; loop = 0 }
  loop && / INC[A1-6] 1$/ { increment = 1 }
  loop && / (DIV|DECA) | INC[A1-6] -1$/ { extra = 1 }
  END { exit !(found && increment && !extra) }
' "$tmp/test-program.mixal"; then
  echo "postfix: loop update was not optimized" >&2
  exit 1
fi
./mixcc -O1 test-mix/word-array.c > "$tmp/test-program.mixal"
if ! grep -Eq ' LDA VALUES\+1$' "$tmp/test-program.mixal" ||
   ! grep -Eq ' (LDA|ADD) VALUES,1$' "$tmp/test-program.mixal" ||
   ! grep -Eq ' STA VALUES,1$' "$tmp/test-program.mixal" ||
   ! grep -Eq ' MOVE .*\(3\)$' "$tmp/test-program.mixal" ||
   ! grep -Eq '^\* [0-9]+: } // for$' "$tmp/test-program.mixal"; then
  echo "word-array: missing direct, indexed, or MOVE access" >&2
  exit 1
fi
if ! awk '
  /^\* [0-9]+: int updated = / { inside = 1; next }
  /^\* [0-9]+: values\[index\] -= 2;/ { inside = 0; found = 1 }
  inside && / DIV / { division = 1 }
  inside && / STA VALUES,1$/ { store = 1 }
  END { exit !(found && store && !division) }
' "$tmp/test-program.mixal"; then
  echo "word-array: indexed compound update was not optimized" >&2
  exit 1
fi
run div-operands 0000000001
run divmod-pair 0000000001
./mixcc -O1 test-mix/divmod-pair.c > "$tmp/test-program.mixal"
if [ "$(grep -c ' DIV ' "$tmp/test-program.mixal")" -ne 1 ]; then
  echo "divmod-pair: quotient and remainder should share a division" >&2
  exit 1
fi
./mixcc -O1 test-mix/div-operands.c > "$tmp/test-program.mixal"
if awk '/ DIV / { divided = 1; next } divided && / JOV FAIL$/ { exit 1 }
  { divided = 0 }' "$tmp/test-program.mixal"; then
  :
else
  echo "div-operands: unnecessary division overflow check" >&2
  exit 1
fi
run binary-operands 0000000001
run branches 0000000001
run reserved 0000000001
run object-labels 0000000001
./mixcc -O1 test-mix/object-labels.c > "$tmp/test-program.mixal"
if ! grep -Eq '^NAMEWITHUN +ORIG ' "$tmp/test-program.mixal" ||
   [ "$(grep -Ec '^SAMENAME +ORIG ' "$tmp/test-program.mixal")" -ne 1 ]; then
  echo "object-labels: incorrect readable or colliding labels" >&2
  exit 1
fi
run declaration-comments 0000000006
./mixcc -O1 test-mix/declaration-comments.c > "$tmp/test-program.mixal"
awk '
  /^\* [0-9]+:/ { comment = $0; next }
  /^[A-Z0-9]+ +ORIG \*\+[0-9]+$/ { if (comment != "") print comment; comment = ""; next }
  { comment = "" }
' "$tmp/test-program.mixal" > "$tmp/test-expected"
for declaration in \
  '5: int first[2];' '5: int second[3];' '6: char plain[6];' \
  '7: unsigned char letters[6];' '8: int (*matrix_ptr)[2];' \
  '10: int value;' '15: int value;' '16: int row[2];' \
  '17: int *pointer;' '18: int (*row_pointer)[2];' '19: int total;' \
  '20: int i;'; do
  if ! grep -Fxq "* $declaration" "$tmp/test-expected"; then
    echo "declaration-comments: missing $declaration" >&2
    exit 1
  fi
done
if grep -Eq ' = |for \(' "$tmp/test-expected" ||
   ! grep -Fq ': number value = 4;' "$tmp/test-program.mixal" ||
   ! grep -Fq ': for (int i = 0; i < 1; i = i + 1)' "$tmp/test-program.mixal"; then
  echo "declaration-comments: incorrect data or code comments" >&2
  exit 1
fi
run initializers 0000000001
./mixcc -O1 test-mix/initializers.c > "$tmp/test-program.mixal"
if ! grep -Eq ' STZ ARRAY\+1$' "$tmp/test-program.mixal" ||
   grep -Eq ' STZ (FULL|CALCULATED)' "$tmp/test-program.mixal"; then
  echo "initializers: incorrect zero-initialization optimization" >&2
  exit 1
fi
run immediate 0000000001
./mixcc -O1 test-mix/immediate.c > "$tmp/test-program.mixal"
if ! grep -q ' ENTA 4095$' "$tmp/test-program.mixal" ||
   ! grep -q '^C4096 *CON 4096$' "$tmp/test-program.mixal"; then
  echo "immediate: incorrect constant encoding at address limit" >&2
  exit 1
fi
run leaf '0000000003
0000000005'
run function-labels 0000000010
./mixcc -O1 test-mix/function-labels.c > "$tmp/test-program.mixal"
if ! grep -Eq '^FOO +STJ TMPA$' "$tmp/test-program.mixal" ||
   ! grep -Eq '^F[0-9]+ +STJ TMPA$' "$tmp/test-program.mixal"; then
  echo "function-labels: missing readable or fallback function label" >&2
  exit 1
fi
./mixcc -O1 test-mix/leaf.c > "$tmp/test-program.mixal"
if ! awk '
  /^\* [0-9]+: int output_value\(void\) \{$/ { inside = 1; next }
  /^\* [0-9]+: } \/\/ output_value$/ { inside = 0 }
  inside && / STJ TMPA$/ { saved = 1 }
  inside && / JSJ 0,2$/ { returned = 1 }
  inside && / (ST5|ENT5) / { frame = 1 }
  END { exit !(saved && returned && !frame) }
' "$tmp/test-program.mixal"; then
  echo "leaf: missing frameless leaf function" >&2
  exit 1
fi
run main-recursion 0000000005
run main-indirect-recursion 0000000005
run main-function-pointer 0000000007
run main-reference 0000000003
run main-return 0000000005 0000000005
run main-return 0000000006 0000000006
./mixcc -O1 test-mix/main-return.c > "$tmp/test-program.mixal"
if ! awk '
  NR == 1 { origin = $2 }
  /^BOOT +ENT6 / { found = $3 == origin - 1 }
  END { exit !found }
' "$tmp/test-program.mixal"; then
  echo "main-return: missing stack setup" >&2
  exit 1
fi
run flow 0000000001
run switch 0000000001
reject exit-invalid 'exit must be declared as void (int)'
for opt in default -O1 -O2; do
  for source in termination termination-recursive; do
    if [ "$opt" = default ]; then
      ./mixcc "test-mix/$source.c" > "$tmp/test-program.mixal"
    else
      ./mixcc "$opt" "test-mix/$source.c" > "$tmp/test-program.mixal"
    fi
    check_image
    if [ "$source" = termination ]; then
      cases='A:42 B:255 C:0 D:44 E:7 F:0 G:9 X:0'
    else
      cases='X:42'
    fi
    for pair in $cases; do
      input=${pair%:*}
      expected_status=${pair#*:}
      status=0
      printf '%s\n' "$input" |
        "$tmp/test-emulator" "$tmp/test-program.mixal" > "$tmp/test-output" 2> "$tmp/test-error" || status=$?
      if [ "$status" -ne "$expected_status" ] || [ -s "$tmp/test-output" ] || [ -s "$tmp/test-error" ]; then
        echo "$source ($opt, $input): expected status $expected_status, got $status" >&2
        cat "$tmp/test-error" >&2
        exit 1
      fi
    done
  done
done
for opt in default -O1 -O2; do
  if [ "$opt" = default ]; then
    ./mixcc examples/aoc2026_2.c > "$tmp/test-program.mixal"
  else
    ./mixcc "$opt" examples/aoc2026_2.c > "$tmp/test-program.mixal"
  fi
  printf '0000003958\n' > "$tmp/test-expected"
  "$tmp/test-emulator" "$tmp/test-program.mixal" < examples/aoc2026_2.in > "$tmp/test-output" 2> "$tmp/test-error"
  if [ -s "$tmp/test-error" ] || ! cmp -s "$tmp/test-expected" "$tmp/test-output"; then
    echo "aoc2026_2 ($opt): incorrect result" >&2
    cat "$tmp/test-error" >&2
    exit 1
  fi
done
run aoc2026_1_std 20 '001
001
001
002
002
010' examples/aoc2026_1_std.c 10 0 '-O1 -O2'
run aoc2026_2 E rx examples/aoc2026_2.c 10 1
for opt in -O1 -O2; do
  ./mixcc "$opt" examples/aoc2026_3b_bsearch.c > "$tmp/test-program.mixal"
  check_image
  awk 'BEGIN {
    points["0,0"] = points["0,1"] = points["1,0"] = points["1,1"] = 1
    points["5,5"] = points["6,6"] = points["7,5"] = points["6,4"] = 1
    points["138,138"] = points["139,139"] = points["139,137"] = points["140,138"] = 1
    for (r = 0; r < 141; r++) {
      for (c = 0; c < 141; c++)
        printf "%s", points[r "," c] ? "#" : "."
      print ""
    }
  }' | timeout 10 "$tmp/test-emulator" "$tmp/test-program.mixal" > "$tmp/test-output" 2> "$tmp/test-error"
  printf '0000000003\n' > "$tmp/test-expected"
  if [ -s "$tmp/test-error" ] || ! cmp -s "$tmp/test-expected" "$tmp/test-output"; then
    echo "aoc2026_3b_bsearch ($opt): incorrect result" >&2
    cat "$tmp/test-error" >&2
    exit 1
  fi
done
printf '        BAD\n' > "$tmp/test-program.mixal"
if "$tmp/test-emulator" "$tmp/test-program.mixal" > "$tmp/test-output" 2> "$tmp/test-error" ||
   [ ! -s "$tmp/test-error" ]; then
  echo "invalid MIXAL: expected a parser error and nonzero status" >&2
  exit 1
fi
run constant-loop 0000000001
./mixcc -O1 test-mix/constant-loop.c > "$tmp/test-program.mixal"
if ! awk '
  /^\* [0-9]+: while \(1\) \{$/ { inside = 1; next }
  inside && /^\* [0-9]+:/ { found = 1; inside = 0 }
  inside && / (ENTA|JAZ) / { test = 1 }
  END { exit !(found && !test) }
' "$tmp/test-program.mixal"; then
  echo "constant-loop: unnecessary always-true test" >&2
  exit 1
fi
run labels 0000000001
./mixcc -O1 test-mix/labels.c > "$tmp/test-program.mixal"
if grep -Eq '(^| )NOP$' "$tmp/test-program.mixal"; then
  echo "labels: unnecessary label-only NOP" >&2
  exit 1
fi
run block-comments 0000000001
for opt in default -O1; do
  if [ "$opt" = default ]; then
    ./mixcc test-mix/block-comments.c > "$tmp/test-program.mixal"
  else
    ./mixcc -O1 test-mix/block-comments.c > "$tmp/test-program.mixal"
  fi
  for closing in \
    '12: } // if' '14: } // else' '19: } // if' '22: } // else' \
    '25: } // block' '27: } // if' '28: } // else' \
    '31: } // while' '34: } // for' '37: } // do' '41: } // main'; do
    if ! grep -Fxq "* $closing" "$tmp/test-program.mixal"; then
      echo "block-comments ($opt): missing closing comment: $closing" >&2
      exit 1
    fi
  done
  for source in \
    'int main(void)' \
    'if (n == 0 &&' \
    'n < 1)' \
    '} else {' \
    '} else if (n == 2) {' \
    '} else' \
    '} while (0);'; do
    if ! grep -Fq ": $source" "$tmp/test-program.mixal"; then
      echo "block-comments ($opt): missing source line: $source" >&2
      exit 1
    fi
  done
  if [ "$(grep -Ec '^\* [0-9]+: \{$' "$tmp/test-program.mixal")" -ne 4 ]; then
    echo "block-comments ($opt): missing separate opening braces" >&2
    exit 1
  fi
done
run io 'B MIX TEST'
seventy_a=$(printf '%070d' 0 | tr 0 A)
seventy_b=$(printf '%070d' 0 | tr 0 B)
for opt in default -O1 -O2; do
  if [ "$opt" = default ]; then
    ./mixcc test-mix/terminal-blocks.c > "$tmp/test-program.mixal"
  else
    ./mixcc "$opt" test-mix/terminal-blocks.c > "$tmp/test-program.mixal"
  fi
  for scenario in partial exact continuation next-line; do
    case "$scenario" in
      partial)
        printf '%sB' "$seventy_a" > "$tmp/test-expected"
        printf '%s\nB\n\n' "$seventy_a" > "$tmp/test-output"
        ;;
      exact)
        printf '%s%s' "$seventy_a" "$seventy_b" > "$tmp/test-expected"
        printf '%s\n%s\n\n' "$seventy_a" "$seventy_b" > "$tmp/test-output"
        ;;
      continuation)
        printf '%s%sC\n' "$seventy_a" "$seventy_b" > "$tmp/test-expected"
        printf '%s\n%s\nC\n' "$seventy_a" "$seventy_b" > "$tmp/test-output"
        ;;
      next-line)
        printf '%sB\nC\n' "$seventy_a" > "$tmp/test-expected"
        printf '%s\nB\nC\n' "$seventy_a" > "$tmp/test-output"
        ;;
    esac
    "$tmp/test-emulator" "$tmp/test-program.mixal" < "$tmp/test-expected" > "$tmp/test-actual" 2> "$tmp/test-error"
    if [ -s "$tmp/test-error" ] || ! cmp -s "$tmp/test-output" "$tmp/test-actual"; then
      echo "terminal-blocks ($opt, $scenario): incorrect input blocks" >&2
      cat "$tmp/test-error" >&2
      exit 1
    fi
  done
done
for opt in default -O1; do
  for source in terminal-eof terminal-eof-repeat; do
    if [ "$opt" = default ]; then
      ./mixcc "test-mix/$source.c" > "$tmp/test-program.mixal"
    else
      ./mixcc -O1 "test-mix/$source.c" > "$tmp/test-program.mixal"
    fi
    check_image
    case "$source" in
      terminal-eof)
        for input in empty blank newline no-newline; do
          case "$input" in
            empty) printf '' ;;
            blank) printf '\n' ;;
            newline) printf 'A\n' ;;
            no-newline) printf 'A' ;;
          esac | "$tmp/test-emulator" "$tmp/test-program.mixal" > "$tmp/test-output" 2> "$tmp/test-error"
          printf '0000000001\n' > "$tmp/test-expected"
          if [ -s "$tmp/test-error" ] || ! cmp -s "$tmp/test-expected" "$tmp/test-output"; then
            echo "$source ($opt, $input): incorrect EOF handling" >&2
            cat "$tmp/test-error" >&2
            exit 1
          fi
        done
        if [ "$(uname -s)" = Linux ]; then
          if "$tmp/test-emulator" "$tmp/test-program.mixal" < . > "$tmp/test-output" 2> "$tmp/test-error"; then
            echo "$source ($opt): input read error unexpectedly succeeded" >&2
            exit 1
          fi
          if [ -s "$tmp/test-output" ] || ! grep -q 'Could not read line' "$tmp/test-error"; then
            echo "$source ($opt): missing input read error" >&2
            cat "$tmp/test-error" >&2
            exit 1
          fi
        fi
        ;;
      terminal-eof-repeat)
        for input in empty newline no-newline; do
          if case "$input" in
            empty) printf '' ;;
            newline) printf 'A\n' ;;
            no-newline) printf 'A' ;;
          esac | "$tmp/test-emulator" "$tmp/test-program.mixal" > "$tmp/test-output" 2> "$tmp/test-error"; then
            echo "$source ($opt, $input): repeated EOF unexpectedly succeeded" >&2
            exit 1
          fi
          if [ -s "$tmp/test-output" ] || ! grep -q 'Could not read line' "$tmp/test-error"; then
            echo "$source ($opt, $input): missing EOF error" >&2
            cat "$tmp/test-error" >&2
            exit 1
          fi
        done
        ;;
    esac
  done
done
run printf-d '7
-12
0
10
-100
1073741823
-1073741823
1'
run stdio-shared-buffer '-9876
2' "$(printf 'A B\n%s' "$(printf '%070d' 0 | tr 0 Q)")"
./mixcc -O1 test-mix/stdio-shared-buffer.c > "$tmp/test-program.mixal"
if ! grep -Eq '^PRINTF ' "$tmp/test-program.mixal" ||
   ! grep -Eq '^FGETS ' "$tmp/test-program.mixal"; then
  echo "stdio-shared-buffer: missing readable labels" >&2
  exit 1
fi
run stdio-print-simple '-12'
run stdio-integration 'BEG:V=-12 C=A
1' '  -12,Arest
B
X' test-mix/stdio-integration.c 10 0 '-O1 -O2'
run stdio-output-exit ABCD12 '' test-mix/stdio-output-exit.c 10 42
run stdio-output-block "$(printf '%070d' 0 | tr 0 A)

B"
run stdio-string 1
run stdio-format-runtime 'A=42[
X
1'
run stdio-indirect 'C=A N=-7
1' A test-mix/stdio-indirect.c 10 0 '-O1 -O2'
run stdio-scan-input 1 '  +7 , -12X' test-mix/stdio-scan-input.c 10 0 '-O1 -O2'
run stdio-scan-bounds 1 '1073741823 -1073741823 1073741824Z' test-mix/stdio-scan-bounds.c 10 0 '-O1 -O2'
run stdio-percent-input 1 '%7' test-mix/stdio-percent-input.c 10 0 '-O1 -O2'
run stdio-scan-lines '12 34' '12
34' test-mix/stdio-scan-lines.c 10 0 '-O1 -O2'
run stdio-scan-eof '-1 7' '' test-mix/stdio-scan-eof.c 10 0 '-O1 -O2'
run square-stdio 'N=N**2=144' 12 examples/square-stdio.c 10 0 '-O1 -O2'
run square-stdio 'N=' '' examples/square-stdio.c 10 1 '-O1 -O2'
reject printf-invalid-type 'MIX printf conversion requires an int'
reject stdio-scan-format 'unsupported MIX format conversion'
reject stdio-scan-type 'incorrect pointer type for MIX scanf conversion'
reject stdio-format-missing 'not enough arguments for MIX format'
reject stdio-format-width 'unsupported MIX format conversion'
reject stdio-unsupported-escape 'character is not in the MIX character set'
./mixcc -O1 examples/aoc2026_3b_std.c > "$tmp/test-program.mixal"
check_image
printf '972\n' > "$tmp/test-expected"
timeout 60 "$tmp/test-emulator" "$tmp/test-program.mixal" < examples/aoc2026_3.in > "$tmp/test-output"
if ! cmp -s "$tmp/test-expected" "$tmp/test-output"; then
  echo "aoc2026_3b_std: incorrect MIX result" >&2
  exit 1
fi
./aoc2026-3b-std-native.sh < examples/aoc2026_3.in > "$tmp/test-output"
if ! cmp -s "$tmp/test-expected" "$tmp/test-output"; then
  echo "aoc2026_3b_std: incorrect native result" >&2
  exit 1
fi
run num 0000000001
run num-overflow 'MIX ERROR'
run num-unaligned 'MIX ERROR'
run errors 'MIX ERROR'
for source in stack stack-frame; do
  for opt in default -O1; do
    if [ "$opt" = default ]; then
      ./mixcc "test-mix/$source.c" > "$tmp/test-program.mixal"
    else
      ./mixcc -O1 "test-mix/$source.c" > "$tmp/test-program.mixal"
    fi
    check_image
    if grep -Eq '^LIMIT | CMP[16] LIMIT$' "$tmp/test-program.mixal"; then
      echo "$source ($opt): unexpected explicit stack check" >&2
      exit 1
    fi
    if timeout 10 "$tmp/test-emulator" "$tmp/test-program.mixal" > "$tmp/test-output" 2> "$tmp/test-error"; then
      echo "$source ($opt): overflow unexpectedly succeeded" >&2
      exit 1
    fi
    if [ -s "$tmp/test-output" ] ||
       ! grep -Eq 'Invalid address: -[0-9]+ \(possible stack overflow or invalid pointer\)' "$tmp/test-error"; then
      echo "$source ($opt): incorrect overflow diagnostic" >&2
      cat "$tmp/test-error" >&2
      exit 1
    fi
  done
done
if "$tmp/test-emulator" test-mix/negative-address.mixal > "$tmp/test-output" 2> "$tmp/test-error"; then
  echo "negative-address: invalid pointer unexpectedly succeeded" >&2
  exit 1
fi
if [ -s "$tmp/test-output" ] ||
   ! grep -Fq 'Invalid address: -1 (possible stack overflow or invalid pointer)' "$tmp/test-error"; then
  echo "negative-address: incorrect diagnostic" >&2
  cat "$tmp/test-error" >&2
  exit 1
fi
run unaligned 'MIX ERROR'
run square-constant 0000001331 '' examples/square-constant.c
run simple-square 0000000144
./mixcc -O1 test-mix/simple-square.c > "$tmp/test-program.mixal"
instructions=$(awk '/^\* BEGIN PROGRAM CODE$/ { inside = 1; next }
  /^LIMIT |^ *END / { inside = 0 }
  inside && $1 !~ /^\*/ && $2 != "EQU" && $2 != "ORIG" { count++ } END { print count }' "$tmp/test-program.mixal")
if [ "$instructions" -gt 12 ] ||
   ! grep -q ' MUL ' "$tmp/test-program.mixal" ||
   ! grep -q ' ENTA 12$' "$tmp/test-program.mixal" ||
   grep -q '^C12 *CON 12$' "$tmp/test-program.mixal" ||
   ! grep -Eq '^BUFFER +ORIG \*\+14$' "$tmp/test-program.mixal" ||
   ! grep -Eq '^N +ORIG \*\+1$' "$tmp/test-program.mixal" ||
   grep -Eq ' STZ N$' "$tmp/test-program.mixal" ||
   ! grep -q '^\* 3: int buffer\[14\];$' "$tmp/test-program.mixal" ||
   grep -Eq '^(FAIL|LIMIT|MESSAGE|TMPA|TMPV|TMPR) ' "$tmp/test-program.mixal" ||
   grep -Eq '(MFRAME|D[0-9]+)\+0([^0-9]|$)' "$tmp/test-program.mixal" ||
   ! grep -q '^\* 5: int main(void) {$' "$tmp/test-program.mixal" ||
   ! grep -q '^\* 6: int n = 12;$' "$tmp/test-program.mixal" ||
   ! grep -q '^\* 9: return 0;$' "$tmp/test-program.mixal" ||
   grep -Eq '^(START +ENT6|F[0-9]+ +EQU)| JMP F[0-9]+$' "$tmp/test-program.mixal" ||
   grep -Eq ' JMP L[0-9]+$' "$tmp/test-program.mixal" ||
   ! grep -q '^\* 10: } // main$' "$tmp/test-program.mixal"; then
  echo "simple-square: missing optimization or source comments" >&2
  exit 1
fi
./mixcc -O1 test-mix/functions.c > "$tmp/test-program.mixal"
if ! grep -Eq '^K[0-9]+ +CON 1073741823$' "$tmp/test-program.mixal"; then
  echo "functions: missing fallback label for large constant" >&2
  exit 1
fi
run square 'N=
N**2=0000000144' 12 examples/square.c
run square 'N=
N**2=0000000144' '12ABC' examples/square.c
run square 'N=
N**2=0000000000' 0 examples/square.c
run square 'N=
N**2=1073676289' 32767 examples/square.c
run euler-1 0000233168 '' examples/euler-1.c
run factorial 0003628800 '' examples/factorial.c
./mixcc -O1 examples/factorial.c > "$tmp/test-program.mixal"
if ! awk '
  /^\* BEGIN PROGRAM CODE$/ { code = 1 }
  code && /^\* [0-9]+: int factorial\(int n\) \{$/ { inside = 1; next }
  inside && /^\* [0-9]+: } \/\/ factorial$/ { inside = 0; found = 1 }
  inside && / JMP FACTORIAL$/ { recursive = 1 }
  inside && / ST5 -?[0-9]+,6$/ { frame = 1 }
  END { exit !(found && recursive && frame) }
' "$tmp/test-program.mixal"; then
  echo "factorial: expected a recursive call and stack frame" >&2
  exit 1
fi
run euler-1-helper 0000233168 '' examples/euler-1-helper.c
run io2 '0
-123
-42' '-0042' test-mix/io2.c
./mixcc -O1 examples/euler-1-helper.c > "$tmp/test-program.mixal"
if ! grep -Eq '^SUM +ORIG \*\+1$' "$tmp/test-program.mixal" ||
   grep -Eq '^BOOT | (ENT6|DEC6|INC6|CMP6|LD6|ST6)( |$)|,6([(: ]|$)|^LIMIT ' "$tmp/test-program.mixal"; then
  echo "euler-1-helper: expected static locals and no stack access" >&2
  exit 1
fi
if ! awk '
  /^\* BEGIN PROGRAM CODE$/ { code = 1 }
  code && /^\* [0-9]+: void print_int\(int value\) \{$/ { inside = 1; next }
  /^\* [0-9]+: } \/\/ print_int$/ { inside = 0 }
  inside && / STA VALUE$/ { direct = 1 }
  inside && / (CMP[16]|ENT5|ST5|DEC6|INC6) / { frame = 1 }
  END { exit !(direct && !frame) }
' "$tmp/test-program.mixal"; then
  echo "euler-1-helper: expected a register parameter without a stack frame" >&2
  exit 1
fi
run euler-1-stdio 233168 '' examples/euler-1-stdio.c
run euler-2 0004613732 '' examples/euler-2.c
./mixcc -O1 examples/euler-2.c > "$tmp/test-program.mixal"
if ! awk '/ DIV C2$/ { getline; if ($1 == "JXNZ") found = 1 }
  END { exit !found }' "$tmp/test-program.mixal"; then
  echo "euler-2: missing direct remainder branch" >&2
  exit 1
fi
if ! awk '/ CMPA C4000000$/ { getline; getline; if ($1 != "LDA") found = 1 }
  END { exit !found }' "$tmp/test-program.mixal"; then
  echo "euler-2: redundant accumulator reload" >&2
  exit 1
fi
run euler-3 0000006857 '' examples/euler-3.c
run euler-3b 0000006857 '' examples/euler-3b.c
run euler-7 0000104743 '' examples/euler-7.c 60
./mixcc -O1 examples/euler-3b.c > "$tmp/test-program.mixal"
if ! grep -q ' ADD NUMBER,1$' "$tmp/test-program.mixal"; then
  echo "euler-3b: missing direct indexed arithmetic operand" >&2
  exit 1
fi
if grep -Eq '^BOOT | (ENT6|DEC6|INC6|CMP6|LD6|ST6)( |$)|,6([(: ]|$)|^LIMIT ' "$tmp/test-program.mixal"; then
  echo "euler-3b: unexpected stack setup or access" >&2
  exit 1
fi
run wide 0000000001
run wide-add 0000000001
run wide-mul 0000000001
run wide-functions 0000000001
run wide-pair 0000000001
./mixcc -O1 test-mix/wide-pair.c > "$tmp/test-program.mixal"
if [ "$(grep -c ' DIV ' "$tmp/test-program.mixal")" -ne 6 ]; then
  echo "wide-pair: quotient and remainder should share each two-word division" >&2
  exit 1
fi
if [ "$(grep -Ec '^\* [0-9]+: \} else \{$' "$tmp/test-program.mixal")" -ne 3 ] ||
   [ "$(grep -Ec '^\* [0-9]+: } // else$' "$tmp/test-program.mixal")" -ne 3 ]; then
  echo "wide-pair: missing optimized else block comments" >&2
  exit 1
fi
run wide-zero 'MIX ERROR'
run wide-zero-literal 'MIX ERROR'
reject wide-unsupported 'long long operation is not supported'
reject wide-compare-unsupported 'long long comparison operand is not supported'
if ./mixcc -O1 test-mix/wide-compare-unsupported.c > "$tmp/test-output" 2> "$tmp/test-error" ||
   ! grep -q 'long long comparison operand is not supported' "$tmp/test-error"; then
  echo "wide-compare-unsupported: missing optimized diagnostic" >&2
  exit 1
fi
reject unsupported 'type is not supported by the MIX target'
reject bad-device 'device must be a constant'
reject oversize 'do not fit in MIX memory'
reject global-init 'does not support global initializers'
reject bad-constant 'division by zero in constant expression'
reject bad-escape 'outside the MIX byte range'
reject num-signature 'num must be declared as int (pointer)'
echo "MIX tests passed"
