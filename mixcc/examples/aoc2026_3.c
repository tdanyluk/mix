#include <mix.h>
#include <stdbool.h>

char buffer[TERM_BUF_CHARS];
char output[TERM_BUF_CHARS];

#define ROWS 141
#define TREES 1244
int tree_cols[TREES];
int* rows[ROWS+1];

bool has_points(int r, int c1, int c2)
{
  int* pCol = rows[r];
  int* end = rows[r+1];
  for(; pCol != end; pCol++)
  {
    if(*pCol == c1)
    {
      break;
    }
  }
  if(pCol == end)
  {
    return false;
  }
  for(; pCol != end; pCol++)
  {
    if(*pCol == c2)
    {
      return true;
    }
  }
  return false;
}

int main(void) {
  int row = 0;
  int col = 0;
  int tci = 0;
  for (;;) {
    in(buffer, TERM);
    if(buffer[0] == ' ')
    {
      break;
    }
    for (int i = 0; i < TERM_BUF_CHARS; i++) {
      if (buffer[i] == ' ') {
        row++;
        col = 0;
        break;
      }
      if(col == 0)
      {
        rows[row] = &tree_cols[tci];
        if(buffer[i] == '#')
        {
          tree_cols[tci++] = col;
        }
      }
      col++;
    }
  }
  rows[ROWS] = &tree_cols[tci];

  int squares = 0;
  for(row = 0; row<ROWS; row++)
  {
    int* begin = rows[row];
    int* end = rows[row+1];
    for(int* pCol = begin; pCol != end; pCol++){
      col = *pCol;
      for(int* pCol2 = pCol+1; pCol2 != end; pCol2++)
      {
        int size = pCol2-pCol;
        int col2 = *pCol2;
        if(has_points(row + size, col, col2)){
          squares++;
        }
      }
    }
  }

  chr(squares, output);
  out(output, TERM);
  return 0;
}