#include <stdio.h>
#include <stdlib.h>

int main(void) {
  fputs("ABC", stdout);
  printf("%c%d", 'D', 12);
  exit(42);
}
