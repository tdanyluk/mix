#include <stdio.h>

int main(void) {
  printf("abcd%d%d%d%d%d%d", -1, -2, -3, -4, -5, -6);
  printf("%d%d%d%d%d%d%d", 0, 1, 2, 3, 4, 5, 6);
  printf("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA%d", 7);
  return 0;
}
