#include <mix.h>

typedef int number;
int result[14];
int first[2], second[3];
char plain[6];
unsigned char letters[6];
int (*matrix_ptr)[2];

int identity(int value) {
  return value;
}

int main(void) {
  number value = 4;
  int row[2] = {2, 3};
  int *pointer = &value;
  int (*row_pointer)[2] = &row;
  int total = 0;
  for (int i = 0; i < 1; i = i + 1)
    total = total + i;
  chr(identity(*pointer + row[0] + total), result);
  out(result, 19);
  return 0;
}
