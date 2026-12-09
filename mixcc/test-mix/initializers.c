#include <mix.h>

int result[14];

int main(void) {
  int value = 12;
  int array[2] = {12};
  int full[2] = {3, 5};
  int calculated = full[0] + full[1];
  chr((value == 12) * (array[0] == 12) * (array[1] == 0) *
      (calculated == 8), result);
  out(result, 19);
  return 0;
}
