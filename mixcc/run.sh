#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
  echo "usage: $0 source.c" >&2
  exit 2
fi

dir=$(CDPATH= cd "$(dirname "$0")" && pwd)
make -s --no-print-directory -C "$dir" mixcc mix-build/mix

mixal=$(mktemp "${TMPDIR:-/tmp}/mixcc-run.XXXXXXXX")
trap 'rm -f "$mixal"' 0
trap 'exit 1' HUP INT TERM

"$dir/mixcc" -O1 "$1" > "$mixal"
"$dir/mix-build/mix" "$mixal"
