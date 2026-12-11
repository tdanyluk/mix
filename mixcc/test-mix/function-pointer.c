#include <mix.h>

int output[14];

int add_one(int n) { return n + 1; }
int twice(int n) { return n * 2; }

int apply(int (*fn)(int), int value) {
  return fn(value);
}

int recursive(int n, int (*fn)(int)) {
  if (n)
    return recursive(n - 1, fn) + fn(n);
  return 0;
}

int main(void) {
  int (*fn)(int) = add_one;
  int ok = fn(3) == 4 && (*fn)(4) == 5 && apply(fn, 8) == 9;
  fn = &twice;
  ok = ok && apply(fn, 5) == 10 && recursive(3, fn) == 12;
  ok = ok && fn != 0 && (int (*)(int))0 == 0;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
