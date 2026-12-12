#include <stdio.h>

int main(void) {
  int first = 0;
  int second = 0;
  int third = 7;
  int ok = scanf("%d %d", &first, &second) == 2;
  ok = ok && first == 1073741823 && second == -1073741823;
  ok = ok && scanf("%d", &third) == EOF && third == 7;
  ok = ok && getchar() == 'Z' && getchar() == '\n';
  printf("%d\n", ok);
  return 0;
}
