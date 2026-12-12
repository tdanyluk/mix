#include <stdio.h>

int main(void) {
  int value = 0;
  int ok = scanf("%%%d", &value) == 1 && value == 7;
  printf("%d\n", ok);
  return 0;
}
