#include <mix.h>

int result[14];
int state;

void setone(void) {
  state = 1;
}

void early(int stop) {
  if (stop)
    return;
  state = 2;
}

void nonleaf(void) {
  setone();
  return;
}

int zero(void) {
  return 0;
}

int main(void) {
  nonleaf();
  early(1);
  int ok = state == 1;
  early(0);
  ok = ok && state == 2 && zero() == 0;
  chr(ok, result);
  out(result, 19);
  return 0;
}
