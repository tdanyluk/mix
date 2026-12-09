int recurse(int n) {
  return recurse(n + 1);
}

int main(void) {
  return recurse(0);
}
