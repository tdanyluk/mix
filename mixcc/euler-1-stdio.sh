#!/bin/sh
set -eu
cd "$(dirname "$0")"

make mixcc mix-build/mix
./mixcc -O1 examples/euler-1-stdio.c > mix-build/euler-1-stdio.mixal
mix-build/mix mix-build/euler-1-stdio.mixal
