#include <mix.h>

int result[14];

long long factorial(long long n) {
  if (n == 0)
    return 1;
  return n * factorial(n - 1);
}

long long combine(int a, long long value, int b) {
  return value + a + b;
}

long long sum(long long a, long long b) {
  return a + b;
}

int main(void) {
  long long value = combine(3, 1073741824LL, 4);
  chr(value == 1073741831LL &&
      combine(-3, -1073741824LL, -4) == -1073741831LL &&
      sum(value, factorial(12)) == 1552743431LL &&
      sum(-1073741824LL, 1073741823LL) == -1 &&
      factorial(12) == 479001600, result);
  out(result, 19);
  return 0;
}
