#include <stdbool.h>
#include <stdio.h>

int length(char* buffer, int size) {
  int len;
  for (len = 0; len < size && buffer[len] != '\0' && buffer[len] != '\n'; len++)
    ;
  return len;
}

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

char buffer[12];
char pattern[12];

int main(void) {
  int sum = 0;
  while (fgets(buffer, sizeof buffer, stdin) != NULL) {
    int len = length(buffer, sizeof buffer);
    int price;
    for (price = 1; price < len; price++) {
      copy(buffer, pattern, price);
      if (is_match(buffer + price, len - price, pattern, price))
        break;
    }
    sum += price;
  }
  printf("%d\n", sum);
  return 0;
}