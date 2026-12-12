#include <ctype.h>
#include <stdio.h>

int main(void) {
  int ok = isspace(' ') && isspace('\n') && !isspace('A');
  printf("%d\n", ok);
  return 0;
}
