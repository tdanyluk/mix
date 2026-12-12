#include <stdio.h>

int main(void) {
  for (int i = 0; i < 70; i++)
    putchar('A');
  putchar('\n');
  putchar('\n');
  fputs("B", stdout);
  return 0;
}
