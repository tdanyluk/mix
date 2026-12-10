#include <mix.h>

int result[14];

int main(void) {
  long long value = -60LL;
  int divisor = 5;
  int ok = 1;
  if (value % divisor == 0) {
    value = value / divisor;
  } else {
    ok = 0;
  }
  if (value != -12LL)
    ok = 0;
  value = 61;
  if (value % divisor == 0) {
    value = value / divisor;
    ok = 0;
  } else {
    ok = ok * (value == 61);
  }
  value = 60;
  divisor = -5;
  if (value % divisor == 0) {
    value = value / divisor;
    ok = ok * (value == -12LL);
  } else {
    ok = 0;
  }
  chr(ok, result);
  out(result, 19);
  return 0;
}
