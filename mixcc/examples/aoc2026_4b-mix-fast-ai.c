#include <mix.h>
#include <stdbool.h>

void exit(int status);

/* Symbols: '.' = 0, r o y g b v = 1..6.  Ten symbols per word in base 8,
   first symbol most significant.  W[c*11+d] = c * 8^(9-d) for d < 10 and
   W[c*11+10] = 0, so a pointer w to W[d] encodes/decodes digit d using
   only constant offsets w[11*c]; the zero column stops dot-skipping loops
   at the end of a word.  W[88 + c*11 + d] = c: after walking t = w + 11*c,
   t[88] is the symbol. */

char ib[TERM_BUF_CHARS];
int buf[2050];         /* 20500 symbols */
int W[176];
int P8[10];
int A[129];            /* s[0..128) as symbols, A[128] = -1 sentinel */
int B[256];            /* window s[p..p+128), stored twice, circular */
int P[330];            /* unpacked pattern chunk (320) + sentinels */
int acc;               /* word being packed */
int *gw;               /* weight pointer for the current digit */

int gch;               /* char being packed */

/* acc += weight of non-dot char gch at the current digit */
void addc(void) {
  switch (gch) {
  case 'y': acc = acc + gw[33]; return;
  case 'r': acc = acc + gw[11]; return;
  case 'o': acc = acc + gw[22]; return;
  case 'g': acc = acc + gw[44]; return;
  case 'b': acc = acc + gw[55]; return;
  case 'v': acc = acc + gw[66]; return;
  }
  exit(1);
}

int main(void) {
  {
    int pw = 1;
    for (int d = 9; d >= 0; d--) {
      for (int c = 0; c < 8; c++) {
        W[c * 11 + d] = c * pw;
        W[88 + c * 11 + d] = c;
      }
      P8[d] = pw;
      pw *= 8;
    }
  }
  int *wend = W + 10;
  int len;

  /* ---- read & pack input ---- */
  {
    int *bp = buf;
    int *bufend = buf + 2034;
    int *w = W;
    int *wlast = W + 9;
    acc = 0;
#define STEP(n)                                                               \
  if (ib[n] != '.') {                                                         \
    if ((gch = ib[n]) == ' ')                                                 \
      goto line_done;                                                         \
    gw = w;                                                                   \
    addc();                                                                   \
  }                                                                           \
  if (w == wlast) {                                                           \
    *bp = acc;                                                                \
    if (bp == bufend)                                                         \
      exit(1);                                                                \
    bp++;                                                                     \
    acc = 0;                                                                  \
    w = W;                                                                    \
  } else                                                                      \
    w++;
    while (true) {
      in(ib, TERM);
      if (ib[0] == ' ')
        break;
      STEP(0) STEP(1) STEP(2) STEP(3) STEP(4)
      STEP(5) STEP(6) STEP(7) STEP(8) STEP(9)
      for (int i = 10; i < 70; i++) {
        STEP(i)
      }
    line_done:;
    }
    *bp = acc;
    len = (bp - buf) * 10 + (w - W);
  }

  /* A[j] = s[j] for j < 128; B[x % 128] = B[x % 128 + 128] = s[x] for the
     window of price 1 (x = 1..128). */
  for (int j = 0; j < 129; j++) {
    int x = buf[j / 10] / P8[j % 10] % 8;
    if (j < 128)
      A[j] = x;
    if (j > 0) {
      B[j % 128] = x;
      B[j % 128 + 128] = x;
    }
  }
  A[128] = -1;

  /* window decoder state: next symbol is s[price + 128] */
  int *qp = buf + 12;            /* position 129 = word 12, digit 9 */
  int qr = buf[12] % P8[8];
  int *qw = W + 9;
  int *pb = B + 1;
  int *bmid = B + 128;

  int price;
  for (price = 1; price < len; price++) {
    /* ---- quick necessary test: s[j] vs s[j + price], j < 128 ---- */
    bool ok;
    {
      int *a = A;
      int *b = pb;
#define CHK(k)                                                                \
  if (a[k] != 0) {                                                            \
    if (a[k] < 0) {                                                           \
      ok = true;                                                              \
      break;                                                                  \
    }                                                                         \
    if (b[k] != 0 && b[k] != a[k]) {                                          \
      ok = false;                                                             \
      break;                                                                  \
    }                                                                         \
  }
      while (true) {
        CHK(0) CHK(1) CHK(2) CHK(3)
        a += 4;
        b += 4;
      }
    }

    if (ok) {
      /* ---- exact test, in chunks of up to 320 classes ---- */
      for (int k0 = 0; ok && k0 < price; k0 += 320) {
        int m = price - k0;
        if (m > 320)
          m = 320;
        for (int i = 0; i < 320; i++)
          P[i] = 0;
        for (int base = k0; ok && base < len; base += price) {
          int l = len - base;
          if (l > m)
            l = m;
          int *sp = buf + base / 10;
          int d = base % 10;
          int sr = *sp;
          if (d != 0)
            sr = sr % P8[d - 1];
          int *sw = W + d;
          /* P[l..l+9] = -1 marks the end of the segment for non-dots;
             the segment is either a full chunk or the last one */
          int *pend = P + l;
          for (int *z = pend; z != pend + 10; z++)
            *z = -1;
          int *pj = P;
          int c;
          while (true) {
            while (sr < sw[11]) {
              sw++;
              pj++;
            }
            if (sw == wend) {
              if (pj >= pend)
                break;
              sp++;
              sr = *sp;
              sw = W;
              continue;
            }
            if (sr >= sw[44]) {
              if (sr >= sw[66]) {
                c = 6;
                sr = sr - sw[66];
              } else if (sr >= sw[55]) {
                c = 5;
                sr = sr - sw[55];
              } else {
                c = 4;
                sr = sr - sw[44];
              }
            } else if (sr >= sw[22]) {
              if (sr >= sw[33]) {
                c = 3;
                sr = sr - sw[33];
              } else {
                c = 2;
                sr = sr - sw[22];
              }
            } else {
              c = 1;
              sr = sr - sw[11];
            }
            if (*pj == 0)
              *pj = c;
            else if (*pj != c) {
              if (*pj < 0)
                break;
              ok = false;
              break;
            }
            sw++;
            pj++;
          }
        }
      }
      if (ok)
        break;
    }

    /* ---- slide window: append s[price + 128] ---- */
    {
      int *t = qw;
      while (qr >= t[11])
        t += 11;
      qr = qr - *t;
      int x = t[88];
      *pb = x;
      pb[128] = x;
      pb++;
      if (pb == bmid)
        pb = B;
      qw++;
      if (qw == wend) {
        qw = W;
        qp++;
        qr = *qp;
      }
    }
  }
  if (len == 0)
    price = 1;

  for (int i = 0; i < 70; i++)
    ib[i] = ' ';
  chr(price, ib);
  out(ib, TERM);
  return 0;
}
