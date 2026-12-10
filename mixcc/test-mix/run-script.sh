#!/bin/sh
set -eu
dir=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d "${TMPDIR:-/tmp}/mixcc-run-test.XXXXXXXX")
cleanup() {
  rm -f "$tmp/source file.c" "$tmp/output" "$tmp/error" "$tmp/expected"
  rmdir "$tmp"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

no_temporary_mixal() {
  for file in "$tmp"/mixcc-run.*; do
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

ln -s "$dir/test-mix/simple-square.c" "$tmp/source file.c"
(
  cd "$tmp"
  TMPDIR="$tmp" "$dir/run.sh" 'source file.c'
) > "$tmp/output" 2> "$tmp/error"
printf '0000000144\n' > "$tmp/expected"
cmp "$tmp/expected" "$tmp/output"
test ! -s "$tmp/error"
no_temporary_mixal

printf '12\n' | TMPDIR="$tmp" "$dir/run.sh" "$dir/examples/square.c" > "$tmp/output" 2> "$tmp/error"
printf 'N=\nN**2=0000000144\n' > "$tmp/expected"
cmp "$tmp/expected" "$tmp/output"
test ! -s "$tmp/error"
no_temporary_mixal

if TMPDIR="$tmp" "$dir/run.sh" "$dir/test-mix/unsupported.c" > "$tmp/output" 2> "$tmp/error"; then
  echo "run.sh: unsupported program unexpectedly compiled" >&2
  exit 1
fi
test ! -s "$tmp/output"
grep -q 'only unsigned char is supported' "$tmp/error"
no_temporary_mixal

if TMPDIR="$tmp" "$dir/run.sh" "$dir/test-mix/stack.c" > "$tmp/output" 2> "$tmp/error"; then
  echo "run.sh: stack overflow unexpectedly succeeded" >&2
  exit 1
fi
test ! -s "$tmp/output"
grep -q 'possible stack overflow' "$tmp/error"
no_temporary_mixal
