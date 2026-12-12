#include <stdbool.h>
#include <stdio.h>

void copy(char* from, char* to, int n) {
  for (int i = 0; i < n; i++)
    to[i] = from[i];
}

bool is_match(const char* buffer, int blen, char* pattern, int plen) {
  int j = 0;
  for (int i = 0; i < blen; i++) {
    if (buffer[i] == '.') {
      // good
    } else if (pattern[j] == '.') {
      pattern[j] = buffer[i];
    } else if (buffer[i] != pattern[j]) {
      return false;
    }
    j++;
    if (j == plen) {
      j = 0;
    }
  }
  return true;
}

char buffer[25000];
char pattern[25000];

int main(void) {
  char* b = buffer;
  int size = sizeof buffer;
  while (fgets(b, size, stdin) != NULL) {
    while (*b != '\n' && *b != '\0') {
      b++;
      size--;
    }
  }
  int len = b - buffer;
  int price;
  for (price = 1; price < len; price++) {
    copy(buffer, pattern, price);
    if (is_match(buffer + price, len - price, pattern, price))
      break;
  }
  printf("%d\n", price);
  return 0;
}