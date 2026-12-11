#include <stdio.h>

int main(void) {
  char buf[72];
  int ok = __fgets_72_stdin(buf) == buf;
  ok = ok * (buf[0] == 'A') * (buf[1] == ' ') * (buf[2] == 'B');
  ok = ok * (buf[3] == '\n') * (buf[4] == '\0');
  ok = ok * (__printf_d(-9876) == 6);
  ok = ok * (buf[0] == 'A') * (buf[2] == 'B');
  ok = ok * (__fgets_72_stdin(buf) == buf);
  ok = ok * (buf[0] == 'Q') * (buf[69] == 'Q');
  ok = ok * (buf[70] == '\n') * (buf[71] == '\0');
  ok = ok * (__printf_d(2) == 2);
  ok = ok * (__fgets_72_stdin(buf) == NULL);
  return !ok;
}
