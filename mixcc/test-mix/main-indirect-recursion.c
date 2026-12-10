#include <mix.h>

int main(void);
int depth;
int result[14];

void recurse(void) {
  depth = 1;
  main();
}

int main(void) {
  int value = 5;
  if (depth == 0) {
    recurse();
    chr(value, result);
    out(result, 19);
  } else {
    value = 20;
  }
  return 0;
}
