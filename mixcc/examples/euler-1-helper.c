#include <mix.h>

int buffer[14];

void print_int(int value) {
  chr(value, buffer);
  out(buffer, 19);
}

int main(void) {
  int sum = 0;
  for (int n = 1; n < 1000; n = n + 1)
    if (n % 3 == 0 || n % 5 == 0)
      sum = sum + n;

  print_int(sum);
  return 0;
}
