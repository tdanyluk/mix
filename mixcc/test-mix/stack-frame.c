#include <mix.h>

int buffer[14];

int large(void) {
  int values[3990];
  values[0] = 1;
  return values[0];
}

int main(void) {
  chr(large(), buffer);
  out(buffer, 19);
  return 0;
}
