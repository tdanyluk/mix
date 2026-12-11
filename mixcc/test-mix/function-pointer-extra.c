#include <mix.h>

int output[14];

int add_one(int n) { return n + 1; }
int twice(int n) { return n * 2; }

int (*select_function(int n))(int) {
  if (n)
    return add_one;
  return twice;
}

long long identity(long long n) {
  return n;
}

int main(void) {
  int (*functions[2])(int) = {add_one, twice};
  int index = 0;
  int value = functions[index++](4);
  int ok = value == 5 && index == 1 && functions[index](4) == 8;
  ok = ok && select_function(0)(3) == 6 && select_function(1)(3) == 4;
  ok = ok && add_one(8) == 9;
  long long (*wide)(long long) = identity;
  long long result = wide(1073741824LL);
  ok = ok && result == 1073741824LL;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
