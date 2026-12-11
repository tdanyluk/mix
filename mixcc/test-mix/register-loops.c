#include <mix.h>
int buf[14];
int data[50];
int *rows[6];
int calls;
int bump(int x) { calls++; return x * 3 + 1; }
int sum_range(int *b, int *e) { int s = 0; for (; b != e; b++) s += *b; return s; }
int count_down(int n) { int c = 0; for (int i = 10; i >= 0; i--) { if (i < n) c += i; } return c; }
int nested(void) {
  int t = 0;
  for (int i = 0; i < 7; i++)
    for (int j = 6; j > i; j -= 2)
      for (int k = 0; k <= 3; k += 1)
        t += i * 100 + j * 10 + k + bump(k);
  return t;
}
int seq(void) {
  int t = 0;
  for (int a = 0; a < 5; a++) t += a;
  for (int b = 3; b < 9; b++) t += b * bump(b);
  for (int c = 0; c < 4; c++) { int *p = rows[c]; for (int *q = p; q != rows[c + 1]; q++) t += *q * c; }
  return t;
}
int main(void) {
  for (int i = 0; i < 50; i++) data[i] = i * 7 % 13 - 4;
  for (int r = 0; r < 6; r++) rows[r] = &data[r * 8];
  int total = sum_range(data, data + 50);
  total = total * 31 + count_down(6);
  total = total * 31 + nested();
  total = total % 1000003 * 17 + seq();
  int acc = 0;
  for (int *p = data; p < data + 50; p += 3) acc += *p - p[1];
  total = total % 1000003 + acc * 101 + calls;
  chr(total, buf);
  out(buf, TERM);
  return 0;
}
