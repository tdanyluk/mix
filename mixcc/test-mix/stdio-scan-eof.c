#include <stdio.h>

int main(void) {
  int value = 7;
  int count = scanf("%d", &value);
  printf("%d %d", count, value);
  return 0;
}
