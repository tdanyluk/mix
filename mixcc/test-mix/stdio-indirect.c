#include <stdio.h>

int main(void) {
  int (*print)(const char *, ...) = printf;
  char *(*read_line)(char *, int, FILE *) = fgets;
  char line[5];
  int ok = read_line(line, sizeof line, stdin) == line;
  ok = ok && line[0] == 'A' && line[1] == '\n' && line[2] == '\0';
  ok = ok && print("C=%c N=%d\n", line[0], -7) == 9;
  print("%d\n", ok);
  return 0;
}
