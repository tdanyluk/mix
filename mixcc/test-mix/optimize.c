#include <mix.h>

int result[14];
int global;

int increment(int *p) {
  *p = *p + 1;
  return *p;
}

int main(void) {
  int local = 12;
  int *p = &local;
  global = increment(p);
  chr((local == 13) * (global == 13), result);
  out(result, 19);
  return 0;
}
