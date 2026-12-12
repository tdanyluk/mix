#include <stdio.h>

int main(void) {
  const char *format = "%c=%d%%\n";
  const char *invalid = "%s";
  int extra = 0;
  int ok = printf(format, 'A', 42) == 6;
  ok = ok && printf("X", extra++, &extra) == 1 && extra == 1;
  ok = ok && printf(invalid, 1) == EOF;
  putchar('\n');
  printf("%d\n", ok);
  return 0;
}
