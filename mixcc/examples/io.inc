#include <mix.h>

int buffer[14];

void print_int(int value) {
  chr(value, buffer);
  out(buffer, 19);
}
