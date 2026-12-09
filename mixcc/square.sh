#!/bin/sh
set -eu
cd "$(dirname "$0")"

make mixcc
g++ -std=c++17 -O2 ../mix.cc -o mix-build/mix
./mixcc -O1 examples/square.c > mix-build/square.mixal
mix-build/mix mix-build/square.mixal
