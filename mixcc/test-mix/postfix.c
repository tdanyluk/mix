#include <mix.h>

int result[14];
int values[3];

int main(void) {
  int total = 0;
  for (int i = 0; i < 3; i++) {
    total = total + i;
  }
  int j = 2;
  j--;
  int old = j++;
  int index = 1;
  values[index]++;
  int previous = values[index]++;
  chr(total == 3 && j == 2 && old == 1 &&
      values[1] == 2 && previous == 1, result);
  out(result, 19);
  return 0;
}
