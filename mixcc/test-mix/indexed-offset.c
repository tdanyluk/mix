#include <mix.h>

int result[14];
int values[3];
int index;

int change_index(void) {
  index = 1;
  return 7;
}

int local_access(int index) {
  int local[3] = {3, 5, 7};
  local[index + 1] = local[index] + 4;
  return local[1] == 7;
}

int main(void) {
  values[0] = 3;
  values[1] = 7;
  values[2] = 9;
  int j = 0;
  int ok = 1;
  if (values[j + 1] <= values[j])
    ok = 0;
  if (values[j] >= values[j + 1])
    ok = 0;
  if (values[j + 1] == values[j])
    ok = 0;
  if (values[j + 1] != values[j + 1])
    ok = 0;
  j = -1;
  values[j + 1] = values[j + 2];
  if (values[0] != 7)
    ok = 0;
  index = 0;
  if (change_index() != values[index])
    ok = 0;
  chr(ok && index == 1 && local_access(0), result);
  out(result, 19);
  return 0;
}
