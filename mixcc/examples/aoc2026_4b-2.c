#include <stdbool.h>
#include <stdio.h>

void exit(int status);

char to_char(int i) {
  switch (i) {
    case 0: return 'r';
    case 1: return 'o';
    case 2: return 'y';
    case 3: return 'g';
    case 4: return 'b';
    case 5: return 'v';
    case 6: return '.';
  }
  exit(1);
}

int to_int(char c) {
  switch (c) {
    case 'r': return 0;
    case 'o': return 1;
    case 'y': return 2;
    case 'g': return 3;
    case 'b': return 4;
    case 'v': return 5;
    case '.': return 6;
  }
  exit(1);
}

char get(const int* buffer, int i) {
  int a = buffer[i / 10];
  for (int j = 0; j < i % 10; j++) {
    a /= 8;
  }
  a %= 8;
  return to_char(a);
}

void set(int* buffer, int i, char cval) {
  int* p = &buffer[i / 10];
  int old_val = to_int(get(buffer, i));
  int new_val = to_int(cval);
  for (int j = 0; j < i % 10; j++) {
    old_val *= 8;
    new_val *= 8;
  }
  *p = *p - old_val + new_val;
}

bool is_match(const int* buffer, int blen, int plen) {
  for (int j = 0; j < plen; j++) {
    char pj = get(buffer, j);
    int i;
    for (int k = 1; (i=k * plen + j) < blen; k++) {
      char bi = get(buffer, i);
      if (bi == '.') {
        // good
      } else if (pj == '.') {
        pj = bi;
      } else if (bi != pj) {
        return false;
      }
    }
  }
  return true;
}

char input_buffer[12];
int buffer[2500];
int multipliers[10];

int main(void) {
  int m = 1;
  for(int i = 0;i<10;i++)
  {
    multipliers[i] = m;
    m*=8;
  }
  int len = 0;
  while (fgets(input_buffer, sizeof input_buffer, stdin) != NULL) {
    for (int i = 0; i < sizeof input_buffer && input_buffer[i] != '\n' &&
                    input_buffer[i] != '\0';
         i++) {
      set(buffer, len++, input_buffer[i]);
    }
  }
  int price;
  for (price = 1; price < len; price++) {
    if (is_match(buffer, len, price))
      break;
  }
  printf("%d\n", price);
  return 0;
}