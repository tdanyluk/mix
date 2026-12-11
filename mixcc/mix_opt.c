// Size optimizations on generated MIXAL text.
//
// The MIX code generator emits one function at a time as text. This pass
// parses each function back into instructions, computes register liveness
// over its control flow graph, and applies peephole rewrites.

#include "chibicc.h"
#include "mix_opt.h"

typedef struct {
  char *label;  // label field, or NULL
  char *op;     // NULL for comment lines
  char *addr;   // address part of the operand, or NULL
  int index;    // index register 1-6, or 0
  char *field;  // text inside the parentheses, or NULL
  char *text;   // original text of comment lines
  bool dead;
} Ins;

typedef struct {
  Ins *ins;
  int len, cap;
  char *entry;  // the function's own label: jumps to it are recursive calls
} Code;

enum { REG_A = 1, REG_X = 2, ALL_REGS = 0xff };
#define REG_I(i) (1u << ((i) + 1))

enum { FLOW_NEXT, FLOW_COND, FLOW_GOTO, FLOW_CALL, FLOW_EXIT };

static char *dup_range(char *start, char *end) {
  char *s = strndup(start, end - start);
  if (!s)
    error("out of memory");
  return s;
}

static bool is_comment(Ins *in) {
  return !in->op;
}

static bool is_equ(Ins *in) {
  return in->op && !strcmp(in->op, "EQU");
}

static bool is_real(Ins *in) {
  return in->op && !in->dead && !is_equ(in);
}

static void push_ins(Code *code, Ins in) {
  if (code->len == code->cap) {
    code->cap = code->cap ? code->cap * 2 : 64;
    code->ins = realloc(code->ins, sizeof(Ins) * code->cap);
    if (!code->ins)
      error("out of memory");
  }
  code->ins[code->len++] = in;
}

static void parse_operand(Ins *in, char *operand) {
  if (!*operand)
    return;
  char *end = operand + strlen(operand);
  if (end[-1] == ')') {
    char *open = strrchr(operand, '(');
    if (open) {
      in->field = dup_range(open + 1, end - 1);
      end = open;
    }
  }
  if (end - operand >= 2 && end[-2] == ',' && end[-1] >= '1' && end[-1] <= '6') {
    in->index = end[-1] - '0';
    end -= 2;
  }
  in->addr = dup_range(operand, end);
}

static void parse_line(Code *code, char *line) {
  Ins in = {0};
  if (!*line || *line == '*') {
    in.text = strdup(line);
    push_ins(code, in);
    return;
  }
  char *p = line;
  if (*p != ' ') {
    char *start = p;
    while (*p && *p != ' ')
      p++;
    in.label = dup_range(start, p);
  }
  while (*p == ' ')
    p++;
  char *start = p;
  while (*p && *p != ' ')
    p++;
  in.op = dup_range(start, p);
  while (*p == ' ')
    p++;
  char *operand = p;
  char *end = operand + strlen(operand);
  while (end > operand && end[-1] == ' ')
    end--;
  parse_operand(&in, dup_range(operand, end));
  push_ins(code, in);
}

static Code parse_code(char *text) {
  Code code = {0};
  char *line = text;
  while (*line) {
    char *end = strchr(line, '\n');
    if (!end)
      end = line + strlen(line);
    char *copy = dup_range(line, end);
    parse_line(&code, copy);
    free(copy);
    line = *end ? end + 1 : end;
  }
  return code;
}

static char *operand_text(Ins *in) {
  if (!in->addr && !in->field)
    return NULL;
  char *index = in->index ? format(",%d", in->index) : "";
  char *field = in->field ? format("(%s)", in->field) : "";
  return format("%s%s%s", in->addr ? in->addr : "", index, field);
}

static char *render_code(Code *code) {
  char *buf = NULL;
  size_t len = 0;
  FILE *out = open_memstream(&buf, &len);
  if (!out)
    error("open_memstream: %s", strerror(errno));
  for (int i = 0; i < code->len; i++) {
    Ins *in = &code->ins[i];
    if (is_comment(in)) {
      fprintf(out, "%s\n", in->text);
      continue;
    }
    if (in->dead && !in->label)
      continue;
    char *op = in->dead ? "EQU" : in->op;
    char *operand = in->dead ? "*" : operand_text(in);
    if (in->label)
      fprintf(out, "%s%*s", in->label, strlen(in->label) < 8 ? 8 - (int)strlen(in->label) : 1, "");
    else
      fprintf(out, "        ");
    fprintf(out, "%s", op);
    if (operand)
      fprintf(out, " %s", operand);
    fprintf(out, "\n");
  }
  fclose(out);
  return buf;
}

