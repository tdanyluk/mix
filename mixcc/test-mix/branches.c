#include <mix.h>

int result[14];
int touched;

int touch(void) {
  touched = touched + 1;
  return 1;
}

int main(void) {
  int n = -3;
  int ok = 0;
  if (n % 2 == 0)
    ok = 0;
  if (n < 0 && 5 >= n && n != 0)
    ok = 1;
  if (n == 0 && touch())
    ok = 0;
  if (0 < n)
    ok = 0;
  if (n <= -3 && 5 > n)
    ok = ok * (touched == 0);
  else
    ok = 0;
  int divisor = -3;
  if (n % divisor == 0 || touch())
    ok = ok * (touched == 0);
  else
    ok = 0;
  if ((n % 5 == 0 && touch()) || (n % 5 != 0 && touched == 0))
    ok = ok * (touched == 0);
  else
    ok = 0;
  chr(ok, result);
  out(result, 19);
  return 0;
}
