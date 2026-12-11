#include <mix.h>
#include <stddef.h>

int output[14];
int values[6];
long long wide[3];
int *table[3];
char bytes[10];

int *through_void(void *p) {
  return p;
}

int main(void) {
  int ok = 1;
  int *p = values;
  char *c = (char *)p;
  void *v = p + 2;
  ok = ok && c == (char *)values && (char *)(p + 1) == c + 5;
  ok = ok && (int *)(c + 10) == &values[2] && through_void(v) == &values[2];
  ok = ok && (int *)v - p == 2 && &values[5] - p == 5;
  ok = ok && &wide[2] - wide == 2 && (char *)&wide[1] - (char *)wide == 10;
  *(int *)(c + 15) = 7;
  ok = ok && values[3] == 7;
  table[1] = &values[3];
  int **q = table;
  ok = ok && *q[1] == 7 && **(q + 1) == 7 && (char *)(q + 2) - (char *)q == 10;
  char *b = bytes;
  b[7] = 9;
  ok = ok && *(b + 7) == 9 && bytes + 7 == b + 7;
  void *null = NULL;
  int *ip = null;
  ok = ok && ip == NULL && !ip && p != NULL;
  chr(ok, output);
  out(output, TERM);
  return 0;
}