static bool same_text(char *a, char *b) {
  return a && b && !strcmp(a, b);
}

static bool is_symbol(char *addr) {
  return addr && (isalpha((unsigned char)*addr));
}

// The symbol an operand's address is based on, or NULL for numbers.
static char *base_symbol(char *addr) {
  if (!is_symbol(addr))
    return NULL;
  char *end = addr;
  while (isalnum((unsigned char)*end))
    end++;
  return dup_range(addr, end);
}

static int reg_bit(char c) {
  if (c == 'A')
    return REG_A;
  if (c == 'X')
    return REG_X;
  if (c >= '1' && c <= '6')
    return REG_I(c - '0');
  return 0;
}

// Bit number of a register named by an opcode letter: A, X, or 1-6.
static int reg_number(char c) {
  if (c == 'A')
    return 0;
  if (c == 'X')
    return 1;
  if (c >= '1' && c <= '6')
    return c - '0' + 1;
  return -1;
}

static bool op_is(Ins *in, char *op) {
  return in->op && !strcmp(in->op, op);
}

static bool is_jump(Ins *in) {
  return in->op && in->op[0] == 'J';
}

static bool reads_memory(Ins *in) {
  char *op = in->op;
  if (!strncmp(op, "LD", 2) || !strcmp(op, "ADD") || !strcmp(op, "SUB") ||
      !strcmp(op, "MUL") || !strcmp(op, "DIV") || !strncmp(op, "CMP", 3) ||
      !strcmp(op, "MOVE") || !strcmp(op, "OUT"))
    return true;
  return false;
}

static bool writes_memory(Ins *in) {
  char *op = in->op;
  return (!strncmp(op, "ST", 2) && strlen(op) == 3) || !strcmp(op, "MOVE") ||
         !strcmp(op, "IN");
}

// Register uses and definitions of an instruction, ignoring control flow.
static void effects(Ins *in, unsigned *use, unsigned *def) {
  char *op = in->op;
  size_t n = strlen(op);
  *use = in->index ? REG_I(in->index) : 0;
  *def = 0;
  if (!strncmp(op, "LD", 2) && (n == 3 || (n == 4 && op[3] == 'N')) && reg_bit(op[2])) {
    *def |= reg_bit(op[2]);
  } else if (!strncmp(op, "ST", 2) && n == 3) {
    if (op[2] != 'Z' && op[2] != 'J')
      *use |= reg_bit(op[2]);
  } else if ((!strncmp(op, "ENT", 3) || !strncmp(op, "ENN", 3)) && n == 4 &&
             reg_bit(op[3])) {
    *def |= reg_bit(op[3]);
  } else if ((!strncmp(op, "INC", 3) || !strncmp(op, "DEC", 3)) && n == 4 &&
             reg_bit(op[3])) {
    *use |= reg_bit(op[3]);
    *def |= reg_bit(op[3]);
  } else if (!strncmp(op, "CMP", 3) && n == 4 && reg_bit(op[3])) {
    *use |= reg_bit(op[3]);
  } else if (!strcmp(op, "ADD") || !strcmp(op, "SUB") || !strcmp(op, "SLA") ||
             !strcmp(op, "SRA")) {
    *use |= REG_A;
    *def |= REG_A;
  } else if (!strcmp(op, "MUL")) {
    *use |= REG_A;
    *def |= REG_A | REG_X;
  } else if (!strcmp(op, "DIV") || !strcmp(op, "SLAX") || !strcmp(op, "SRAX") ||
             !strcmp(op, "SLC") || !strcmp(op, "SRC") || !strcmp(op, "CHAR") ||
             !strcmp(op, "NUM")) {
    *use |= REG_A | REG_X;
    *def |= REG_A | REG_X;
  } else if (!strcmp(op, "MOVE")) {
    *use |= REG_I(1);
    *def |= REG_I(1);
  } else if (!strcmp(op, "HLT")) {
    *use |= REG_A;
  } else if (!strcmp(op, "NOP") || !strcmp(op, "IN") || !strcmp(op, "OUT") ||
             !strcmp(op, "IOC")) {
  } else if (op[0] == 'J') {
    if (n >= 3 && reg_bit(op[1]))
      *use |= reg_bit(op[1]);
  } else {
    *use = ALL_REGS;
  }
}

