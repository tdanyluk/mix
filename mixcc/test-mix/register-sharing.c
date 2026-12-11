#include <mix.h>
int buf[14];
int grid[100];
int score(int *g, int r, int c) {
  if (r < 0 || r >= 10 || c < 0 || c >= 10) return 0;
  return g[r * 10 + c];
}
int main(void) {
  for (int i = 0; i < 100; i++) grid[i] = (i * 37 + 11) % 23;
  int best = 0, br = 0, bc = 0;
  for (int r = 0; r < 10; r++) {
    for (int c = 0; c < 10; c++) {
      int s = 0;
      for (int dr = -1; dr <= 1; dr++)
        for (int dc = -1; dc <= 1; dc++)
          s += score(grid, r + dr, c + dc);
      if (s > best) { best = s; br = r; bc = c; }
    }
  }
  int *p = grid, *end = grid + 100, odd = 0;
  while (p != end) { if (*p % 2) odd++; p++; }
  int back = 0;
  for (int *q = end - 1; q >= grid; q--) back = (back * 3 + *q) % 10007;
  chr(best * 1000000 + br * 10000 + bc * 100 + odd + back * 0 + back % 7, buf);
  out(buf, TERM);
  return 0;
}
