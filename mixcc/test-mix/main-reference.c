#include <mix.h>

int main(void);

int unused(void) {
  return main();
}

int result[14];

int main(void) {
  chr(3, result);
  out(result, 19);
  return 0;
}
