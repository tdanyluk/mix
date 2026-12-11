#include <mix.h>

int output[14];
int depth;

int main(void) {
  if (depth)
    return 7;
  depth = 1;
  int (*entry)(void) = main;
  int result = entry();
  chr(result, output);
  out(output, TERM);
  return 0;
}
