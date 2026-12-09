#include <mix.h>

int digits[2];
int output[14];
char bytes[10];

int main(void) {
  int ok;
  chr(1073741823, digits);
  ok = num(digits) == 1073741823;
  chr(-1024, digits);
  ok = ok * (num(digits) == -1024);
  chr(0, digits);
  ok = ok * (num(digits) == 0);
  bytes[9] = 63;
  ok = ok * (num(bytes) == 3);
  chr(ok, output);
  out(output, 19);
  return 0;
}
