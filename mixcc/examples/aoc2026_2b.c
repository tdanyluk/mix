#include <mix.h>
#include <stdlib.h>

char buffer[TERM_BUF_CHARS];
char output[TERM_BUF_CHARS];

int freq[6];

int numeric_code(char c) {
  switch (c) {
    case 'r': return 0;
    case 'o': return 1;
    case 'y': return 2;
    case 'g': return 3;
    case 'b': return 4;
    case 'v': return 5;
    default:  // TODO
      output[0] = 'e';
      out(output, TERM);
      exit(1);
  }
}

int normalize(int code)
{
  return code >= 6 ? code - 6 : code;
}

int main(void) {
  int prev = 0;
  int d = 0;
  int count = 0;
  for (;;) {
    in(buffer, TERM);
    for (int i = 0; i < TERM_BUF_CHARS; i++) {
      if (buffer[i] == ' ') {
        goto end;
      }
      int curr = numeric_code(buffer[i]);
      freq[curr]++;
      count++;
    }
  }
end:;
  for(int i = 0; i<count; i++)
  {
    int preferred = prev+6;
    int normalized = normalize(preferred);
    while(normalized == 0)
    {
      preferred--;
      normalized = normalize(preferred);
    }
    d+=preferred-prev;
    prev = normalized;
    freq[normalized]--;
  }

  chr(d, output);
  out(output, TERM);
  return 0;
}