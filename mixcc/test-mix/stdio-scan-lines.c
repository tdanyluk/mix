#include <stdio.h>

int main(void) {
  int a;
  int b;
  int first = scanf("%d", &a);
  int second = scanf("%d", &b);
  if (first == 1 && second == 1)
    printf("%d %d", a, b);
  return 0;
}
