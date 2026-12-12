#include <mix.h>
#include <stdarg.h>

int result[14];

int sum(int base, int count, ...) {
  va_list args;
  va_list copy;
  va_start(args, count);
  va_copy(copy, args);
  int first = count ? va_arg(copy, int) : 0;
  int value = base;
  for (int i = 0; i < count; i++)
    value += va_arg(args, int);
  va_end(copy);
  va_end(args);
  return value + first;
}

int pointers(int unused, ...) {
  va_list args;
  va_start(args, unused);
  int *number = va_arg(args, int *);
  char *letter = va_arg(args, char *);
  return *number + *letter;
}

int character(char prefix, ...) {
  va_list args;
  va_start(args, prefix);
  return prefix + va_arg(args, int);
}

int recursive(int depth, ...) {
  va_list args;
  va_start(args, depth);
  int value = va_arg(args, int);
  return depth ? value + recursive(depth - 1, value) : 0;
}

long long wide(long long base, int unused, ...) {
  va_list args;
  va_start(args, unused);
  long long value = va_arg(args, long long);
  int extra = va_arg(args, int);
  return base + value + extra;
}

int main(void) {
  unsigned char small = 3;
  int n = 7;
  char c = 'A';
  int (*indirect)(int, int, ...) = sum;
  int ok = sum(1, 0) == 1 && sum(1, 3, 2, small, 4) == 12;
  ok = ok && indirect(1, 2, 4, 5) == 14;
  ok = ok && pointers(0, &n, &c) == 8;
  ok = ok && character('A', 9) == 10;
  ok = ok && recursive(3, 5) == 15;
  ok = ok && wide(1073741824LL, 0, 1073741824LL, 3) == 2147483651LL;
  chr(ok, result);
  out(result, 19);
  return 0;
}
