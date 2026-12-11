#include <mix.h>
#include <stdlib.h>

int output[14];

int compare(const void *key, const void *value) {
  int a = *(const int *)key;
  int b = *(const int *)value;
  return (a > b) - (a < b);
}

int compare_nested(const void *key, const void *value) {
  int values[3] = {5, 7, 9};
  int target = 7;
  if (!bsearch(&target, values, 3, sizeof(int), compare))
    return -1;
  return compare(key, value);
}

int main(void) {
  int values[4] = {1, 3, 5, 7};
  int key = 5;
  int *found = bsearch(&key, values, 4, sizeof(int), compare_nested);
  int ok = found == values + 2 && *found == 5;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
