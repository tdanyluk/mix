#include <stdio.h>

int main(void) {
  int n;
  printf("N=");
  if (scanf("%d", &n) != 1)
    return 1;
  return printf("N**2=%d\n", n * n) < 0;
}
