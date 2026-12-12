#include <stdio.h>

int main(void) {
  char text[] = "ab" "c";
  const char *literal = "A\0B\x00\n";
  int ok = text[0] == 'A' && text[1] == 'B' && text[2] == 'C' &&
           text[3] == '\0';
  ok = ok && literal[0] == 'A' && literal[1] == '\0' &&
       literal[2] == 'B' && literal[3] == 0 &&
       literal[4] == '\n' && literal[5] == '\0';
  text[1] = 'Z';
  ok = ok && text[1] == 'Z';
  printf("%d\n", ok);
  return 0;
}
