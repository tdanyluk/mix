#!/bin/sh
set -eu
cd "$(dirname "$0")"

make mixcc mix-build/mix
./mixcc -O1 examples/euler-3.c > mix-build/euler-3.mixal
mix-build/mix mix-build/euler-3.mixal
