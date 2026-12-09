#include <mix.h>

int digits[2];

int main(void) {
  chr(1073741823, digits);
  ((char *)digits)[9] = '4';
  return num(digits);
}
