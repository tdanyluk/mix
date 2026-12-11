#ifndef MIX_STDIO_H
#define MIX_STDIO_H

#include "mix.h"
#include "stddef.h"

typedef int FILE;
#define stdin (FILE*)0

char* fgets(char* str, int count, FILE* stream);
int printf(const char* format, ...);

/* Terminal-only subset: blank blocks are EOF. */
static inline char* __fgets_stdin(char* str, int count) {
  static char buffer[TERM_BUF_CHARS];
  static int position;
  static int length;
  static int newline;
  static int ended;
  if (count <= 0)
    return NULL;
  int i = 0;
  while (i < count - 1) {
    if (position == length) {
      if (newline) {
        newline = 0;
        str[i++] = '\n';
        break;
      }
      if (ended)
        break;
      in(buffer, TERM);
      length = TERM_BUF_CHARS;
      while (length > 0 && buffer[length - 1] == ' ')
        length--;
      position = 0;
      if (length == 0) {
        ended = 1;
        break;
      }
      newline = length < TERM_BUF_CHARS;
    }
    str[i++] = buffer[position++];
  }
  if (i == 0 && count > 1)
    return NULL;
  str[i] = '\0';
  return str;
}

static inline int __printf_d(int num) {
  static char buffer[TERM_BUF_CHARS];
  int negative = num < 0;
  int length = 0;
  if (negative)
    num = -num;
  do {
    buffer[length++] = '0' + num % 10;
    num /= 10;
  } while (num);
  if (negative)
    buffer[length++] = '-';
  for (int i = 0; i < length / 2; i++) {
    char ch = buffer[i];
    buffer[i] = buffer[length - i - 1];
    buffer[length - i - 1] = ch;
  }
  for (int i = length; i < TERM_BUF_CHARS; i++)
    buffer[i] = ' ';
  out(buffer, TERM);
  return length + 1;
}

#endif
