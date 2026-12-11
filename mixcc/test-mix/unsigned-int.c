#include <mix.h>

int output[14];

int main(void) {
  int constant_check[(0U - 1U == 1073741823U && -1U == 1073741823U &&
                      (unsigned int)-2 == 1073741822U) ? 1 : -1];
  unsigned int max = (unsigned int)-1;
  unsigned int zero = 0;
  unsigned int one = 1U;
  int ok = sizeof(constant_check) == sizeof(int) &&
           max == 1073741823 && max + one == zero;
  ok = ok && zero - one == max && -one == max;
  ok = ok && max * 2U == max - one;
  ok = ok && max / 2U == 536870911 && max % 2U == one;
  ok = ok && (unsigned int)-2 == max - one;
  ok = ok && (unsigned int)42 == 42 && max > 0;
  zero -= 1U;
  ok = ok && zero == max;
  unsigned int old = max++;
  ok = ok && old == 1073741823U && max == 0;
  old = max--;
  ok = ok && old == 0 && max == 1073741823U;
  int negative = -1;
  ok = ok && !(negative < 1U) && (unsigned int)negative == max;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
