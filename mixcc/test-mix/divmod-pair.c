#include <mix.h>

int result[14];
int values[3];

int main(void) {
  int dividend = -17;
  int divisor = 5;
  int remainder;
  int i = 1;
  values[i] = dividend / divisor;
  remainder = dividend % divisor;
  chr(values[1] == -3 && remainder == -2, result);
  out(result, 19);
  return 0;
}
