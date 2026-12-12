#include <stdio.h>

int main(void) {
  const char *scan_format = "%d,%c";
  char print_format[] = "V=%d C=%c\n";
  char line[16];
  int value = 0;
  char letter = 0;
  int ok = scanf(scan_format, &value, &letter) == 2;
  ok = ok && value == -12 && letter == 'A';
  ok = ok && getchar() == 'r';
  ok = ok && ungetc('Q', stdin) == 'Q';
  ok = ok && ungetc('Z', stdin) == EOF;
  ok = ok && fgets(line, sizeof line, stdin) == line;
  ok = ok && line[0] == 'Q' && line[1] == 'e' && line[2] == 's' &&
       line[3] == 't' && line[4] == '\n' && line[5] == '\0';
  ok = ok && getchar() == 'B' && getchar() == '\n';
  ok = ok && scanf("%d", &value) == 0;
  ok = ok && getchar() == 'X' && getchar() == '\n';
  ok = ok && getchar() == EOF && getchar() == EOF;
  ok = ok && ungetc('Z', stdin) == 'Z' && getchar() == 'Z';
  ok = ok && getchar() == EOF && ungetc(EOF, stdin) == EOF;
  ok = ok && fputs("BEG", stdout) >= 0 && putchar(':') == ':';
  ok = ok && printf(print_format, -12, 'A') == 10;
  printf("%d\n", ok);
  return 0;
}
