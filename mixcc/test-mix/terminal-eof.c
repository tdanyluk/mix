#include <mix.h>

char buffer[70];
int result[14];

int main(void) {
  in(buffer, 19);
  int ok = 1;
  if (buffer[0] != ' ') {
    ok = buffer[0] == 'A' && buffer[1] == ' ';
    in(buffer, 19);
  }
  ok = ok && buffer[0] == ' ' && buffer[69] == ' ';
  chr(ok, result);
  out(result, 19);
  return 0;
}
