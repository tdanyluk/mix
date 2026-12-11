#include <stdbool.h>
#include <stdio.h>

char buffer[72];

#define ROWS 141
#define COLS 141
#define TREES 1244
int tree_cols[TREES];
int* rows[ROWS + 1];

bool has_point(int r, int c) {
  if (r >= ROWS || c >= COLS) {
    return false;
  }
  int* pCol = rows[r];
  int* end = rows[r + 1];
  for (; pCol != end; pCol++) {
    if (*pCol == c) {
      return true;
    }
  }
  return false;
}

int main(void) {
  int row = 0;
  int col = 0;
  int tci = 0;
  rows[0] = &tree_cols[0];
  for (;;) {
    if (fgets(buffer, sizeof buffer, stdin) == NULL) {
      break;
    }
    for (int i = 0; i < sizeof buffer; i++) {
      if (buffer[i] == '\0') {
        break;
      }
      if (buffer[i] == '\n') {
        break;
      }
      if (buffer[i] == '#') {
        tree_cols[tci++] = col;
      }
      col++;
      if (col == COLS) {
        row++;
        col = 0;
        rows[row] = &tree_cols[tci];
      }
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

  printf("%d\n", squares);
  return 0;
}