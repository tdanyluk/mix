#include <mix.h>

int result[14];

int foo(void) { return 1; }
int FOO(void) { return 2; }
int limit(void) { return 3; }
int f3(void) { return 4; }

int main(void) {
  chr(foo() + FOO() + limit() + f3(), result);
  out(result, 19);
  return 0;
}
