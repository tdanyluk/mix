#include <mix.h>

int result[14];

int main(void) {
  int a = -3;
  int b = 2;
  int ok = (a + b == -1) * (a - b == -5) * (a * 2 == -6);
  ok = ok * (a + 4095 == 4092) * (a + 4096 == 4093);
  ok = ok * (a < b) * (b != a) * (a <= -3);
  chr(ok, result);
  out(result, 19);
  return 0;
}
