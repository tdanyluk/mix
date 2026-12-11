#include <mix.h>
#include <stdbool.h>

int output[14];
bool global;

int check(bool value, long long wide) {
  return wide == value && value == wide &&
         !(wide != value) && wide <= value && wide >= value &&
         !(wide < value) && !(wide > value);
}

int main(void) {
  bool value = true;
  long long wide = 1;
  int ok = check(value, wide);
  ok = ok && wide == value && !(wide == global);
  ok = ok && global < wide && wide > global && value > 0LL;
  wide = 0;
  ok = ok && check(global, wide) && wide < value && value > wide;
  wide = 2;
  ok = ok && wide > value && value < wide;
  wide = -1;
  ok = ok && wide < global && global > wide;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