typedef struct {
  int *real;       // indices of real instructions
  int nreal;
  int *pos;        // instruction index -> real position, or -1
  HashMap labels;  // label -> real position + 1
  unsigned *live_in, *live_out;
  int *flow, *target;
  bool *pinned;    // named by a label that is used as data (self-modified)
  bool *entry;     // control may arrive here other than from the previous word
} Flow;

static int label_position(Flow *f, char *label) {
  if (!label)
    return -1;
  int *p = hashmap_get(&f->labels, label);
  return p ? *p - 1 : -1;
}

static bool is_fail_jump(Ins *in) {
  return in->addr && !in->index && !strcmp(in->addr, "FAIL");
}

static void build_flow(Code *code, Flow *f) {
  *f = (Flow){0};
  f->real = calloc(code->len + 1, sizeof(int));
  f->pos = calloc(code->len + 1, sizeof(int));
  f->pinned = calloc(code->len + 1, sizeof(bool));
  f->entry = calloc(code->len + 1, sizeof(bool));
  StringArray pending = {0};
  HashMap data_labels = {0}, jump_labels = {0};
  for (int i = 0; i < code->len; i++) {
    Ins *in = &code->ins[i];
    f->pos[i] = -1;
    if (!is_real(in) || !is_symbol(in->addr))
      continue;
    char *sym = base_symbol(in->addr);
    hashmap_put(is_jump(in) ? &jump_labels : &data_labels, sym, (void *)1);
  }
  for (int i = 0; i < code->len; i++) {
    Ins *in = &code->ins[i];
    if (is_comment(in))
      continue;
    if (!is_real(in)) {
      if (in->label)
        strarray_push(&pending, in->label);
      continue;
    }
    int p = f->nreal++;
    f->real[p] = i;
    f->pos[i] = p;
    if (in->label)
      strarray_push(&pending, in->label);
    for (int k = 0; k < pending.len; k++) {
      int *v = malloc(sizeof(int));
      *v = p + 1;
      hashmap_put(&f->labels, pending.data[k], v);
      bool data = hashmap_get(&data_labels, pending.data[k]);
      if (data)
        f->pinned[i] = true;
      if (!data || hashmap_get(&jump_labels, pending.data[k]))
        f->entry[i] = true;
    }
    pending.len = 0;
  }
  for (int k = 0; k < pending.len; k++) {
    int *v = malloc(sizeof(int));
    *v = f->nreal + 1;
    hashmap_put(&f->labels, pending.data[k], v);
  }
  f->flow = calloc(f->nreal + 1, sizeof(int));
  f->target = calloc(f->nreal + 1, sizeof(int));
  f->live_in = calloc(f->nreal + 1, sizeof(unsigned));
  f->live_out = calloc(f->nreal + 1, sizeof(unsigned));
  for (int p = 0; p < f->nreal; p++) {
    Ins *in = &code->ins[f->real[p]];
    f->target[p] = -1;
    f->flow[p] = FLOW_NEXT;
    if (op_is(in, "HLT")) {
      f->flow[p] = FLOW_EXIT;
      continue;
    }
    if (!is_jump(in))
      continue;
    int t = in->index || !is_symbol(in->addr) ? -1 : label_position(f, in->addr);
    if (op_is(in, "JMP") && same_text(in->addr, code->entry) && !in->index)
      t = -1;
    if (op_is(in, "JMP") || op_is(in, "JSJ")) {
      if (t >= 0) {
        f->flow[p] = FLOW_GOTO;
        f->target[p] = t;
      } else if (op_is(in, "JSJ") || is_fail_jump(in)) {
        f->flow[p] = FLOW_EXIT;
      } else {
        f->flow[p] = FLOW_CALL;
      }
      continue;
    }
    f->flow[p] = FLOW_COND;
    f->target[p] = t;
  }
}

