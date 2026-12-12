#include <stdio.h>

int main(void) {
  char buf[72];
  int ok = fgets(buf, 3, stdin) == buf;
  ok = ok * (buf[0] == 'A') * (buf[1] == ' ') * (buf[2] == '\0');
  ok = ok * (printf("%d\n", -9876) == 6);
  ok = ok * (fgets(buf, 72, stdin) == buf);
  ok = ok * (buf[0] == 'B') * (buf[1] == '\n') * (buf[2] == '\0');
  ok = ok * (fgets(buf, 72, stdin) == buf);
  ok = ok * (buf[0] == 'Q') * (buf[69] == 'Q');
  ok = ok * (buf[70] == '\0');
  ok = ok * (printf("%d\n", 2) == 2);
  ok = ok * (fgets(buf, 72, stdin) == NULL);
  return !ok;
}
