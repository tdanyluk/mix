#include <mix.h>

int buffer[14];

int main(void) {
  int n = 12;
  chr(n * n, buffer);
  out(buffer, 19);
  return 0;
}
