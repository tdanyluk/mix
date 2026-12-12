#include <mix.h>

int result[14];

int first(void) {
  static int first_state[2];
  int first_local = 2;
  first_state[0] = first_state[0] + first_local;
  return first_state[0];
}

int second(void) {
  static int second_state[3];
  int second_local = 3;
  second_state[0] = second_state[0] + second_local;
  return second_state[0];
}

int main(void) {
  chr(first() == 2 && second() == 3 && first() == 4 && second() == 6, result);
  out(result, 19);
  return 0;
}
