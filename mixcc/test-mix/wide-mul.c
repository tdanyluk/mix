#include <mix.h>

int result[14];

int main(void) {
  long long base = 1073741824LL;
  long long max_word = 1073741823LL;
  long long negative = -17LL;
  int ok = 1;
  if (base * 2 != 2147483648LL ||
      max_word * max_word != 1152921502459363329LL ||
      negative * base != -18253611008LL ||
      negative * -3 != 51 ||
      (base + 1) * (base - 1) != 1152921504606846975LL ||
      negative * 0 != 0)
    ok = 0;
  chr(ok, result);
  out(result, 19);
  return 0;
}
