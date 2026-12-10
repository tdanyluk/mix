#include <mix.h>

int result[14];
int calls;

int condition(void) {
  calls = calls + 1;
  return calls < 3;
}

int main(void) {
  int count = 0;
  while (1) {
    count = count + 1;
    if (count < 3)
      continue;
    break;
  }
  for (; 1;) {
    count = count + 1;
    break;
  }
  while (0)
    count = count + 100;
  while (condition())
    count = count + 1;
  chr(count == 6 && calls == 3, result);
  out(result, 19);
  return 0;
}
