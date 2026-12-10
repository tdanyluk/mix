#include <mix.h>

int result[14];
int values[2];

int main(void) {
  for (int i = 0; i < 2; i++) {
    values[i] = values[i] + 1;
  }
  int index = 0;
  int *saved = &index;
  for (index = 0; index < 2; index++) {
    values[index] = values[index] + 1;
  }
  chr(values[0] == 2 && values[1] == 2 && *saved == 2, result);
  out(result, 19);
  return 0;
}
