#include <mix.h>

int result[14];
int values[3];
int index;

int change_index(void) {
  index = 2;
  return 7;
}

int local_arrays(void) {
  int a[3] = {4, 5, 6};
  int b[3] = {-4, 8, 9};
  int i = 1;
  a[i] = a[0] + a[2];
  int ok = a[i] == 10;
  for (i = 0; i < 3; i = i + 1) {
    a[i] = b[i];
  }
  return ok && i == 3 && a[0] == -4 && a[2] == 9;
}

int main(void) {
  values[0] = 3;
  values[1] = 4;
  index = 1;
  values[index] = values[0] + values[index];
  index = 0;
  values[index] = change_index();
  chr(values[0] == 7 && values[1] == 7 &&
      index == 2 && local_arrays(), result);
  out(result, 19);
  return 0;
}
