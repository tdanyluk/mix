#!/bin/sh
set -eu
cd "$(dirname "$0")"

make mixcc mix-build/mix
./mixcc -O1 examples/euler-1-helper.c > mix-build/euler-1-helper.mixal
mix-build/mix mix-build/euler-1-helper.mixal
