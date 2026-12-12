#include <stdio.h>

int main(void) {
  int first = 0;
  int second = 0;
  char ch = 0;
  int count = scanf(" %d , %d%c", &first, &second, &ch);
  int ok = count == 3 && first == 7 && second == -12 && ch == 'X';
  ok = ok && scanf("%c", &ch) == 1 && ch == '\n';
  ok = ok && scanf("%d", &first) == EOF && first == 7;
  printf("%d\n", ok);
  return 0;
}
