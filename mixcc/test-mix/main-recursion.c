#include <mix.h>

int depth;
int result[14];

int main(void) {
  int value = 5;
  if (depth == 0) {
    depth = 1;
    main();
    chr(value, result);
    out(result, 19);
  } else {
    value = 20;
  }
  return 0;
}
