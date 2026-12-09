#include <mix.h>

int result[14];

int main(void) {
  int x = -17;
  int d = -5;
  int ok = (x / d == 3) * (x % d == -2);
  ok = ok * (x / 5 == -3) * (x % 5 == -2);
  chr(ok, result);
  out(result, 19);
  return 0;
}
