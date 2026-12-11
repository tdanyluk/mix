#ifndef MIX_OPT_H
#define MIX_OPT_H

#include <stdbool.h>

typedef struct {
  char *text;         // generated code; replaced by the optimized code
  char *entry;        // label that callers jump to
} MixFunction;

// Optimizes the MIXAL text of every function of a program.
void mix_optimize_program(MixFunction *fns, int n);

// Counts the instruction words in MIXAL code text.
int mix_count_words(char *text);

#endif
