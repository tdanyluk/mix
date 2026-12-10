#include <stdio.h>

int main(void) {
  int n;
  printf("N=");
  if (scanf("%d", &n) != 1)
    return 1;
  printf("N**2=%d\n", n * n);
  return 0;
}
