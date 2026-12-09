#include <mix.h>

int buffer[14];

int main(void) {
  // 600851475143, stored as three base-10000 digits.
  int number[3] = {6008, 5147, 5143};
  int quotient[3];
  int factor = 2;
  int largest = 1;

  while (number[0] || number[1] || number[2] > 1) {
    if (number[0] == 0 && number[1] == 0 &&
        factor > number[2] / factor) {
      largest = number[2];
      break;
    }

    int remainder = 0;
    for (int i = 0; i < 3; i = i + 1) {
      int digit = remainder * 10000 + number[i];
      quotient[i] = digit / factor;
      remainder = digit % factor;
    }
    if (remainder == 0) {
      for (int i = 0; i < 3; i = i + 1)
        number[i] = quotient[i];
      largest = factor;
    } else {
      factor = factor + 1;
    }
  }

  chr(largest, buffer);
  out(buffer, 19);
  return 0;
}
