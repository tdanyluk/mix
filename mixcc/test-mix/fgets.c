#include <stdio.h>
#include <mix.h>

int result[14];
int calls;

char *once(char *buf) {
  calls++;
  return buf;
}

int main(void) {
  char buf[72];
  int ok = 1;
  for (int i = 0; i < 72; i++)
    buf[i] = 'X';
  ok = ok * ('\n' == 62) * ('\0' == 63) * ('\x00' == 0) * ('A' == 1);
  ok = ok * (fgets(once(buf), 72, stdin) == buf);
  ok = ok * (calls == 1);
  ok = ok * (buf[0] == ' ') * (buf[1] == 'A');
  ok = ok * (buf[2] == ' ') * (buf[3] == 'C');
  ok = ok * (buf[4] == '\n') * (buf[5] == '\0') * (buf[6] == 'X');
  ok = ok * (fgets(buf, 72, stdin) == buf);
  for (int i = 0; i < 70; i++)
    ok = ok * (buf[i] == 'A');
  ok = ok * (buf[70] == '\n') * (buf[71] == '\0');
  ok = ok * (fgets(buf, 72, stdin) == buf);
  ok = ok * (buf[0] == 'B') * (buf[1] == '\n') * (buf[2] == '\0');
  for (int i = 0; i < 72; i++)
    buf[i] = 'X';
  ok = ok * (fgets(buf, 72, stdin) == NULL);
  ok = ok * (fgets(buf, 72, stdin) == NULL);
  for (int i = 0; i < 72; i++)
    ok = ok * (buf[i] == 'X');
  chr(ok, result);
  out(result, TERM);
  return 0;
}
