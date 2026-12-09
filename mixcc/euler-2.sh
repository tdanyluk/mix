#!/bin/sh
set -eu
cd "$(dirname "$0")"

make mixcc mix-build/mix
./mixcc -O1 examples/euler-2.c > mix-build/euler-2.mixal
mix-build/mix mix-build/euler-2.mixal
