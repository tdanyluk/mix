#include <mix.h>

int result[14];

int main(void) {
  int a = 4095;
  int b = 4096;
  int c = -4095;
  chr((a == 4095) * (b == 4096) * (c == -4095), result);
  out(result, 19);
  return 0;
}
