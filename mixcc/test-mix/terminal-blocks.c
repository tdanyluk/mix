#include <mix.h>

char buffer[TERM_BUF_CHARS];

int main(void) {
  for (int i = 0; i < 3; i++) {
    in(buffer, TERM);
    out(buffer, TERM);
  }
  return 0;
}
