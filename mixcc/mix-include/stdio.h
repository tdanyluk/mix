#ifndef MIX_STDIO_H
#define MIX_STDIO_H

#include "mix.h"
#include "stddef.h"

typedef int FILE;
#define stdin (FILE*)0

char* fgets(char* str, int count, FILE* stream);
int printf(const char* format, ...);

static char __stdio_buffer[TERM_BUF_CHARS];

/* Terminal-only subset: each call reads one block, and blank blocks are EOF. */
static inline char* __fgets_72_stdin(char* str) {
  static int ended;
  if (ended)
    return NULL;
  in(__stdio_buffer, TERM);
  int length = TERM_BUF_CHARS;
  while (length > 0 && __stdio_buffer[length - 1] == ' ')
    length--;
  if (length == 0) {
    ended = 1;
    return NULL;
  }
  for (int i = 0; i < length; i++)
    str[i] = __stdio_buffer[i];
  str[length] = '\n';
  str[length + 1] = '\0';
  return str;
}

static inline int __printf_d(int num) {
  int negative = num < 0;
  int length = 0;
  if (negative)
    num = -num;
  do {
    __stdio_buffer[length++] = '0' + num % 10;
    num /= 10;
  } while (num);
  if (negative)
    __stdio_buffer[length++] = '-';
  for (int i = 0; i < length / 2; i++) {
    char ch = __stdio_buffer[i];
    __stdio_buffer[i] = __stdio_buffer[length - i - 1];
    __stdio_buffer[length - i - 1] = ch;
  }
  for (int i = length; i < TERM_BUF_CHARS; i++)
    __stdio_buffer[i] = ' ';
  out(__stdio_buffer, TERM);
  return length + 1;
}

#endif