static void compute_liveness(Code *code, Flow *f) {
  unsigned *use = calloc(f->nreal + 1, sizeof(unsigned));
  unsigned *def = calloc(f->nreal + 1, sizeof(unsigned));
  for (int p = 0; p < f->nreal; p++) {
    Ins *in = &code->ins[f->real[p]];
    effects(in, &use[p], &def[p]);
    // Called code may read A and X (arguments), rI3 and rI4 (formatted I/O
    // helpers), and rI5 and rI6 (frame and stack). Callers expect results
    // in A and X and their own rI5 and rI6.
    if (f->flow[p] == FLOW_CALL)
      use[p] |= ALL_REGS & ~(REG_I(1) | REG_I(2));
    if (f->flow[p] == FLOW_EXIT && !is_fail_jump(in))
      use[p] |= op_is(in, "HLT") ? REG_A : REG_A | REG_X | REG_I(5) | REG_I(6);
  }
  bool changed = true;
  while (changed) {
    changed = false;
    for (int p = f->nreal - 1; p >= 0; p--) {
      unsigned out = 0;
      int flow = f->flow[p];
      if (flow == FLOW_NEXT || flow == FLOW_COND || flow == FLOW_CALL)
        out |= p + 1 < f->nreal ? f->live_in[p + 1] : ALL_REGS;
      if (flow == FLOW_COND || flow == FLOW_GOTO) {
        if (f->target[p] >= 0)
          out |= f->target[p] < f->nreal ? f->live_in[f->target[p]] : ALL_REGS;
        else if (!is_fail_jump(&code->ins[f->real[p]]))
          out |= ALL_REGS;
      }
      unsigned in = use[p] | (out & ~def[p]);
      if (in != f->live_in[p] || out != f->live_out[p]) {
        f->live_in[p] = in;
        f->live_out[p] = out;
        changed = true;
      }
    }
  }
  free(use);
  free(def);
}

static void free_flow(Flow *f) {
  free(f->real);
  free(f->pos);
  free(f->pinned);
  free(f->entry);
  free(f->flow);
  free(f->target);
  free(f->live_in);
  free(f->live_out);
}

static int next_real(Code *code, int i) {
  for (int j = i + 1; j < code->len; j++)
    if (is_real(&code->ins[j]))
      return j;
  return -1;
}

static void kill_ins(Ins *in) {
  in->dead = true;
}

static char *inverse_jump(char *op) {
  static char *pairs[][2] = {
    {"JL", "JGE"}, {"JE", "JNE"}, {"JG", "JLE"}, {"JOV", "JNOV"},
  };
  for (int i = 0; i < sizeof(pairs) / sizeof(*pairs); i++) {
    if (!strcmp(op, pairs[i][0]))
      return pairs[i][1];
    if (!strcmp(op, pairs[i][1]))
      return pairs[i][0];
  }
  size_t n = strlen(op);
  if (n >= 3 && op[0] == 'J' && reg_bit(op[1])) {
    char *cond = op + 2;
    static char *conds[][2] = {{"N", "NN"}, {"Z", "NZ"}, {"P", "NP"}};
    for (int i = 0; i < 3; i++) {
      if (!strcmp(cond, conds[i][0]))
        return format("J%c%s", op[1], conds[i][1]);
      if (!strcmp(cond, conds[i][1]))
        return format("J%c%s", op[1], conds[i][0]);
    }
  }
  return NULL;
}

// Plain full-word operand naming a symbol or a stack slot.
static bool plain_operand(Ins *in) {
  return in->addr && !in->field &&
         (is_symbol(in->addr) ? !in->index : in->index == 5 || in->index == 6);
}

static bool same_operand(Ins *a, Ins *b) {
  return same_text(a->addr, b->addr) && a->index == b->index &&
         ((!a->field && !b->field) || same_text(a->field, b->field));
}

// Whether a memory access by instruction b may touch the word that a's
// operand names.
static bool may_alias(Ins *a, Ins *b) {
  if (!strcmp(b->op, "MOVE") || !b->addr)
    return true;
  if (is_symbol(a->addr)) {
    if (!is_symbol(b->addr))
      return true;
    char *sa = base_symbol(a->addr), *sb = base_symbol(b->addr);
    bool alias = !strcmp(sa, sb);
    free(sa);
    free(sb);
    return alias;
  }
  if (is_symbol(b->addr))
    return false;
  if (b->index == a->index && !b->field && same_text(a->addr, b->addr))
    return true;
  return b->index != a->index || b->field;
}

static bool full_store(Ins *in) {
  return in->op && strlen(in->op) == 3 && !strncmp(in->op, "ST", 2) &&
         in->op[2] != 'J' && !in->field;
}

static bool prefix(char *s, char *p) {
  return !strncmp(s, p, strlen(p));
}

