#include <mix.h>

int output[14];
int values[3];

int main(void) {
  int *p = values;
  int **slot = 0;
  (slot = &p, *slot = *slot + 1);
  int ok = slot == &p && p == &values[1];
  chr(ok, output);
  out(output, TERM);
  return 0;
}
