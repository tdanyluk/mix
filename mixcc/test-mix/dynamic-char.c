#include <mix.h>

char global[10];
int result[14];

int main(void) {
  char local[10];
  int i = 0;
  while (i < 10) {
    global[i] = 63;
    local[i] = 21;
    i = i + 1;
  }
  i = 4;
  int ok = (global[i] == 63) * (global[i + 1] == 63);
  ok = ok * (local[i] == 21) * (local[i + 1] == 21);
  ok = ok * (global[i = i + 1] == 63);
  ok = ok * (i == 5);
  chr(ok, result);
  out(result, 19);
  return 0;
}
