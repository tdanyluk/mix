#include <mix.h>

int freq[1000];
char buffer[TERM_BUF_CHARS];

int nums[3];
int freqs[3];

int main(void) {
  for (;;) {
    in(buffer, TERM);
    if (buffer[0] == ' ') {
      break;
    }

    int n = buffer[0] - '0';
    n *= 10;
    n += buffer[1] - '0';
    n *= 10;
    n += buffer[2] - '0';
    freq[n] += 1;
  }

  for (int i = 0; i < 1000; i++) {
    if (freq[i] == 0)
      continue;
    if (freq[i] < freqs[2] || freqs[2] == 0) {
      freqs[2] = freq[i];
      nums[2] = i;
      for (int j = 1; j >= 0; j--) {
        if (freqs[j + 1] < freqs[j] || freqs[j] == 0) {
          int f = freqs[j];
          int n = nums[j];
          freqs[j] = freqs[j + 1];
          nums[j] = nums[j + 1];
          freqs[j + 1] = f;
          nums[j + 1] = n;
        }
      }
    }
  }

  chr(nums[0] * nums[1] * nums[2], buffer);
  out(buffer, TERM);
  return 0;
}