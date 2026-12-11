#include <mix.h>
#include <stdlib.h>

int output[14];

int compare(const void *key, const void *value) {
  int a = *(const int *)key;
  int b = *(const int *)value;
  return (a > b) - (a < b);
}

int main(void) {
  int values[70];
  for (int i = 0; i < 70; i++)
    values[i] = i * 2;
  int key = 138;
  int *found = bsearch(&key, values, 70, sizeof(int), compare);
  int ok = found == values + 69 && *found == 138;
  key = 137;
  ok = ok && bsearch(&key, values, 70, sizeof(int), compare) == NULL;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
