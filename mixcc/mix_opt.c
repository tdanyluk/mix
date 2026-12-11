// Size optimizations on generated MIXAL text.
//
// The MIX code generator emits one function at a time as text. This pass
// parses each function back into instructions, computes register liveness
// over its control flow graph, and applies peephole rewrites. It can also
// keep scalar locals in index registers for the whole function.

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

static int prev_real(Code *code, int i) {
  for (int j = i - 1; j >= 0; j--)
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

static char *reg_name(int r) {
  return r == 0 ? "A" : r == 1 ? "X" : format("%d", r - 1);
}

static bool is_tmpi(Ins *in) {
  return same_text(in->addr, "TMPI") && !in->index && !in->field;
}

// Index register loaded by `LDi TMPI`, or 0.
static int tmpi_load(Ins *in) {
  return in && strlen(in->op) == 3 && prefix(in->op, "LD") && in->op[2] >= '1' &&
                 in->op[2] <= '6' && is_tmpi(in) ? in->op[2] - '0' : 0;
}

// `ENTA 0,r`: A receives index register r. Returns r or 0.
static int copies_index(Ins *in) {
  return op_is(in, "ENTA") && same_text(in->addr, "0") && !in->field ? in->index : 0;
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

static bool comparison_jump(Ins *in) {
  static char *ops[] = {"JL", "JE", "JG", "JGE", "JNE", "JLE"};
  for (int i = 0; i < 6; i++)
    if (op_is(in, ops[i]))
      return true;
  return false;
}

// Whether the comparison indicator may still be read after the jump at
// position p, on either path.
static bool reads_comparison(Code *code, Flow *f, int p) {
  if (p + 1 < f->nreal && comparison_jump(&code->ins[f->real[p + 1]]))
    return true;
  int t = f->target[p];
  return t < 0 || (t < f->nreal && comparison_jump(&code->ins[f->real[t]]));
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

    // ENTr 0,r and INCr 0 change nothing.
    size_t len = strlen(in->op);
    if (len == 4 && (prefix(in->op, "ENT") || prefix(in->op, "INC") || prefix(in->op, "DEC")) &&
        in->op[3] >= '1' && in->op[3] <= '6' && same_text(in->addr, "0") && !in->field &&
        (prefix(in->op, "ENT") ? in->index == in->op[3] - '0' : !in->index)) {
      kill_ins(in);
      changed = true;
      break;
    }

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

    // Moves into an index register through TMPI:
    //   ENTA M; STA TMPI; LDr TMPI  =>  ENTA M; ENTr M
    //   LDA M;  STA TMPI; LDr TMPI  =>  LDA M; LDr M
    //   ENTA 0,r; INCA k; STA TMPI; LDr TMPI  =>  ENTA 0,r; INCA k; INCr k
    int r = tmpi_load(next);
    if (op_is(in, "STA") && is_tmpi(in) && r && !f.entry[i] && !f.entry[j]) {
      int h = prev_real(code, i);
      // A self-modified instruction's text does not show its real field.
      Ins *before = h >= 0 && !f.pinned[h] ? &code->ins[h] : NULL;
      if (before && (op_is(before, "ENTA") || op_is(before, "ENNA")) && !before->field) {
        in->op = format("%s%d", op_is(before, "ENTA") ? "ENT" : "ENN", r);
        in->addr = before->addr;
        in->index = before->index;
        kill_ins(next);
        changed = true;
        break;
      }
      if (before && op_is(before, "LDA") && !is_tmpi(before) && before->index != r) {
        in->op = format("LD%d", r);
        in->addr = before->addr;
        in->index = before->index;
        in->field = before->field;
        kill_ins(next);
        changed = true;
        break;
      }
      int g = h >= 0 && !f.entry[h] ? prev_real(code, h) : -1;
      int from = g >= 0 ? copies_index(&code->ins[g]) : 0;
      if (before && (op_is(before, "INCA") || op_is(before, "DECA")) && !before->index &&
          !before->field && from) {
        bool inc = op_is(before, "INCA");
        if (from == r) {
          in->op = format("%s%d", inc ? "INC" : "DEC", r);
          in->addr = before->addr;
        } else {
          long value = strtol(before->addr, NULL, 10);
          in->op = format("ENT%d", r);
          in->addr = format("%ld", inc ? value : -value);
        }
        in->index = from == r ? 0 : from;
        kill_ins(next);
        changed = true;
        break;
      }
    }

    // ENTA 0,r; ...; CMPA M  =>  ...; CMPr M   (likewise STA M => STr M)
    // when the instructions between neither touch A nor change rIr.
    int source = copies_index(in);
    if (source && f.flow[p] == FLOW_NEXT) {
      for (int k = next_real(code, i); k >= 0; k = next_real(code, k)) {
        Ins *later = &code->ins[k];
        int q = f.pos[k];
        if (f.entry[k] || f.pinned[k])
          break;
        if ((op_is(later, "CMPA") || op_is(later, "STA")) && !(f.live_out[q] & REG_A) &&
            later->index != source) {
          later->op = format("%s%d", op_is(later, "CMPA") ? "CMP" : "ST", source);
          kill_ins(in);
          changed = true;
          break;
        }
        unsigned u, d;
        effects(later, &u, &d);
        if (f.flow[q] != FLOW_NEXT || ((u | d) & REG_A) || (d & REG_I(source)))
          break;
      }
      if (changed)
        break;
    }

    // ENTA 0; STr TMPI; CMPA TMPI; Jcc L  =>  Jr<cond> L
    if (op_is(in, "ENTA") && same_text(in->addr, "0") && !in->index && !in->field && next &&
        !f.entry[j] && strlen(next->op) == 3 && prefix(next->op, "ST") &&
        next->op[2] >= '1' && next->op[2] <= '6' && is_tmpi(next)) {
      int k = next_real(code, j);
      int m = k >= 0 ? next_real(code, k) : -1;
      Ins *cmp = k >= 0 ? &code->ins[k] : NULL;
      Ins *jump = m >= 0 ? &code->ins[m] : NULL;
      static char *conds[][2] = {
        {"JL", "P"}, {"JE", "Z"}, {"JG", "N"}, {"JGE", "NP"}, {"JNE", "NZ"}, {"JLE", "NN"},
      };
      char *cond = NULL;
      for (int c = 0; jump && c < 6; c++)
        if (op_is(jump, conds[c][0]))
          cond = conds[c][1];
      if (cond && op_is(cmp, "CMPA") && is_tmpi(cmp) && !f.entry[k] && !f.entry[m] &&
          !(f.live_out[f.pos[m]] & REG_A) && !reads_comparison(code, &f, f.pos[m])) {
        jump->op = format("J%c%s", next->op[2], cond);
        kill_ins(in);
        kill_ins(next);
        kill_ins(cmp);
        changed = true;
        break;
      }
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

    // ENTi 0,r followed by uses of rIi as an index: use rIr directly.
    size_t n = strlen(in->op);
    if (op_is(in, "ENT1") || op_is(in, "ENT2") || op_is(in, "ENT3") || op_is(in, "ENT4") ||
        op_is(in, "ENT5")) {
      int target = in->op[3] - '0';
      int from = in->index;
      if (n == 4 && same_text(in->addr, "0") && from && from != target && !in->field &&
          f.flow[p] == FLOW_NEXT) {
        int uses[64], count = 0;
        bool ok = false;
        int k;
        for (k = next_real(code, i); k >= 0 && count < 64; k = next_real(code, k)) {
          Ins *later = &code->ins[k];
          int q = f.pos[k];
          bool side_exit = f.flow[q] == FLOW_COND && f.target[q] >= 0 &&
                           f.target[q] < f.nreal &&
                           !(f.live_in[f.target[q]] & REG_I(target)) &&
                           later->index != target && !op_is(later, "JBUS");
          if (f.entry[k] || (f.flow[q] != FLOW_NEXT && !side_exit)) {
            ok = !(f.live_in[q] & REG_I(target));
            break;
          }
          unsigned u, d;
          effects(later, &u, &d);
          bool indexed = later->index == target;
          unsigned other_use = u & ~(indexed ? REG_I(target) : 0);
          if (other_use & REG_I(target)) {
            ok = false;
            break;
          }
          if (d & REG_I(from))
            break;
          if (indexed)
            uses[count++] = k;
          if (d & REG_I(target)) {
            ok = true;
            break;
          }
          if (!(f.live_out[q] & REG_I(target))) {
            ok = true;
            break;
          }
        }
        if (k < 0)
          ok = false;
        if (ok) {
          for (int c = 0; c < count; c++)
            code->ins[uses[c]].index = from;
          kill_ins(in);
          changed = true;
          break;
        }
      }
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

// Register allocation.

static bool references(Ins *in, Ins *var) {
  if (!in->addr)
    return false;
  if (is_symbol(var->addr)) {
    char *sym = base_symbol(in->addr);
    bool same = sym && !strcmp(sym, var->addr);
    free(sym);
    return same;
  }
  return same_text(in->addr, var->addr) && in->index == var->index;
}

static int count_references(Code *code, Ins *var) {
  int count = 0;
  for (int i = 0; i < code->len; i++)
    if (is_real(&code->ins[i]) && references(&code->ins[i], var))
      count++;
  return count;
}

// Rewrites every access to var so that it lives in index register r.
static bool assign_register(Code *code, Ins *var, int r, Code *out) {
  *out = (Code){.entry = code->entry};
  for (int i = 0; i < code->len; i++) {
    Ins in = code->ins[i];
    if (!is_real(&in) || !references(&in, var)) {
      push_ins(out, in);
      continue;
    }
    if (is_jump(&in) || in.field || !same_text(in.addr, var->addr) || in.index != var->index)
      return false;
    char *op = in.op;
    size_t n = strlen(op);
    int reg = n >= 3 ? reg_number(op[2]) : -1;
    if (prefix(op, "LD") && reg >= 0 && (n == 3 || (n == 4 && op[3] == 'N'))) {
      push_ins(out, make_ins(in.label, format("EN%c%s", n == 3 ? 'T' : 'N', reg_name(reg)),
                             "0", r));
    } else if ((op_is(&in, "STA") || op_is(&in, "STX"))) {
      push_ins(out, make_ins(in.label, op, "TMPI", 0));
      push_ins(out, make_ins(NULL, format("LD%d", r), "TMPI", 0));
    } else if (prefix(op, "ST") && n == 3 && op[2] >= '1' && op[2] <= '6') {
      push_ins(out, make_ins(in.label, format("ENT%d", r), "0", op[2] - '0'));
    } else if (op_is(&in, "STZ")) {
      push_ins(out, make_ins(in.label, format("ENT%d", r), "0", 0));
    } else if (op_is(&in, "ADD") || op_is(&in, "SUB")) {
      push_ins(out, make_ins(in.label, op_is(&in, "ADD") ? "INCA" : "DECA", "0", r));
    } else if ((prefix(op, "CMP") && n == 4) || op_is(&in, "MUL") || op_is(&in, "DIV")) {
      push_ins(out, make_ins(in.label, format("ST%d", r), "TMPI", 0));
      push_ins(out, make_ins(NULL, op, "TMPI", 0));
    } else {
      return false;
    }
  }
  return true;
}

// Registers 1-6 that the code mentions, or only those it changes.
static unsigned index_registers(Code *code, bool written_only) {
  unsigned regs = 0;
  for (int i = 0; i < code->len; i++) {
    Ins *in = &code->ins[i];
    if (!is_real(in))
      continue;
    unsigned use, def;
    effects(in, &use, &def);
    regs |= written_only ? def : use | def;
  }
  return regs & ~(REG_A | REG_X);
}

static bool exact_reference(Ins *in, Ins *var) {
  return same_text(in->addr, var->addr) && in->index == var->index && !in->field;
}

// Whether the memory variable var is live at some point where index register
// r is assigned, or r is live where var is stored.
static bool interferes(Code *code, Ins *var, int r) {
  Flow f;
  build_flow(code, &f);
  compute_liveness(code, &f);
  bool *uses = calloc(f.nreal + 1, sizeof(bool));
  bool *defs = calloc(f.nreal + 1, sizeof(bool));
  bool *live_in = calloc(f.nreal + 1, sizeof(bool));
  bool *live_out = calloc(f.nreal + 1, sizeof(bool));
  for (int p = 0; p < f.nreal; p++) {
    Ins *in = &code->ins[f.real[p]];
    if (!references(in, var))
      continue;
    if (full_store(in) && exact_reference(in, var))
      defs[p] = true;
    else
      uses[p] = true;
  }
  bool changed = true;
  while (changed) {
    changed = false;
    for (int p = f.nreal - 1; p >= 0; p--) {
      bool out = false;
      int flow = f.flow[p];
      if ((flow == FLOW_NEXT || flow == FLOW_COND || flow == FLOW_CALL) && p + 1 < f.nreal)
        out |= live_in[p + 1];
      if ((flow == FLOW_COND || flow == FLOW_GOTO) && f.target[p] >= 0 &&
          f.target[p] < f.nreal)
        out |= live_in[f.target[p]];
      bool in = uses[p] || (out && !defs[p]);
      if (in != live_in[p] || out != live_out[p]) {
        live_in[p] = in;
        live_out[p] = out;
        changed = true;
      }
    }
  }
  bool result = false;
  for (int p = 0; p < f.nreal && !result; p++) {
    unsigned use, def;
    effects(&code->ins[f.real[p]], &use, &def);
    if (((def & REG_I(r)) && live_out[p]) || (defs[p] && (f.live_out[p] & REG_I(r))))
      result = true;
  }
  free(uses);
  free(defs);
  free(live_in);
  free(live_out);
  free_flow(&f);
  return result;
}

static bool has_op(Code *code, char *op, char *addr, int index) {
  for (int i = 0; i < code->len; i++) {
    Ins *in = &code->ins[i];
    if (is_real(in) && op_is(in, op) && same_text(in->addr, addr) && in->index == index)
      return true;
  }
  return false;
}

#define SCRATCH_REGS (REG_I(1) | REG_I(2) | REG_I(3) | REG_I(4))

typedef struct {
  Code code;
  bool *calls;     // calls[k]: this function calls function k
  bool unknown;    // calls code outside the known functions
  bool frame;      // saves and restores rI5
  unsigned clobber;
} Function;

static void find_calls(Function *fns, MixFunction *mix, int n, int k) {
  Function *fn = &fns[k];
  Flow f;
  build_flow(&fn->code, &f);
  fn->calls = calloc(n, sizeof(bool));
  fn->unknown = false;
  for (int p = 0; p < f.nreal; p++) {
    if (f.flow[p] != FLOW_CALL)
      continue;
    Ins *in = &fn->code.ins[f.real[p]];
    int callee = -1;
    for (int c = 0; c < n && !in->index; c++)
      if (same_text(in->addr, mix[c].entry))
        callee = c;
    if (callee >= 0)
      fn->calls[callee] = true;
    else
      fn->unknown = true;
  }
  free_flow(&f);
  fn->frame = has_op(&fn->code, "ST5", "0", 6) && has_op(&fn->code, "LD5", "0", 5);
}

static void compute_clobbers(Function *fns, int n) {
  for (int k = 0; k < n; k++)
    fns[k].clobber = 0;
  bool changed = true;
  while (changed) {
    changed = false;
    for (int k = 0; k < n; k++) {
      Function *fn = &fns[k];
      unsigned c = index_registers(&fn->code, true) | (fn->unknown ? SCRATCH_REGS : 0);
      for (int j = 0; j < n; j++)
        if (fn->calls[j])
          c |= fns[j].clobber;
      c &= ~REG_I(6);
      if (fn->frame)
        c &= ~REG_I(5);
      if (c != fn->clobber) {
        fn->clobber = c;
        changed = true;
      }
    }
  }
}

static bool reaches(Function *fns, int n, int from, int to, bool *seen) {
  for (int j = 0; j < n; j++) {
    if (!fns[from].calls[j] || seen[j])
      continue;
    if (j == to)
      return true;
    seen[j] = true;
    if (reaches(fns, n, j, to, seen))
      return true;
  }
  return false;
}

static bool recursive(Function *fns, int n, int k) {
  bool *seen = calloc(n, sizeof(bool));
  bool result = reaches(fns, n, k, k, seen);
  free(seen);
  return result;
}

static void allocate_registers(Function *fns, MixFunction *mix, int n, int k) {
  Function *fn = &fns[k];
  if (recursive(fns, n, k) || !mix[k].ncandidates)
    return;
  unsigned busy = index_registers(&fn->code, false) | REG_I(6) |
                  (fn->unknown ? SCRATCH_REGS : 0) | (mix[k].keeps_i5 ? 0 : REG_I(5));
  for (int j = 0; j < n; j++)
    if (fn->calls[j])
      busy |= fns[j].clobber;

  int count = mix[k].ncandidates;
  Ins *vars = calloc(count, sizeof(Ins));
  int *refs = calloc(count, sizeof(int));
  for (int c = 0; c < count; c++) {
    parse_operand(&vars[c], mix[k].candidates[c]);
    refs[c] = count_references(&fn->code, &vars[c]);
  }
  int words = count_words(&fn->code);
  static const int order[] = {3, 4, 5, 2, 1};
  unsigned mine = 0;
  for (;;) {
    int best = -1;
    for (int c = 0; c < count; c++)
      if (refs[c] > 0 && (best < 0 || refs[c] > refs[best]))
        best = c;
    if (best < 0)
      break;
    refs[best] = 0;
    // A free register, or failing that one already given to a variable
    // that is never live at the same time.
    int reg = 0;
    for (int o = 0; o < 5 && !reg; o++)
      if (!(busy & REG_I(order[o])))
        reg = order[o];
    for (int o = 0; o < 5 && !reg; o++)
      if ((mine & REG_I(order[o])) && !interferes(&fn->code, &vars[best], order[o]))
        reg = order[o];
    if (!reg)
      continue;
    Code trial;
    if (!assign_register(&fn->code, &vars[best], reg, &trial))
      continue;
    optimize_code(&trial);
    int trial_words = count_words(&trial);
    if (trial_words < words) {
      fn->code = trial;
      words = trial_words;
      busy |= REG_I(reg);
      mine |= REG_I(reg);
    }
  }
}

void mix_optimize_program(MixFunction *mix, int n) {
  Function *fns = calloc(n, sizeof(Function));
  for (int k = 0; k < n; k++) {
    fns[k].code = parse_code(mix[k].text);
    fns[k].code.entry = mix[k].entry;
    optimize_code(&fns[k].code);
  }
  for (int k = 0; k < n; k++)
    find_calls(fns, mix, n, k);
  compute_clobbers(fns, n);

  // Callees first, so that callers know which registers calls change.
  bool *done = calloc(n, sizeof(bool));
  for (int step = 0; step < n; step++) {
    int pick = -1;
    for (int k = 0; k < n && pick < 0; k++) {
      if (done[k])
        continue;
      bool ready = true;
      for (int j = 0; j < n; j++)
        if (fns[k].calls[j] && !done[j] && j != k) {
          bool *seen = calloc(n, sizeof(bool));
          if (!reaches(fns, n, j, k, seen))
            ready = false;
          free(seen);
        }
      if (ready)
        pick = k;
    }
    if (pick < 0)
      for (int k = 0; k < n && pick < 0; k++)
        if (!done[k])
          pick = k;
    allocate_registers(fns, mix, n, pick);
    done[pick] = true;
    compute_clobbers(fns, n);
  }
  for (int k = 0; k < n; k++)
    mix[k].text = render_code(&fns[k].code);
}
