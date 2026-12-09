#include <mix.h>

int buffer[14];

int main(void) {
  int n = 11;
  if(n % 2 == 0) {
    chr(n * n, buffer);
  } else {
    chr(n * n * n, buffer);
  }
  out(buffer, 19);
  return 0;
}
