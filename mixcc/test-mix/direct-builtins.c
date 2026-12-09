#include <mix.h>

int result[14];

int main(void) {
  int local[14];
  chr(123, local);
  chr(num(local) == 123, result);
  out(result, 19);
  return 0;
}
