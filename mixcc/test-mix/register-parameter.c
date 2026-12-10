#include <mix.h>

int result[14];

int identity(int value) {
  return value;
}

void print_value(int value) {
  chr(value, result);
  out(result, 19);
}

int main(void) {
  int value = identity(identity(42));
  print_value(value);
  return 0;
}
