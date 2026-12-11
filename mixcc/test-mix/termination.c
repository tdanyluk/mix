#include <mix.h>
#include <stdlib.h>

char buffer[TERM_BUF_CHARS];

void stop(int value) {
  exit(value + 1);
}

int main(void) {
  in(buffer, TERM);
  switch (buffer[0]) {
    case 'A': return 42;
    case 'B': return -1;
    case 'C': return 0;
    case 'D': return 300;
    case 'E': exit(7);
    case 'F': exit(0);
    case 'G': stop(8); break;
  }
}
