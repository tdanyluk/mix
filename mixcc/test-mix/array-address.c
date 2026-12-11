#include <mix.h>

int output[14];
int values[6];
int *rows[4];
int index;
int value;
int calls;

int next_index(void) {
  calls++;
  return 3;
}

int local_arrays(int i, int *p) {
  int data[5];
  int *local[3];
  local[i] = p;
  local[i + 1] = &data[i];
  data[i] = 17;
  int j = 0;
  int n = 23;
  data[j++] = n;
  data[j--] = n;
  return local[i] == p && *local[i + 1] == 23 &&
         j == 0 && data[0] == 23 && data[1] == 23;
}

int main(void) {
  index = 1;
  value = 42;
  rows[0] = &values[0];
  rows[index] = &values[index + 1];
  int written = (values[index++] = value);
  int ok = rows[0] == values && rows[1] == &values[2] &&
           index == 2 && written == 42 && values[1] == 42;
  values[next_index()] = value;
  ok = ok && calls == 1 && values[3] == 42;
  ok = ok && local_arrays(1, &values[4]);
  int *p = values + 3;
  ok = ok && p - 2 == &values[1] && p + 1 == &values[4];
  chr(ok, output);
  out(output, TERM);
  return 0;
}
