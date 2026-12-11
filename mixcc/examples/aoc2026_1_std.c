#include <stdio.h>

int freq[1000];
int nums[3];
int freqs[3];
char buffer[72];

int main(void) {
  while (fgets(buffer, sizeof buffer, stdin) != NULL) {
    int n = 0;
    for (char *p = buffer; *p >= '0' && *p <= '9'; p++)
      n = n * 10 + (*p - '0');
    freq[n] += 1;
  }

  for (int i = 0; i < 1000; i++) {
    if (freq[i] > freqs[2]) {
      freqs[2] = freq[i];
      nums[2] = i;
    }
    for (int j = 1; j >= 0; j--) {
      if (freqs[j + 1] > freqs[j]) {
        int f = freqs[j];
        int n = nums[j];
        freqs[j] = freqs[j + 1];
        nums[j] = nums[j + 1];
        freqs[j + 1] = f;
        nums[j + 1] = n;
      }
    }
  }

  printf("%d\n", nums[0] * nums[1] * nums[2]);
  return 0;
}
