#include <mix.h>

int result[14];

int main(void) {
  long long base = 1073741824LL;
  long long one = 1;
  long long maximum = 1152921504606846975LL;
  int ok = 1;
  if (base - one != 1073741823LL ||
      -base + one != -1073741823LL ||
      (base - one) + one != base ||
      (-base + one) - one != -1073741824LL ||
      base + -base != 0 ||
      maximum - one != 1152921504606846974LL ||
      -maximum + one != -1152921504606846974LL)
    ok = 0;
  chr(ok, result);
  out(result, 19);
  return 0;
}
