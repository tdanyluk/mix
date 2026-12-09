#include <mix.h>

int result[14];
char digits[20];

int main(void) {
  int local[14];
  char local_digits[20];
  chr(123, local);
  chr(456, digits + 5);
  chr(789, &local_digits[5]);
  chr(num(local) == 123 && num(digits + 5) == 456 &&
      num(&local_digits[5]) == 789, result);
  out(result, 19);
  return 0;
}
