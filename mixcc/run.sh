#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
  echo "usage: $0 source.c" >&2
  exit 2
fi

dir=$(CDPATH= cd "$(dirname "$0")" && pwd)
make -s --no-print-directory -C "$dir" mixcc mix-build/mix

source_name=${1##*/}
source_name=${source_name%.c}
mixal="$dir/mix-build/$source_name.mixal"
mixal_tmp=$(mktemp "$dir/mix-build/.mixcc-run.XXXXXXXX")
trap 'rm -f "$mixal_tmp"' 0
trap 'exit 1' HUP INT TERM

"$dir/mixcc" -O1 "$1" > "$mixal_tmp"
mv "$mixal_tmp" "$mixal"
"$dir/mix-build/mix" "$mixal"
