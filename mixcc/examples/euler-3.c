#include <mix.h>

int buffer[14];

int main(void) {
  long long number = 600851475143LL;
  int factor = 2;
  int largest = 1;

  while (number != 1) {
    if (number % factor == 0) {
      number = number / factor;
      largest = factor;
    } else {
      factor = factor + 1;
    }
  }

  chr(largest, buffer);
  out(buffer, 19);
  return 0;
}
