#include <mix.h>
#include <stdbool.h>

int output[14];

bool recursive(bool value, int n) {
  if (n)
    return recursive(value, n - 1);
  return value;
}

int main(void) {
  bool counter = true;
  int old = counter++;
  int ok = old == 1 && counter == 1;
  counter += -1;
  ok = ok && counter == 0;
  bool increments[2] = {false, true};
  int index = 0;
  old = increments[index++]++;
  ok = ok && old == 0 && increments[0] == 1 && index == 1;
  old = increments[index++]--;
  ok = ok && old == 1 && increments[1] == 0 && index == 2;
  ok = ok && recursive(3, 2) == 1 && recursive(0, 2) == 0;

  long long wide = 1073741824LL;
  bool from_wide = wide;
  ok = ok && from_wide == 1;
  wide = 0;
  from_wide = wide;
  ok = ok && from_wide == 0;
  wide = 2;
  from_wide = wide;
  ok = ok && from_wide == 1;
  wide = -1073741824LL;
  from_wide = wide;
  ok = ok && from_wide == 1;
  wide = from_wide;
  ok = ok && wide == 1;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
