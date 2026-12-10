#include <mix.h>

int buffer[14];

int main(void) {
  // After 2 and 3, every prime is 6k - 1 or 6k + 1.
  int count = 2;
  int candidate = 5;
  int step = 2;

  while (1) {
    int prime = 1;
    for (int divisor = 5; divisor * divisor <= candidate; divisor = divisor + 6) {
      if (candidate % divisor == 0 || candidate % (divisor + 2) == 0) {
        prime = 0;
        break;
      }
    }
    if (prime) {
      count = count + 1;
      if (count == 10001)
        break;
    }
    candidate = candidate + step;
    step = 6 - step;
  }

  chr(candidate, buffer);
  out(buffer, 19);
  return 0;
}
