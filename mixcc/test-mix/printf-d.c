#include <stdio.h>

int main(void) {
  int n = 7;
  int ok = printf("%d\n", n++) == 2;
  ok = ok * (n == 8);
  ok = ok * (printf("%d\n", -12) == 4);
  ok = ok * (printf("%d\n", 0) == 2);
  ok = ok * (printf("%d\n", 10) == 3);
  ok = ok * (printf("%d\n", -100) == 5);
  ok = ok * (printf("%d\n", 1073741823) == 11);
  ok = ok * (printf("%d\n", -1073741823) == 12);
  ok = ok * (printf("%d\n", 1) == 2);
  return !ok;
}
