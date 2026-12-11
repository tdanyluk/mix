#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define ROWS 141
#define COLS 141
#define TREES 1244
int tree_cols[TREES];
int* rows[ROWS + 1];

bool has_point(int r, int c) {
  if (r < 0 || r >= ROWS || c < 0 || c >= COLS) {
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
  char buffer[70];
  rows[0] = &tree_cols[0];
  for (;;) {
    memset(buffer, 0xff, sizeof(buffer));
    if (!fgets(buffer, sizeof(buffer), stdin))
      break;
    // Locate the terminator even if the input contains an embedded NUL.
    size_t length = sizeof(buffer) - 1;
    while ((unsigned char)buffer[length] == (unsigned char)0xff)
      length--;
    for (size_t i = 0; i < length; i++) {
      char ch = buffer[i];
      if (ch == '\n') {
        if (row >= ROWS || col != COLS) {
          fputs("Invalid input row\n", stderr);
          return 1;
        }
        rows[++row] = &tree_cols[tci];
        col = 0;
        continue;
      }
      if (row >= ROWS || col >= COLS || (ch != '.' && ch != '#')) {
        fputs("Invalid input grid\n", stderr);
        return 1;
      }
      if (ch == '#') {
        if (tci == TREES) {
          fputs("Too many trees\n", stderr);
          return 1;
        }
        tree_cols[tci++] = col;
      }
      col++;
    }
  }
  if (ferror(stdin)) {
    perror("Reading input");
    return 1;
  }
  if (col) {
    if (row >= ROWS || col != COLS) {
      fputs("Invalid input row\n", stderr);
      return 1;
    }
    rows[++row] = &tree_cols[tci];
  }
  if (row != ROWS) {
    fputs("Invalid input row count\n", stderr);
    return 1;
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

  printf("%010d\n", squares);
  return 0;
}