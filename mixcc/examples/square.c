#include <mix.h>

char buffer[70];

void clear_buffer(void) {
  int i;
  for (i = 0; i < 70; i = i + 1)
    buffer[i] = 0;
}

int main(void) {
  int i;
  int value;

  buffer[0] = 'N';
  buffer[1] = '=';
  out(buffer, 19);
  in(buffer, 19);
  i = 0;
  value = 0;
  while (i < 70 && buffer[i] >= '0' && buffer[i] <= '9') {
    value = value * 10 + buffer[i] - '0';
    i = i + 1;
  }

  clear_buffer();
  buffer[0] = 'N';
  buffer[1] = '*';
  buffer[2] = '*';
  buffer[3] = '2';
  buffer[4] = '=';
  chr(value * value, buffer + 5);
  out(buffer, 19);
  return 0;
}
