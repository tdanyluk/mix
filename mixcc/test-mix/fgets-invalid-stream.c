#include <stdio.h>

int main(void) {
  char buf[72];
  fgets(buf, 72, (FILE *)1);
  return 0;
}
