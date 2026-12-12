#include <mix.h>

int result[14];
int public_buffer[2];
static int unused_buffer[17];
static int LDA[31];
static int live_buffer[3];
static int unused_only_in_dead_function[19];

static int dead_function(void) {
  static int dead_local[23];
  return unused_only_in_dead_function[0] + dead_local[0];
}

int read_buffer(int *p) {
  return *p;
}

int main(void) {
  static int live_local[2];
  static int unused_local[29];
  live_buffer[0] = 4;
  live_local[0] = 5;
  chr(read_buffer(live_buffer) + read_buffer(live_local) == 9, result);
  out(result, 19);
  return 0;
}
