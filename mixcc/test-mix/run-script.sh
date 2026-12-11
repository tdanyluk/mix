#!/bin/sh
set -eu
dir=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d "${TMPDIR:-/tmp}/mixcc-run-test.XXXXXXXX")
test_name="run-script-${tmp##*/}"
simple_mixal="$dir/mix-build/$test_name source.mixal"
square_mixal="$dir/mix-build/$test_name square.mixal"
cleanup() {
  rm -f "$tmp/$test_name source.c" "$tmp/$test_name square.c" "$tmp/output" "$tmp/error" "$tmp/expected"
  rm -f "$simple_mixal" "$square_mixal"
  rmdir "$tmp"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

no_temporary_mixal() {
  for file in "$dir"/mix-build/.mixcc-run.*; do
    if [ -e "$file" ]; then
      echo "run.sh: temporary MIXAL was not removed" >&2
      exit 1
    fi
  done
}

if "$dir/run.sh" > "$tmp/output" 2> "$tmp/error"; then
  echo "run.sh: missing source unexpectedly succeeded" >&2
  exit 1
fi
grep -q 'usage: .* source.c' "$tmp/error"

ln -s "$dir/test-mix/simple-square.c" "$tmp/$test_name source.c"
(
  cd "$tmp"
  TMPDIR="$tmp" "$dir/run.sh" "$test_name source.c"
) > "$tmp/output" 2> "$tmp/error"
printf '0000000144\n' > "$tmp/expected"
cmp "$tmp/expected" "$tmp/output"
test ! -s "$tmp/error"
test -s "$simple_mixal"
no_temporary_mixal

ln -s "$dir/examples/square.c" "$tmp/$test_name square.c"
(
  cd "$tmp"
  printf '12\n' | TMPDIR="$tmp" "$dir/run.sh" "$test_name square.c"
) > "$tmp/output" 2> "$tmp/error"
printf 'N=\nN**2=0000000144\n' > "$tmp/expected"
cmp "$tmp/expected" "$tmp/output"
test ! -s "$tmp/error"
test -s "$square_mixal"
no_temporary_mixal

if TMPDIR="$tmp" "$dir/run.sh" "$dir/test-mix/unsupported.c" > "$tmp/output" 2> "$tmp/error"; then
  echo "run.sh: unsupported program unexpectedly compiled" >&2
  exit 1
fi
test ! -s "$tmp/output"
grep -q 'type is not supported by the MIX target' "$tmp/error"
no_temporary_mixal

if TMPDIR="$tmp" "$dir/run.sh" "$dir/test-mix/stack.c" > "$tmp/output" 2> "$tmp/error"; then
  echo "run.sh: stack overflow unexpectedly succeeded" >&2
  exit 1
fi
test ! -s "$tmp/output"
grep -q 'possible stack overflow' "$tmp/error"
no_temporary_mixal
