#include <mix.h>

int buffer[14];
int BUFFER[14];
int C12[14];
int failure[14];
int name_with_underscores[14];
int same_name[14];
int samename[14];

int main(void) {
  int n = 12;
  buffer[0] = n;
  BUFFER[0] = 2;
  C12[0] = 3;
  failure[0] = 4;
  name_with_underscores[0] = 5;
  same_name[0] = 6;
  samename[0] = 7;
  chr((buffer[0] == 12) * (BUFFER[0] == 2) * (C12[0] == 3) *
      (failure[0] == 4) * (name_with_underscores[0] == 5) *
      (same_name[0] == 6) * (samename[0] == 7), buffer);
  out(buffer, 19);
  return 0;
}
