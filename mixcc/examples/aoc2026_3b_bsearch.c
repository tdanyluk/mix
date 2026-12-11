#include <mix.h>
#include <stdbool.h>
#include <stdlib.h>

char buffer[TERM_BUF_CHARS];
char output[TERM_BUF_CHARS];

#define ROWS 141
#define COLS 141
#define TREES 1244
int tree_cols[TREES];
int* rows[ROWS + 1];

int compare_columns(const void *key, const void *element) {
  int a = *(const int *)key;
  int b = *(const int *)element;
  return (a > b) - (a < b);
}

bool has_point(int r, int c) {
  if (r >= ROWS || c >= COLS) {
    return false;
  }
  int* begin = rows[r];
  return bsearch(&c, begin, rows[r + 1] - begin, sizeof(*begin),
                 compare_columns) != NULL;
}

int main(void) {
  int row = 0;
  int col = 0;
  int tci = 0;
  rows[0] = &tree_cols[0];
  for (;;) {
    in(buffer, TERM);
    if (buffer[0] == ' ') {
      break;
    }
    for (int i = 0; i < TERM_BUF_CHARS; i++) {
      if (buffer[i] == ' ') {
        row++;
        col = 0;
        rows[row] = &tree_cols[tci];
        break;
      }
      if (buffer[i] == '#') {
        tree_cols[tci++] = col;
      }
      col++;
    }
  }

  int squares = 0;
  for (row = 0; row < ROWS; row++) {
    int* begin = rows[row];
    int* end = rows[row + 1];
    for (int* pCol = begin; pCol != end; pCol++) {
      col = *pCol;
      for (int row2 = row; row2 < ROWS; row2++) {
        int down_step = row2 - row;
        if (down_step > col) {
          break;
        }
        int* begin = rows[row2];
        int* end = rows[row2 + 1];
        for (int* pCol2 = begin; pCol2 != end; pCol2++) {
          int col2 = *pCol2;
          if (col2 > col) {
            int right_step = col2 - col;
            if (right_step >= COLS - col || right_step >= ROWS - row ||
                down_step + right_step >= ROWS - row) {
              break;
            }
            if (has_point(row + down_step, col + right_step) &&
                has_point(row + right_step, col - down_step) &&
                has_point(row + down_step + right_step,
                          col + right_step - down_step)) {
              squares++;
            }
          }
        }
      }
    }
  }

  chr(squares, output);
  out(output, TERM);
  return 0;
}
