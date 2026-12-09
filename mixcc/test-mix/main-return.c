#include <mix.h>

int buffer[14];

int main(void) {
  in(buffer, 19);
  if (num(buffer) + num(buffer) == 10) {
    chr(5, buffer);
    out(buffer, 19);
    return 0;
  }
  chr(6, buffer);
  out(buffer, 19);
}
