#include <mix.h>
#include <stdlib.h>

int output[14];
int calls;

int compare_int(const void *key, const void *element) {
  int a = *(const int *)key;
  int b = *(const int *)element;
  calls++;
  return (a > b) - (a < b);
}

int compare_char(const void *key, const void *element) {
  int a = *(const unsigned char *)key;
  int b = *(const unsigned char *)element;
  return (a > b) - (a < b);
}

int main(void) {
  int values[6] = {-7, 0, 3, 3, 17, 91};
  unsigned char bytes[7] = {1, 3, 4, 7, 9, 15, 20};
  int key = 3;
  int *found = bsearch(&key, values, 6, sizeof(int), compare_int);
  int ok = _Generic(sizeof(int), size_t: 1, default: 0) && NULL == 0;
  ok = ok && found && *found == 3 && found >= values && found < values + 6;
  key = -7;
  found = bsearch(&key, values, 6, sizeof(int), compare_int);
  ok = ok && found == values;
  key = 91;
  found = bsearch(&key, values, 6, sizeof(int), compare_int);
  ok = ok && found == values + 5;
  key = 5;
  ok = ok && bsearch(&key, values, 6, sizeof(int), compare_int) == NULL;
  calls = 0;
  ok = ok && bsearch(&key, values, 0, sizeof(int), compare_int) == NULL &&
       calls == 0;
  unsigned char byte = 15;
  unsigned char *byte_found = bsearch(&byte, bytes, 7, sizeof(byte), compare_char);
  ok = ok && byte_found == bytes + 5 && *byte_found == 15;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