// Instructions whose only effect is to set the registers they define.
static bool pure_register_op(Ins *in) {
  char *op = in->op;
  size_t n = strlen(op);
  if ((prefix(op, "ENT") || prefix(op, "ENN") || prefix(op, "INC") || prefix(op, "DEC")) &&
      n == 4)
    return true;
  if (prefix(op, "LD") && (n == 3 || n == 4))
    return true;
  return !strcmp(op, "ADD") || !strcmp(op, "SUB") || !strcmp(op, "SLA") ||
         !strcmp(op, "SRA") || !strcmp(op, "SLAX") || !strcmp(op, "SRAX") ||
         !strcmp(op, "SLC") || !strcmp(op, "SRC");
}

static bool is_tmpi(Ins *in) {
  return same_text(in->addr, "TMPI") && !in->index && !in->field;
}

static Ins make_ins(char *label, char *op, char *addr, int index) {
  return (Ins){.label = label, .op = op, .addr = addr, .index = index};
}

// INC6 c or DEC6 c: sets *delta to the change of rI6.
static bool stack_adjustment(Ins *in, long *delta) {
  if ((!op_is(in, "INC6") && !op_is(in, "DEC6")) || in->index || in->field || !in->addr)
    return false;
  char *end;
  long value = strtol(in->addr, &end, 10);
  if (*end || end == in->addr)
    return false;
  *delta = op_is(in, "INC6") ? value : -value;
  return true;
}

