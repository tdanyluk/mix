#include <mix.h>

int filler[3910];
int result[14];
int values[2];

int main(void) {
  int total = 0;
  for (int i = 0; i < 2; i++) {
    total = total + values[i] + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1
                  + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1
                  + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1;
  }
  chr(total, result);
  out(result, 19);
  return 0;
}
