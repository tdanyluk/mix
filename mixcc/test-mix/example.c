void out(void *address, int device);
void chr(int value, void *address);

int buffer[14];

int sum(int n) {
  int a[4];
  int i;
  int total;
  i = 0;
  total = 0;
  while (i < 4) {
    a[i] = n + i;
    total = total + a[i];
    i = i + 1;
  }
  return total;
}

int main(void) {
  chr(sum(7), buffer);
  out(buffer, 19);
  return 0;
}
