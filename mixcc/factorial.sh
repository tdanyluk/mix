#!/bin/sh
set -eu
cd "$(dirname "$0")"

make mixcc mix-build/mix
./mixcc -O1 examples/factorial.c > mix-build/factorial.mixal
mix-build/mix mix-build/factorial.mixal
