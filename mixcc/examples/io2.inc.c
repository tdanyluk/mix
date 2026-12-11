#include <mix.h>

char io2_buffer[TERM_BUF_CHARS];

void print_int(int value) {
  int negative = value < 0;
  int i = TERM_BUF_CHARS - 1;
  int j;

  for (j = 0; j < TERM_BUF_CHARS; j = j + 1)
    io2_buffer[j] = ' ';

  do {
    int digit = value % 10;
    io2_buffer[i] = '0' - digit;
    value = value / 10;
    i = i - 1;
  } while (value != 0);

  int start = i + 1;
  if (negative) {
    start = start - 1;
    io2_buffer[start] = '-';
  }

  int length = TERM_BUF_CHARS - start;
  for (j = 0; j < length; j = j + 1)
    io2_buffer[j] = io2_buffer[start + j];
  for (j = length; j < TERM_BUF_CHARS; j = j + 1)
    io2_buffer[j] = ' ';

  out(io2_buffer, TERM);
}

int scan_int(void) {
  int i = 0;
  int sign = 1;
  int value = 0;

  in(io2_buffer, TERM);
  while (i < TERM_BUF_CHARS && io2_buffer[i] == ' ')
    i = i + 1;

  if (i < TERM_BUF_CHARS && io2_buffer[i] == '-') {
    sign = -1;
    i = i + 1;
  } else if (i < TERM_BUF_CHARS && io2_buffer[i] == '+') {
    i = i + 1;
  }

  while (i < TERM_BUF_CHARS &&
         io2_buffer[i] >= '0' && io2_buffer[i] <= '9') {
    value = value * 10 + io2_buffer[i] - '0';
    i = i + 1;
  }

  return sign * value;
}

int num2(char* buffer, int size)
{
    int n = 0;
    for(int i = 0; i<size && buffer[i] != ' '; i++)
    {
        n *= 10;
        n += buffer[i] - '0';
    }
    return n;
}
