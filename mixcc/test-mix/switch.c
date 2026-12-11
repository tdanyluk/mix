#include <mix.h>

int result[14];
int calls;

int select_value(int value) {
  calls++;
  return value;
}

int main(void) {
  int ok = 1;
  int value = 0;
  switch (select_value('r')) {
    case 'o': value = 100; break;
    case 'r': value = 1;
    case 'y': value += 2; break;
    default: value = 100;
  }
  ok = ok && value == 3 && calls == 1;
  switch (5) {
    case 2 ... 4: ok = 0; break;
    case 5 ... 7:
      switch (2) {
        case 2: value = 7; break;
        default: ok = 0;
      }
      break;
    default: ok = 0;
  }
  switch (10) {
    case 1: ok = 0;
  }
  for (int i = 0; i < 3; i++) {
    switch (i) {
      case 1: continue;
      default: value++;
    }
  }
  ok = ok && value == 9;
  chr(ok, result);
  out(result, TERM);
  return 0;
}
