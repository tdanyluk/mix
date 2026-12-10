#!/bin/sh
set -eu
cd "$(dirname "$0")"

make mixcc mix-build/mix
./mixcc -O1 examples/square-stdio.c > mix-build/square-stdio.mixal
mix-build/mix mix-build/square-stdio.mixal
