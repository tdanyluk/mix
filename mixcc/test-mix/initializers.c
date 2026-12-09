#include <mix.h>

int result[14];

int main(void) {
  int value = 12;
  int array[2] = {12};
  chr((value == 12) * (array[0] == 12) * (array[1] == 0), result);
  out(result, 19);
  return 0;
}
