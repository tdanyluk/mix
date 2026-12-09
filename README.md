BUILD:

```
g++ mix.cc -std=c++17 -O2 -o mix
```

RUN:

```
./mix examples/primes.mixal
./mix examples/permutations.mixal < examples/perm.in
```

A basic C-to-MIXAL cross-compiler is available in [mixcc/](mixcc/MIX.md).
