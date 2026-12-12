#include <stdio.h>

int result[14];

int main(void) {
  char buf[72];
  FILE *stream = stdout;
  buf[0] = 'Z';
  int ok = fgets(buf, 72, stream) == NULL && buf[0] == 'Z';
  chr(ok, result);
  out(result, 19);
  return 0;
}
