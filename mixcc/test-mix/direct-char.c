#include <mix.h>

char digits[10];
int result[14];

char char_result(void) {
  return 65;
}

int main(void) {
  char local[7];
  int value = (local[0] = 63);
  local[4] = 70;
  local[5] = 21;
  chr(-12, digits);
  digits[9] = '3';
  int ok = (value == 63) * (local[0] == 63) * (local[4] == 6);
  ok = ok * (local[5] == 21) * (num(digits) == -13);
  ok = ok * ((char)(char)-1 == 63) * (char_result() == 1);
  chr(ok, result);
  out(result, 19);
  return 0;
}
