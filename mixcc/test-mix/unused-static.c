#include <mix.h>

int result[14];

static int used(void) {
  return 1;
}

static int unused(void) {
  return 0;
}

int main(void) {
  chr(used() == 1, result);
  out(result, 19);
  return 0;
}
