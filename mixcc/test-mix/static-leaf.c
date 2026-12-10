#include <mix.h>

int result[14];

int combine(int a, int b) {
  return a * 10 + b;
}

int local_array(int value) {
  int array[2] = {value};
  int index = 1;
  array[index] = array[index] + 7;
  return array[0] + array[1];
}

int byte_value(char value) {
  char bytes[6];
  int index = 5;
  bytes[index] = value;
  return bytes[index];
}

int wide_value(int first, long long value, char last) {
  return first + last + (value == 1073741824LL);
}

int main(void) {
  int ok = local_array(2) == 9 && local_array(8) == 15 &&
           combine(combine(1, 2), combine(3, 4)) == 154 &&
           byte_value(45) == 45 && byte_value(3) == 3 &&
           wide_value(2, 1073741824LL, 4) == 7;
  chr(ok, result);
  out(result, 19);
  return 0;
}
