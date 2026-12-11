#ifndef MIX_OPT_H
#define MIX_OPT_H

#include <stdbool.h>

typedef struct {
  char *text;         // generated code; replaced by the optimized code
  char *entry;        // label that callers jump to
  bool keeps_i5;      // never returns, so it may change rI5
  int ncandidates;
  char **candidates;  // operands of locals that may live in an index register
} MixFunction;

// Optimizes the MIXAL text of every function of a program.
void mix_optimize_program(MixFunction *fns, int n);

// Counts the instruction words in MIXAL code text.
int mix_count_words(char *text);

#endif
