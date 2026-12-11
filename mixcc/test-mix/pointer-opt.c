#include <mix.h>

int output[14];
int values[5];
int *pointers[4];
int calls;

int walk(int *p, int *end) {
  for (; p != end; p++) {
  }
  return p == end;
}

int setget(int i, int *value) {
  pointers[i] = value;
  return pointers[i] == value && pointers[i + 1] != value;
}

int local_lookup(int i) {
  int *local[3];
  int space[5];
  local[0] = &values[0];
  local[1] = &values[1];
  local[2] = &values[2];
  int *value = &values[3];
  local[i] = value;
  space[0] = 4;
  return local[i] == value && local[i + 1] == &values[2] && space[0] == 4;
}

int *next_pointer(void) {
  calls++;
  return &values[3];
}

int main(void) {
  int *p = values;
  int ok = walk(p, p + 5);
  ok = ok && setget(1, &values[2]) && local_lookup(1);
  pointers[2] = next_pointer();
  ok = ok && calls == 1 && pointers[2] == &values[3];
  p++;
  ok = ok && p == &values[1];
  p--;
  ok = ok && p == values;
  ok = ok && ++p == &values[1] && --p == values;
  int *old = p++;
  ok = ok && old == values && p == &values[1];
  old = p--;
  ok = ok && old == &values[1] && p == values;
  ok = ok && (p += 2) == &values[2] && (p -= 2) == values;
  char bytes[4];
  char *byte = bytes;
  byte++;
  ok = ok && byte == bytes + 1;
  byte--;
  ok = ok && byte == bytes;
  int *null = 0;
  ok = ok && null == 0 && p != null && null != p;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
