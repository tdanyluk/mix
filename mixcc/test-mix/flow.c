#include <mix.h>

int result[14];

int main(void) {
  int a[3] = {2, 3, 4};
  int i = 0;
  int sum = 0;
  int ok;
  for (i = 0; i < 3; i = i + 1) {
    if (i == 1)
      continue;
    sum = sum + a[i];
  }
  do {
    sum = sum + 1;
    break;
  } while (1);
  ok = (sum == 7) && (sizeof(int *) == 5);
  chr(ok, result);
  out(result, 19);
  return 0;
}
