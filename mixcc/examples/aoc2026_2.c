#include <mix.h>

char buffer[TERM_BUF_CHARS];

int numeric_code(char c)
{
  switch(c)
  {
    case 'r': return 0;
    case 'o': return 1;
    case 'y': return 2;
    case 'g': return 3;
    case 'b': return 4;
    case 'v': return 5;
    default: //TODO
    buffer[0] = 'e';
    out(buffer, TERM);
    exit(1);
  }
}

int dist(int from, int to)
{
  if(to <= from) to += 6;
  return to - from;
}

int main(void) {
  int prev = -1;
  int d = 0;
  for (;;) {
    in(buffer, TERM);
    for(int i = 0; i<TERM_BUF_CHARS; i++)
    {
      if(buffer[i] == ' ')
      {
        chr(d, buffer);
        out(buffer, TERM);
        return 0;
      }
      int curr = numeric_code(buffer[i]);
      if(prev != -1)
      {
        d += dist(prev, curr);
      }
    }
  }
  buffer[0] = 'e';
  out(buffer, TERM);
  return 1;
}