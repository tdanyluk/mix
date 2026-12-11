#include <stdio.h>

int main(void) {
  char buf[72];
  int count = 0;
  fgets(buf, (count++, 72), stdin);
  return count;
}
