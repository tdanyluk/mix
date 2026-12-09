void in(void *, int);
void out(void *, int);
char data[70];

int main(void) {
  in(data, 19);
  data[0] = 2;
  out(data, 19);
  return 0;
}
