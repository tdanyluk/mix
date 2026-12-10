#include <mix.h>

int result[14];
int values[3];

int main(void) {
  values[0] = 1;
  values[1] = 3;
  values[2] = 2;
  int j;
  for (j = 1; j >= 0; j--) {
    if (values[j + 1] > values[j]) {
      int value = values[j];
      values[j] = values[j + 1];
      values[j + 1] = value;
    }
  }
  int ok = j == -1 && values[0] == 3 && values[1] == 1 && values[2] == 2;
  int count = 0;
  for (j = 0; j < 2; j++) {
    count = count + 1;
    continue;
    count = count + 10;
  }
  int *pointer = &j;
  for (j = 0; j < 2; j++) {
    *pointer = 1;
    count = count + 1;
  }
  chr(ok && count == 3 && j == 2, result);
  out(result, 19);
  return 0;
}
