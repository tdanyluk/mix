#include <mix.h>
#include <stdbool.h>
#include <stdio.h>

int output[14];
bool global;
bool global_array[7];

bool truth(bool value) {
  return value;
}

_Bool result(int value) {
  if (value)
    return -7;
  return 0;
}

int main(void) {
  bool flags[3] = {false, 17, -2};
  bool constant_size[(_Bool)99];
  int ok = sizeof(bool) == sizeof(char) && sizeof(bool) == 1 &&
           sizeof(flags) == 3 && sizeof(constant_size) == 1 &&
           sizeof(+global) == sizeof(int) && sizeof(+(char)1) == sizeof(int);
  ok = ok && flags[0] == 0 && flags[1] == 1 && flags[2] == 1;
  ok = ok && flags[1] + flags[1] + flags[1] == 3;
  ok = ok && ((_Bool)0 == 0) && ((_Bool)-1 == 1) && ((_Bool)64 == 1);
  ok = ok && truth(0) == 0 && truth(2) == 1 &&
       result(0) == 0 && result(1) == 1;

  global = 42;
  global_array[1] = -3;
  bool *p = &global_array[1];
  ok = ok && global == 1 && *p == 1 && (_Bool)p == 1 &&
       (_Bool)(int *)0 == 0;
  *p = 0;
  ok = ok && global_array[1] == 0;
  global_array[4] = true;
  global_array[5] = true;
  global_array[6] = true;
  global_array[5] = false;
  ok = ok && global_array[4] == 1 && global_array[5] == 0 &&
       global_array[6] == 1 && &global_array[5] - &global_array[4] == 1;

  switch (global) {
    case 1: break;
    default: ok = 0;
  }
  printf("%d\n", flags[1]);
  printf("%d\n", flags[0]);
  chr(ok, output);
  out(output, TERM);
  return 0;
}
