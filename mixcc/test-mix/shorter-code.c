#include <mix.h>
#include <stdlib.h>

char input[10];
char other[10];
int output[14];
int calls;

int decode(char c) {
  switch (c) {
    case 'A': return 1;
    case 'B': return 2;
    default: exit(9);
  }
}

int normalize(int code) {
  return code >= 6 ? code - 6 : code;
}

int next(void) {
  calls++;
  return 3;
}

int set_value(int *p) {
  *p = 21;
  return 2;
}

int main(void) {
  int ok = 1;
  int i = 1;
  input[i] = 'B';
  if (input[i] == ' ')
    goto failed;
  int value = decode(input[i]);
  ok = ok && value == 2;

  other[i] = 'A';
  if (input[i] == ' ')
    goto failed;
  int other_value = decode(other[i]);
  ok = ok && other_value == 1;

  int j = 2;
  input[j] = 'A';
  if (input[i] == ' ')
    goto failed;
  int indexed_value = decode(input[j]);
  ok = ok && indexed_value == 1;

  if (input[i] != ' ')
    input[i] = 'A';
  value = decode(input[i]);
  ok = ok && value == 1;

  int x = 10;
  x += next();
  int difference = (x -= next());
  int product = (x *= next());
  ok = ok && x == 30 && difference == 10 && product == 30 && calls == 3;
  int initialized = set_value(&initialized);
  ok = ok && initialized == 2;
  x = 5;
  x += set_value(&x);
  ok = ok && x == 7;

  int negative = -1;
  if (negative != -1)
    ok = 0;
  ok = ok && normalize(5) == 5 && normalize(7) == 1;
  chr(ok, output);
  out(output, TERM);
  return 0;

failed:
  return 1;
}
