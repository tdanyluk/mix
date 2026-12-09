#include <mix.h>
int result[14];

int char_arg(char x) {
  return x;
}

int main(void) {
  char a[7];
  int ok;
  a[0] = 63;
  a[1] = -1;
  a[4] = 70;
  a[5] = 21;
  a[6] = 34;
  ok = (sizeof(char) == 1) * (sizeof(int) == 5);
  ok = ok * (a[0] == 63) * (a[1] == 63);
  ok = ok * (a[4] == 6) * (a[5] == 21) * (a[6] == 34);
  ok = ok * (char_arg(65) == 1);
  ok = ok * ('A' == 1) * ('0' == 30) * ('z' == 29) * ('\x1e' == 30);
  chr(ok, result);
  out(result, 19);
  return 0;
}
