int count;

int main(void) {
  if (count++ == 0)
    return main() + 42;
}
