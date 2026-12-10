#include <mix.h>

int buffer[14];

int main(void) {
  int sum = 0;
  int a = 1;
  int b = 2;
  while (b <= 4000000) {
    if (b % 2 == 0)
      sum = sum + b;
    int next = a + b;
    a = b;
    b = next;
  }

  chr(sum, buffer);
  out(buffer, 19);
  return 0;
}