static bool rewrite_once(Code *code) {
  Flow f;
  build_flow(code, &f);
  compute_liveness(code, &f);
  bool changed = false;

  for (int p = 0; p < f.nreal && !changed; p++) {
    int i = f.real[p];
    Ins *in = &code->ins[i];
    if (f.pinned[i])
      continue;
    int j = next_real(code, i);
    Ins *next = j >= 0 ? &code->ins[j] : NULL;

    // JMP to the next instruction.
    if (f.flow[p] == FLOW_GOTO && op_is(in, "JMP") && j >= 0 && f.target[p] == f.pos[j]) {
      kill_ins(in);
      changed = true;
      break;
    }

    // Conditional jump over an unconditional jump.
    if (f.flow[p] == FLOW_COND && next && op_is(next, "JMP") &&
        f.flow[f.pos[j]] == FLOW_GOTO && !f.entry[j] && !f.pinned[j] &&
        !op_is(in, "JBUS")) {
      int k = next_real(code, j);
      char *inverse = inverse_jump(in->op);
      if (inverse && k >= 0 && f.target[p] == f.pos[k]) {
        in->op = inverse;
        in->addr = next->addr;
        kill_ins(next);
        changed = true;
        break;
      }
    }

    // Jump to an unconditional jump.
    if ((f.flow[p] == FLOW_COND || f.flow[p] == FLOW_GOTO) && f.target[p] >= 0 &&
        f.target[p] < f.nreal && !op_is(in, "JBUS")) {
      Ins *target = &code->ins[f.real[f.target[p]]];
      if (op_is(target, "JMP") && f.flow[f.target[p]] == FLOW_GOTO &&
          f.target[f.target[p]] != f.target[p] && !same_text(target->addr, in->addr)) {
        in->addr = target->addr;
        changed = true;
        break;
      }
    }

    unsigned use, def;
    effects(in, &use, &def);

    // Instructions that only set dead registers.
    if (f.flow[p] == FLOW_NEXT && def && !(def & f.live_out[p]) && pure_register_op(in)) {
      kill_ins(in);
      changed = true;
      break;
    }

    // ENTA 0; STA X => STZ X when A is dead afterwards.
    if (op_is(in, "ENTA") && same_text(in->addr, "0") && !in->index && next &&
        op_is(next, "STA") && !next->field && !f.entry[j] && !f.pinned[j] &&
        !(f.live_out[f.pos[j]] & REG_A)) {
      next->op = "STZ";
      kill_ins(in);
      changed = true;
      break;
    }

    // A store that is overwritten before it can be read.
    if (full_store(in) && plain_operand(in) && f.flow[p] == FLOW_NEXT) {
      for (int k = next_real(code, i); k >= 0; k = next_real(code, k)) {
        Ins *later = &code->ins[k];
        int q = f.pos[k];
        if (f.pinned[k] || f.flow[q] != FLOW_NEXT)
          break;
        if (full_store(later) && same_operand(later, in)) {
          kill_ins(in);
          changed = true;
          break;
        }
        if ((reads_memory(later) || writes_memory(later)) && may_alias(in, later))
          break;
        if (in->index) {
          unsigned u, d;
          effects(later, &u, &d);
          if (d & REG_I(in->index))
            break;
        }
      }
      if (changed)
        break;
    }

    // Move a stack pointer adjustment forward and merge it into the next one,
    // rebasing the stack accesses in between.
    long delta;
    if (stack_adjustment(in, &delta) && f.flow[p] == FLOW_NEXT) {
      int uses[64], count = 0;
      for (int k = next_real(code, i); k >= 0 && count < 64; k = next_real(code, k)) {
        Ins *later = &code->ins[k];
        int q = f.pos[k];
        if (f.entry[k] || f.pinned[k] || f.flow[q] != FLOW_NEXT)
          break;
        long more;
        if (stack_adjustment(later, &more)) {
          for (int c = 0; c < count; c++) {
            Ins *use = &code->ins[uses[c]];
            use->addr = format("%ld", strtol(use->addr, NULL, 10) + delta);
          }
          long total = delta + more;
          if (total)
            *later = make_ins(later->label, total < 0 ? "DEC6" : "INC6",
                              format("%ld", total < 0 ? -total : total), 0);
          else
            kill_ins(later);
          kill_ins(in);
          changed = true;
          break;
        }
        unsigned u, d;
        effects(later, &u, &d);
        bool indexed = later->index == 6;
        if (((u & ~(indexed ? REG_I(6) : 0)) | d) & REG_I(6))
          break;
        if (indexed) {
          char *end;
          if (!later->addr || (strtol(later->addr, &end, 10), *end))
            break;
          uses[count++] = k;
        }
      }
      if (changed)
        break;
    }

  }

  // Loads of a register that already holds the value.
  if (!changed) {
    Ins *known[8] = {0};
    bool address[8] = {0};
    for (int p = 0; p < f.nreal; p++) {
      int i = f.real[p];
      Ins *in = &code->ins[i];
      if (f.entry[i] || (p > 0 && (f.flow[p - 1] == FLOW_GOTO || f.flow[p - 1] == FLOW_EXIT ||
                                   f.flow[p - 1] == FLOW_CALL)))
        memset(known, 0, sizeof(known));
      size_t n = strlen(in->op);
      int r = n == 3 ? reg_number(in->op[2]) : n == 4 ? reg_number(in->op[3]) : -1;
      bool load = n == 3 && r >= 0 && prefix(in->op, "LD") && in->addr && !is_tmpi(in) &&
                  (r < 2 || plain_operand(in)) && in->index != r - 1;
      bool store = n == 3 && r >= 0 && prefix(in->op, "ST") && plain_operand(in) &&
                   !is_tmpi(in) && in->index != r - 1;
      bool enter = n == 4 && r >= 0 && prefix(in->op, "ENT") && in->addr && !in->field &&
                   in->index != r - 1;
      if ((load && known[r] && !address[r] && same_operand(known[r], in)) ||
          (enter && known[r] && address[r] && same_operand(known[r], in))) {
        if (!f.pinned[i]) {
          kill_ins(in);
          changed = true;
          break;
        }
      }
      unsigned use, def;
      effects(in, &use, &def);
      if (writes_memory(in))
        for (int k = 0; k < 8; k++)
          if (known[k] && !address[k] && may_alias(known[k], in))
            known[k] = NULL;
      for (int k = 0; k < 8; k++) {
        if (known[k] && known[k]->index && (def & REG_I(known[k]->index)))
          known[k] = NULL;
        if (def & (1u << k))
          known[k] = NULL;
      }
      if ((load || store || enter) && !f.pinned[i]) {
        known[r] = in;
        address[r] = enter;
      }
    }
  }
  free_flow(&f);
  return changed;
}

static void optimize_code(Code *code) {
  for (int round = 0; round < 100000 && rewrite_once(code); round++)
    ;
}

static int count_words(Code *code) {
  int words = 0;
  for (int i = 0; i < code->len; i++)
    words += is_real(&code->ins[i]);
  return words;
}

int mix_count_words(char *text) {
  Code code = parse_code(text);
  return count_words(&code);
}

void mix_optimize_program(MixFunction *mix, int n) {
  for (int k = 0; k < n; k++) {
    Code code = parse_code(mix[k].text);
    code.entry = mix[k].entry;
    optimize_code(&code);
    mix[k].text = render_code(&code);
  }
}
