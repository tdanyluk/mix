#include <stdio.h>

int main(void) {
  int sum = 0;
  for (int n = 1; n < 1000; n = n + 1)
    if (n % 3 == 0 || n % 5 == 0)
      sum = sum + n;

  printf("%d\n", sum);
  return 0;
}
