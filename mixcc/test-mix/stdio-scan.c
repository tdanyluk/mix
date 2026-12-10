#include <stdio.h>

int main(void) {
  int a = 99;
  int b = 88;
  int *p = &a;
  int count = scanf("%d %d", p, &b);
  printf("%d %d %d", count, a, b);
  return 0;
}
