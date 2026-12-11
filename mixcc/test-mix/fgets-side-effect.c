#include <stdio.h>
#include <mix.h>

int result[14];

int main(void) {
  char buf[72];
  int count = 0;
  int ok = fgets(buf, (count++, 3), stdin) == buf;
  ok = ok * (count == 1) * (buf[0] == 'A') * (buf[1] == 'B');
  ok = ok * (buf[2] == '\0');
  chr(ok, result);
  out(result, TERM);
  return 0;
}
