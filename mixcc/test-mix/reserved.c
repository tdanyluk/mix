#include <mix.h>

int words[14];
char bytes[70];
int result[14];

int main(void) {
  int i = 0;
  int ok = 1;
  while (i < 14) {
    ok = ok * (words[i] == 0);
    i = i + 1;
  }
  ok = ok * (bytes[0] == 0) * (bytes[69] == 0);
  chr(ok, result);
  out(result, 19);
  return 0;
}
