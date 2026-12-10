#include <mix.h>

int result[14];

int main(void) {
  int n = 0;
  if (n == 0) {
    n = 1;
  } else {
    n = 2;
  }
  while (n < 3) {
    n = n + 1;
  }
  for (int i = 0; i < 1; i = i + 1) {
    n = n + 1;
  }
  do {
    n = n - 1;
  } while (0);
  chr(n == 3, result);
  out(result, 19);
  return 0;
}
