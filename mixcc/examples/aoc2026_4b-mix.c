#include <mix.h>
#include <stdbool.h>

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

void copy(const int* from, int* to, int n) {
  for (int i = 0; i < n; i++)
    set(to, i, get(from, i));
}

bool is_match(const int* buffer, int blen, int* pattern, int plen) {
  int j = 0;
  for (int i = 0; i < blen; i++) {
    char bi = get(buffer, i);
    char pj = get(pattern, j);
    if (bi == '.') {
      // good
    } else if (pj == '.') {
      set(pattern, j, bi);
    } else if (bi != pj) {
      return false;
    }
    j++;
    if (j == plen) {
      j = 0;
    }
  }
  return true;
}

char input_buffer[TERM_BUF_CHARS];
int buffer[2500];
int pattern[500];

int main(void) {
  int len = 0;
  while (true) {
    in(input_buffer, TERM);
    if (input_buffer[0] == ' ')
      break;
    for (int i = 0; i < sizeof input_buffer && input_buffer[i] != ' '; i++) {
      set(buffer, len++, input_buffer[i]);
    }
  }
  int price;
  for (price = 1; price <= 10 * sizeof pattern; price++) {
    copy(buffer, pattern, price);
    if (is_match(buffer, len, pattern, price))
      break;
  }
  for (int i = 0; i < sizeof input_buffer; i++) {
    input_buffer[i] = ' ';
  }

  chr(price, input_buffer);
  out(input_buffer, TERM);
  return 0;
}