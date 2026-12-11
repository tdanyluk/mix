#include <mix.h>
#include <stdbool.h>

int output[14];
bool flags[7];

int main(void) {
  int i = 4;
  flags[3] = true;
  flags[4] = true;
  flags[5] = true;
  flags[6] = true;
  int old = flags[i++]++;
  int ok = old == 1 && i == 5 && flags[4] == 1;
  old = flags[i++]--;
  ok = ok && old == 1 && i == 6 && flags[5] == 0;
  ok = ok && flags[3] == 1 && flags[6] == 1;

  i = 4;
  flags[i] = false;
  flags[i + 1] = true;
  ok = ok && flags[3] == 1 && flags[4] == 0 &&
       flags[5] == 1 && flags[6] == 1;
  bool *p = flags + i;
  *p = 13;
  p++;
  *p = 0;
  ok = ok && flags[3] == 1 && flags[4] == 1 &&
       flags[5] == 0 && flags[6] == 1;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
