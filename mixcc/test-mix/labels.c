#include <mix.h>

int result[14];

int main(void) {
  int n = 0;
start:
again:
  n = n + 1;
  if (n < 3)
    goto start;
  goto done;
  n = 99;
done:
other:
  chr(n == 3, result);
  out(result, 19);
  return 0;
}
