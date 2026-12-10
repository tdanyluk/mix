#include <stdio.h>

int twice(int x) {
  return x + x;
}

int main(void) {
  int n = -12;
  printf("%d\n", 12);
  printf("%d\n", n);
  if (printf("ABCDE%d\n", n) != 17)
    printf("BAD PREFIX RETURN");
  printf("ABCDE%d", 12);
  printf("a=%d b=%d:", n, twice(7));
  printf("%d%d\n", 0, -1);
  printf("Hello");
  printf("OUTER=%d", printf("%d", 3));
  if (printf("%d\n", -3) != 12)
    printf("BAD RETURN");
  return 0;
}
