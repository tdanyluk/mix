#ifndef MIX_STDIO_H
#define MIX_STDIO_H

#include "mix.h"
#include "stddef.h"
#include "stdarg.h"

typedef int FILE;
#define stdin (FILE *)0
#define stdout (FILE *)1
#define EOF (-1)

static char __stdio_input[TERM_BUF_CHARS];
static int __stdio_position;
static int __stdio_length;
static int __stdio_newline;
static int __stdio_ended;
static int __stdio_has_pushback;
static int __stdio_pushback;
static char __stdio_output[TERM_BUF_CHARS];
static int __stdio_output_length;
static int __stdio_full_block;

static void __mix_on_exit(void) {
  if (__stdio_output_length) {
    for (int i = __stdio_output_length; i < TERM_BUF_CHARS; i++)
      __stdio_output[i] = ' ';
    out(__stdio_output, TERM);
    __stdio_output_length = 0;
  }
}

static int putchar(int c) {
  if (c == '\n') {
    if (__stdio_full_block)
      __stdio_full_block = 0;
    else if (__stdio_output_length)
      __mix_on_exit();
    else {
      for (int i = 0; i < TERM_BUF_CHARS; i++)
        __stdio_output[i] = ' ';
      out(__stdio_output, TERM);
    }
    return c;
  }
  if (c < 0 || c >= 56)
    return EOF;
  __stdio_full_block = 0;
  __stdio_output[__stdio_output_length++] = c;
  if (__stdio_output_length == TERM_BUF_CHARS) {
    __mix_on_exit();
    __stdio_full_block = 1;
  }
  return c;
}

static int fputs(const char *str, FILE *stream) {
  if (stream != stdout)
    return EOF;
  while (*str != '\0')
    if (putchar(*str++) == EOF)
      return EOF;
  return 0;
}

static int getchar(void) {
  if (__stdio_has_pushback) {
    __stdio_has_pushback = 0;
    return __stdio_pushback;
  }
  if (__stdio_position == __stdio_length) {
    if (__stdio_newline) {
      __stdio_newline = 0;
      return '\n';
    }
    if (__stdio_ended)
      return EOF;
    in(__stdio_input, TERM);
    __stdio_length = TERM_BUF_CHARS;
    while (__stdio_length > 0 && __stdio_input[__stdio_length - 1] == ' ')
      __stdio_length--;
    __stdio_position = 0;
    if (__stdio_length == 0) {
      __stdio_ended = 1;
      return EOF;
    }
    __stdio_newline = __stdio_length < TERM_BUF_CHARS;
  }
  return __stdio_input[__stdio_position++];
}

static int ungetc(int c, FILE *stream) {
  if (stream != stdin || c == EOF || __stdio_has_pushback)
    return EOF;
  __stdio_pushback = (unsigned char)c;
  __stdio_has_pushback = 1;
  return __stdio_pushback;
}

static char *fgets(char *str, int count, FILE *stream) {
  if (stream != stdin || count <= 0)
    return NULL;
  int i = 0;
  while (i < count - 1) {
    int c = getchar();
    if (c == EOF)
      break;
    str[i++] = c;
    if (c == '\n')
      break;
  }
  if (i == 0 && count > 1)
    return NULL;
  str[i] = '\0';
  return str;
}

static int __stdio_space(int c) {
  return c == ' ' || c == '\n';
}

static int __stdio_number(int value) {
  char digits[10];
  int length = 0;
  int written = 0;
  if (value < 0) {
    if (putchar('-') == EOF)
      return EOF;
    written++;
    value = -value;
  }
  do {
    digits[length++] = '0' + value % 10;
    value /= 10;
  } while (value);
  while (length) {
    if (putchar(digits[--length]) == EOF)
      return EOF;
    written++;
  }
  return written;
}

static int printf(const char *format, ...) {
  va_list args;
  va_start(args, format);
  int written = 0;
  while (*format != '\0') {
    int c = *format++;
    if (c == '%') {
      c = *format++;
      if (c == 'd') {
        int length = __stdio_number(va_arg(args, int));
        if (length == EOF)
          return EOF;
        written += length;
        continue;
      }
      if (c == 'c') {
        c = (unsigned char)va_arg(args, int);
      } else if (c != '%') {
        return EOF;
      }
    }
    if (putchar(c) == EOF)
      return EOF;
    written++;
  }
  return written;
}

static int scanf(const char *format, ...) {
  va_list args;
  va_start(args, format);
  int assigned = 0;
  while (*format != '\0') {
    int c = *format++;
    if (__stdio_space(c)) {
      while (__stdio_space(*format))
        format++;
      do {
        c = getchar();
      } while (__stdio_space(c));
      if (c != EOF)
        ungetc(c, stdin);
      continue;
    }
    if (c != '%') {
      int input = getchar();
      if (input == EOF)
        return assigned ? assigned : EOF;
      if (input != c) {
        ungetc(input, stdin);
        return assigned;
      }
      continue;
    }
    c = *format++;
    if (c == '%') {
      int input = getchar();
      if (input == EOF)
        return assigned ? assigned : EOF;
      if (input != '%') {
        ungetc(input, stdin);
        return assigned;
      }
      continue;
    }
    if (c != 'd' && c != 'c')
      return assigned ? assigned : EOF;
    if (c == 'c') {
      int input = getchar();
      if (input == EOF)
        return assigned ? assigned : EOF;
      *va_arg(args, char *) = input;
      assigned++;
      continue;
    }
    int input;
    do {
      input = getchar();
    } while (__stdio_space(input));
    if (input == EOF)
      return assigned ? assigned : EOF;
    int negative = 0;
    if (input == '-' || input == '+') {
      negative = input == '-';
      input = getchar();
    }
    if (input < '0' || input > '9') {
      if (input != EOF)
        ungetc(input, stdin);
      return assigned;
    }
    int value = 0;
    int overflow = 0;
    do {
      int digit = input - '0';
      if (value > 107374182 || (value == 107374182 && digit > 3))
        overflow = 1;
      else if (!overflow)
        value = value * 10 + digit;
      input = getchar();
    } while (input >= '0' && input <= '9');
    if (input != EOF)
      ungetc(input, stdin);
    if (overflow)
      return assigned ? assigned : EOF;
    *va_arg(args, int *) = negative ? -value : value;
    assigned++;
  }
  return assigned;
}

#endif
