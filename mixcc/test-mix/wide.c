#include <mix.h>

int result[14];

int main(void) {
  long long value = 600851475143LL;
  long long quotient = value / 71;
  long long negative = -value;
  long long maximum = 1152921504606846975LL;
  int divisor = 1073741823;
  long long large_quotient = maximum / divisor;
  int ok = sizeof(long long) == 10;
  long long small = -17LL;
  int negative_divisor = -5;

  if (value % 71 != 0 || quotient / 10000 != 846269 ||
      quotient % 10000 != 6833 || negative / 71 >= 0 ||
      negative % 71 != 0 || large_quotient / divisor != 1 ||
      large_quotient % divisor != 2 || maximum % divisor != 0 ||
      small / negative_divisor != 3 || small % negative_divisor != -2 ||
      value != 600851475143LL || value >= maximum ||
      small <= negative || small != -17LL || small >= negative_divisor)
    ok = 0;
  if (!small || !(-small) || !value || 0LL)
    ok = 0;
  chr(ok, result);
  out(result, 19);
  return 0;
}
