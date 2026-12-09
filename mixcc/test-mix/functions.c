void out(void *, int);
void chr(int, void *);
int result[14];
int touched;

int factorial(int n) {
  if (n <= 1)
    return 1;
  return n * factorial(n - 1);
}

int combine(int a, int b, int c) {
  return a * 100 + b * 10 + c;
}

int touch(void) {
  touched = 1;
  return 1;
}

int main(void) {
  int ok;
  ok = (factorial(6) == 720) * (combine(1, 2, 3) == 123);
  ok = ok * (-17 / 5 == -3) * (-17 % 5 == -2);
  ok = ok * (1073741823 > 1000000000);
  ok = ok * (0 && touch() ? 0 : 1);
  ok = ok * (1 || touch()) * (touched == 0);
  chr(ok, result);
  out(result, 19);
  return 0;
}
