#include <stdio.h>

int main(void) {
  int a = 7;
  int b = 8;
  int count = scanf("%d,%d", &a, &b);
  printf("%d %d %d", count, a, b);
  return 0;
}
