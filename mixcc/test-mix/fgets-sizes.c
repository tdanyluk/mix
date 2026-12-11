#include <stdio.h>
#include <mix.h>

int result[14];

int main(void) {
  char buf[150];
  int count = 2;
  for (int i = 0; i < 150; i++)
    buf[i] = 'W';
  int ok = fgets(buf, 0, stdin) == NULL;
  ok = ok * (fgets(buf, -1, stdin) == NULL);
  for (int i = 0; i < 150; i++)
    ok = ok * (buf[i] == 'W');
  ok = ok * (fgets(buf, 1, stdin) == buf) * (buf[0] == '\0');
  ok = ok * (fgets(buf, count, stdin) == buf);
  ok = ok * (buf[0] == 'A') * (buf[1] == '\0');
  count = 3;
  ok = ok * (fgets(buf, count, stdin) == buf);
  ok = ok * (buf[0] == 'B') * (buf[1] == 'C') * (buf[2] == '\0');
  ok = ok * (fgets(buf, 2, stdin) == buf);
  ok = ok * (buf[0] == 'D') * (buf[1] == '\0');
  ok = ok * (fgets(buf, 2, stdin) == buf);
  ok = ok * (buf[0] == '\n') * (buf[1] == '\0');
  ok = ok * (fgets(buf, 75, stdin) == buf);
  for (int i = 0; i < 70; i++)
    ok = ok * (buf[i] == 'Q');
  ok = ok * (buf[70] == 'R') * (buf[71] == 'S');
  ok = ok * (buf[72] == '\n') * (buf[73] == '\0');
  ok = ok * (fgets(buf, 143, stdin) == buf);
  for (int i = 0; i < 70; i++)
    ok = ok * (buf[i] == 'X') * (buf[i + 70] == 'Y');
  ok = ok * (buf[140] == 'Z') * (buf[141] == '\n') * (buf[142] == '\0');
  ok = ok * (fgets(buf, 3, stdin) == buf);
  ok = ok * (buf[0] == 'T') * (buf[1] == 'A') * (buf[2] == '\0');
  ok = ok * (fgets(buf, 150, stdin) == buf);
  ok = ok * (buf[0] == 'I') * (buf[1] == 'L');
  ok = ok * (buf[2] == '\n') * (buf[3] == '\0');
  for (int i = 0; i < 150; i++)
    buf[i] = 'W';
  ok = ok * (fgets(buf, 150, stdin) == NULL);
  ok = ok * (fgets(buf, 150, stdin) == NULL);
  for (int i = 0; i < 150; i++)
    ok = ok * (buf[i] == 'W');
  ok = ok * (fgets(buf, 1, stdin) == buf) * (buf[0] == '\0');
  chr(ok, result);
  out(result, TERM);
  return 0;
}
