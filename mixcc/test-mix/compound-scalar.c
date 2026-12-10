#include <mix.h>

int result[14];
char digits[5];
int calls;

int next(void) {
  calls = calls + 1;
  return 3;
}

int main(void) {
  digits[0] = '5';
  int value = 4;
  value *= 10;
  value += digits[0] - '0';
  value -= 5;
  int product = (value *= 2);
  value += value;
  value += next();
  int factor = -2;
  int negative = 7;
  negative *= factor;
  negative -= digits[0] - '0';
  int difference = (negative -= factor);
  chr(value == 163 && product == 80 && calls == 1 &&
      negative == -17 && difference == -17, result);
  out(result, 19);
  return 0;
}
