#include <mix.h>
int buf[14];
int memo[30];
int fib(int n) { if (n < 2) return n; if (memo[n]) return memo[n]; int v = fib(n - 1) + fib(n - 2); memo[n] = v; return v; }
int apply(int (*f)(int), int x) { int s = 0; for (int i = 0; i < 4; i++) s += f(x + i); return s; }
int twice(int x) { return 2 * x; }
int walk(int *p, int n) { int s = 0; for (int i = 0; i < n; i++) { s += p[i] * i; p[i] = s % 97; } return s; }
int arr[20];
int main(void) {
  int t = fib(25) % 100000;
  t += apply(twice, 5) + apply(fib, 3);
  for (int i = 0; i < 20; i++) arr[i] = 20 - i;
  int w = 0;
  for (int k = 0; k < 3; k++) w += walk(arr + k, 20 - k);
  int x = 0, y = 1;
  for (int i = 0; i < 30; i++) { int z = x + y; x = y; y = z % 9973; }
  char c[10];
  for (int i = 0; i < 10; i++) c[i] = i * 5;
  int cs = 0;
  for (int i = 9; i >= 0; i--) cs = cs * 3 + c[i];
  chr((t * 7 + w + y) % 1000000 * 1000 + cs % 1000, buf);
  out(buf, TERM);
  return 0;
}
