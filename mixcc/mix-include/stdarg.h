#ifndef MIX_STDARG_H
#define MIX_STDARG_H

// Just to silence the clang check
#ifndef __MIXCC__
#define __va_area__ ((int*)0)
#endif

typedef int *va_list;

#define va_start(ap, last) ((ap) = __va_area__)
#define va_arg(ap, type) \
  (*(type *)(void *)((ap += (sizeof(type) + 4) / 5) - (sizeof(type) + 4) / 5))
#define va_copy(dest, src) ((dest) = (src))
#define va_end(ap) ((void)0)

#endif
