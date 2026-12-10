#include <mix.h>

int buffer[14];

int factorial(int n) {
  if (n <= 1)
    return 1;
  return n * factorial(n - 1);
}

int main(void) {
  chr(factorial(10), buffer);
  out(buffer, 19);
  return 0;
}
