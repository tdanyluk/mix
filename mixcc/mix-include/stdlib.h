#ifndef MIX_STDLIB_H
#define MIX_STDLIB_H

#include <stddef.h>

void exit(int status);

static inline void *bsearch(const void *key, const void *base, size_t count,
                            size_t size,
                            int (*compare)(const void *, const void *)) {
  const unsigned char *start = base;
  while (count) {
    size_t half = count / 2;
    const unsigned char *element = start + half * size;
    int order = compare(key, element);
    if (order == 0)
      return (void *)element;
    if (order < 0) {
      count = half;
    } else {
      start = element + size;
      count = count - half - 1;
    }
  }
  return NULL;
}

#endif
