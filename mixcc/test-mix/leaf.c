#include <mix.h>

int result[14];
int flag;

int output_value(void) {
  chr(3, result);
  out(result, 19);
  if (flag)
    return 7;
  return 5;
}

int main(void) {
  int value = output_value();
  chr(value, result);
  out(result, 19);
  return 0;
}
