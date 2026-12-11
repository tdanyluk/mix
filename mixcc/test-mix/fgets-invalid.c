#include <stdio.h>

int main(void) {
  char buf[72];
  fgets(buf, 71, stdin);
  return 0;
}
