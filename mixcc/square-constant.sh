#!/bin/sh
set -eu
cd "$(dirname "$0")"

make mixcc mix-build/mix
./mixcc -O1 examples/square-constant.c > mix-build/square-constant.mixal
mix-build/mix mix-build/square-constant.mixal
