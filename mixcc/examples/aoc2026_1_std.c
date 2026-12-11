#define __STDC_WANT_LIB_EXT1__ 1
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

char *gets_s(char *buffer, size_t size);

int freq[1000];
int nums[3];
int freqs[3];
char buffer[70];

int main(void) {
  while (gets_s(buffer, sizeof(buffer)) != NULL) {
    int n = atoi(buffer);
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

  printf("%010u\n", (unsigned)(nums[0] * nums[1] * nums[2]));
  return 0;
}
