#include <mix.h>

int result[14];

int second(int first, int last) {
  return last;
}

int nested(int a, int b) {
  return (a + 1) * (b + 2);
}

int change(int value) {
  int *address = &value;
  *address = *address + 1;
  return value;
}

int mixed(int a, long long wide, int b, char byte) {
  a = change(a);
  b = b + 1;
  return a + b + byte + (wide == 1073741824LL);
}

int recurse(int n) {
  if (n == 0)
    return 0;
  n = n - 1;
  return 1 + recurse(n);
}

int main(void) {
  int value = 5;
  int ok = change(value) == 6 && value == 5;
  ok = ok && mixed(2, 1073741824LL, 3, 4) == 12 && recurse(4) == 4 &&
       second(7, 8) == 8 && nested(2, 3) == 15;
  chr(ok, result);
  out(result, 19);
  return 0;
}
