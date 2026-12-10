#include <mix.h>

int buffer[14];

int main(void) {
  int sum = 0;
  int a = 0;
  int b = 2;
  while (b <= 4000000) {
    sum = sum + b;
    int next = 4 * b + a;
    a = b;
    b = next;
  }

  chr(sum, buffer);
  out(buffer, 19);
  return 0;
}
