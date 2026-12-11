#!/bin/sh
set -eu

dir=$(CDPATH= cd "$(dirname "$0")" && pwd)
binary=$(mktemp "${TMPDIR:-/tmp}/aoc2026-3b-std.XXXXXXXX")
trap 'rm -f "$binary"' 0
trap 'exit 1' HUP INT TERM

${CC:-cc} -std=c11 -O2 "$dir/examples/aoc2026_3b_std.c" -o "$binary"
"$binary"
