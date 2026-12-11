#include "chibicc.h"
#include "mix_opt.h"

typedef struct Constant Constant;
struct Constant {
  Constant *next;
  long value;
  char *name;
};

typedef struct ObjectLabel ObjectLabel;
struct ObjectLabel {
  ObjectLabel *next;
  Obj *obj;
  char *name;
};

typedef struct FormatData FormatData;
struct FormatData {
  FormatData *next;
  int id;
  int words;
  long values[14];
};

static FILE *code;
static Constant *constants;
static ObjectLabel *object_labels;
static FormatData *format_data;
static int next_id;
static int return_label;
static Obj *program;
static Obj *current_function;
static HashMap labels;
static int code_words;
static bool optimize;
static bool static_frame;
static int static_local_words;
static bool main_uses_stack;
static bool main_referenced;
static bool direct_main;
static bool frameless_parameters;
static bool void_return;
static Obj *unroll_index;
static long unroll_value;
static Node *reused_char;
static bool allow_unroll;
static bool did_unroll;
static char *last_source_line;
static File *source_file;
static char *source_position;
static int source_line_number;
static bool need_fail;
static bool need_tmpa;
static bool need_tmpv;
static bool need_tmpr;
static bool need_tmpw;
static bool need_tmpi;
static bool need_format_buffer;
static bool need_print_word;
static bool need_print_number;
static bool need_scan_get;
static bool need_scan_number;
static bool need_scan_count;
static char *last_store;
static StringArray pending_labels;

static bool uses_symbol(char *line, char *name) {
  size_t len = strlen(name);
  for (char *p = line; (p = strstr(p, name)); p++)
    if ((p == line || !isalnum((unsigned char)p[-1])) &&
        !isalnum((unsigned char)p[len]))
      return true;
  return false;
}

static bool preserves_accumulator(char *line) {
  char *ops[] = {"CMPA", "JAZ", "JANZ", "JAN", "JANN", "JAP", "JANP",
                 "JE", "JNE", "JL", "JLE", "JG", "JGE"};
  if (strncmp(line, "        ", 8))
    return false;
  line += 8;
  for (int i = 0; i < sizeof(ops) / sizeof(*ops); i++) {
    size_t len = strlen(ops[i]);
    if (!strncmp(line, ops[i], len) && line[len] == ' ')
      return true;
  }
  return false;
}

static void emit(char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  va_list copy;
  va_copy(copy, ap);
  int len = vsnprintf(NULL, 0, fmt, copy);
  va_end(copy);
  if (len < 0)
    error("formatting MIXAL instruction failed: %s", strerror(errno));
  char *line = malloc((size_t)len + 1);
  if (!line)
    error("allocating MIXAL instruction failed: %s", strerror(errno));
  if (vsnprintf(line, (size_t)len + 1, fmt, ap) != len)
    error("formatting MIXAL instruction failed: %s", strerror(errno));
  va_end(ap);
  if (optimize && line[0] == 'L' && isdigit((unsigned char)line[1])) {
    char *end = line + 1;
    while (isdigit((unsigned char)*end))
      end++;
    if (!strcmp(end, "     NOP")) {
      char *name = strndup(line, end - line);
      if (!name)
        error("allocating MIXAL label failed: %s", strerror(errno));
      strarray_push(&pending_labels, name);
      free(last_store);
      last_store = NULL;
      free(line);
      return;
    }
  }
  if (optimize && last_store && !strncmp(line, "        LDA ", 12) &&
      !strcmp(line + 12, last_store)) {
    free(line);
    return;
  }
  if (!optimize || !preserves_accumulator(line)) {
    free(last_store);
    last_store = NULL;
  }
  if (optimize && (!strncmp(line, "        STA ", 12) ||
                   !strncmp(line, "        LDA ", 12))) {
    char *operand = line + 12;
    if (*operand && strspn(operand, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == strlen(operand)) {
      last_store = strdup(operand);
      if (!last_store)
        error("allocating MIXAL operand failed: %s", strerror(errno));
    }
  }
  need_fail |= uses_symbol(line, "FAIL");
  need_tmpa |= uses_symbol(line, "TMPA");
  need_tmpv |= uses_symbol(line, "TMPV");
  need_tmpr |= uses_symbol(line, "TMPR");
  need_tmpw |= uses_symbol(line, "TMPW");
  bool attach = pending_labels.len && !strncmp(line, "        ", 8);
  int aliases = pending_labels.len - attach;
  for (int i = 0; i < aliases; i++)
    fprintf(code, "%s     EQU *\n", pending_labels.data[i]);
  if (attach)
    fprintf(code, "%-8s%s\n", pending_labels.data[aliases], line + 8);
  else
    fprintf(code, "%s\n", line);
  for (int i = 0; i < pending_labels.len; i++)
    free(pending_labels.data[i]);
  pending_labels.len = 0;
  free(line);
  code_words++;
}

static int label(void) {
  return ++next_id;
}

static int named_label(char *name) {
  int *id = hashmap_get(&labels, name);
  if (!id) {
    id = calloc(1, sizeof(*id));
    *id = label();
    hashmap_put(&labels, name, id);
  }
  return *id;
}

static char *constant(long value) {
  if (value < -1073741823L || value > 1073741823L)
    error("MIX integer constant out of range: %ld", value);
  for (Constant *c = constants; c; c = c->next)
    if (c->value == value)
      return c->name;
  Constant *c = calloc(1, sizeof(*c));
  c->value = value;
  if (value >= 0 && value <= 999999999L)
    c->name = format("C%ld", value);
  else if (value < 0 && value >= -99999999L)
    c->name = format("CM%ld", -value);
  else
    c->name = format("K%d", label());
  c->next = constants;
  constants = c;
  return c->name;
}

static void load_constant(long value) {
  if (optimize && value >= -4095 && value <= 4095)
    emit("        ENTA %ld", value);
  else
    emit("        LDA %s", constant(value));
}

static void check_type(Type *ty, Token *tok) {
  switch (ty->kind) {
  case TY_VOID:
  case TY_BOOL:
  case TY_CHAR:
  case TY_FUNC:
  case TY_INT:
    return;
  case TY_LONG:
    if (!ty->is_unsigned)
      return;
    break;
  case TY_PTR:
    check_type(ty->base, tok);
    return;
  case TY_ARRAY:
    if (ty->array_len < 0)
      break;
    check_type(ty->base, tok);
    return;
  default:
    break;
  }
  error_tok(tok, "type is not supported by the MIX target");
}

static bool digits_only(char *s) {
  if (!*s)
    return false;
  for (; *s; s++)
    if (!isdigit((unsigned char)*s))
      return false;
  return true;
}

static void name_object(Obj *v) {
  char *name = v->name;
  int len = strlen(name);
  if (!len || len > 10 || !isalpha((unsigned char)name[0]))
    return;
  char *upper = strdup(name);
  if (!upper)
    error("allocating MIXAL label failed: %s", strerror(errno));
  for (int i = 0; i < len; i++) {
    if (!isalnum((unsigned char)upper[i])) {
      free(upper);
      return;
    }
    upper[i] = toupper((unsigned char)upper[i]);
  }
  char *reserved[] = {"START", "BOOT", "FAIL", "LIMIT", "MESSAGE", "MFRAME",
                      "TMPA", "TMPV", "TMPR", "TMPW", "TMPI", "PBUF", "PPUT",
                      "PBYTE", "PCHAR", "PPRET", "PWORD", "PWRET", "PWVAL",
                      "PNUM", "PNRET", "PNVAL", "PNHIGH", "PNLOW", "SGET",
                      "SBYTE", "SGRET", "SNUM", "SNRET", "SVAL", "SDIG",
                      "SSIGN", "SCOUNT"};
  for (int i = 0; i < sizeof(reserved) / sizeof(*reserved); i++)
    if (!strcmp(upper, reserved[i])) {
      free(upper);
      return;
    }
  if ((strchr("BCDFKLMS", upper[0]) && digits_only(upper + 1)) ||
      (upper[0] == 'C' && upper[1] == 'M' && digits_only(upper + 2))) {
    free(upper);
    return;
  }
  for (ObjectLabel *p = object_labels; p; p = p->next)
    if (!strcmp(p->name, upper)) {
      free(upper);
      return;
    }
  ObjectLabel *p = calloc(1, sizeof(*p));
  if (!p)
    error("allocating MIXAL label failed: %s", strerror(errno));
  p->obj = v;
  p->name = upper;
  p->next = object_labels;
  object_labels = p;
}

static char *object_label(Obj *v) {
  for (ObjectLabel *p = object_labels; p; p = p->next)
    if (p->obj == v)
      return p->name;
  if (v->is_function)
    return format("F%d", v->offset);
  return v->is_local ? format("M%d", v->offset) : format("D%d", v->offset);
}

static char *object_operand(Obj *v, Token *tok, int word) {
  if (v->is_function)
    error_tok(tok, "function pointers are not supported");
  check_type(v->ty, tok);
  if (!v->is_local && v->init_data)
    error_tok(tok, "initialized data and string literals are not supported");
  if (v->is_local) {
    if (!v->mix_static_local)
      return format("%d,%d", v->offset + word, frameless_parameters ? 6 : 5);
    return word ? format("%s+%d", object_label(v), word) : object_label(v);
  }
  if (v->is_definition)
    return word ? format("%s+%d", object_label(v), word) : object_label(v);
  error_tok(tok, "external variable is not defined");
}

// Pointers to word-sized objects (and function designators) hold word
// addresses; every other pointer holds a byte address.
static bool word_value(Type *ty) {
  return ty->kind == TY_FUNC || mix_word_pointer(ty);
}

static bool address_type(Type *ty) {
  return ty->kind == TY_PTR || ty->kind == TY_ARRAY || ty->kind == TY_FUNC;
}

// Integer conversions keep the address unchanged; only conversions between
// word and byte pointers rescale it.
static bool rescaling_cast(Node *node) {
  return node->kind == ND_CAST && address_type(node->ty) &&
         address_type(node->lhs->ty) &&
         word_value(node->ty) != word_value(node->lhs->ty);
}

// Strips conversions between pointer types, for uses that need only the
// object's location and not the pointer's representation.
static Node *strip_pointer_casts(Node *node) {
  while (node->kind == ND_CAST && address_type(node->ty) && address_type(node->lhs->ty))
    node = node->lhs;
  return node;
}

static Node *strip_address_casts(Node *node) {
  while (node->kind == ND_CAST && !rescaling_cast(node) &&
         !(node->ty->kind == TY_INT && node->ty->is_unsigned) &&
         !(node->lhs->ty->kind == TY_INT && node->lhs->ty->is_unsigned) &&
         (node->ty->kind == TY_INT || node->ty->kind == TY_PTR) &&
         (node->lhs->ty->kind == TY_INT || node->lhs->ty->kind == TY_PTR ||
          node->lhs->ty->kind == TY_ARRAY))
    node = node->lhs;
  return node;
}

static bool array_sum(Node *node, TypeKind kind, Obj **array, Node **index) {
  Node *sum = strip_address_casts(node);
  if (sum->kind != ND_ADD)
    return false;
  Node *base = strip_address_casts(sum->lhs);
  Node *scaled = strip_address_casts(sum->rhs);
  if (base->kind != ND_VAR || base->var->ty->kind != TY_ARRAY ||
      base->var->ty->base->kind != kind || scaled->kind != ND_MUL)
    return false;
  Node *offset = strip_address_casts(scaled->lhs);
  Node *size = strip_address_casts(scaled->rhs);
  if (size->kind != ND_NUM || size->val != mix_pointer_scale(base->var->ty->base))
    return false;
  *array = base->var;
  *index = offset;
  return true;
}

static bool char_array_sum(Node *node, Obj **array, Node **index) {
  return array_sum(node, TY_CHAR, array, index);
}

static bool char_array_index(Node *node, Obj **array, Node **index) {
  return node->kind == ND_DEREF && node->ty->kind == TY_CHAR &&
         char_array_sum(node->lhs, array, index);
}

static bool byte_type(Type *ty) {
  return ty->kind == TY_CHAR || ty->kind == TY_BOOL;
}

static bool byte_array_index(Node *node, Obj **array, Node **index) {
  return char_array_index(node, array, index) ||
         (node->kind == ND_DEREF && node->ty->kind == TY_BOOL &&
          array_sum(node->lhs, TY_BOOL, array, index));
}

static bool int_array_index(Node *node, Obj **array, Node **index) {
  return node->kind == ND_DEREF && node->ty->kind == TY_INT &&
         !node->ty->is_unsigned && array_sum(node->lhs, TY_INT, array, index);
}

static bool pointer_array_index(Node *node, Obj **array, Node **index) {
  return node->kind == ND_DEREF && node->ty->kind == TY_PTR &&
         array_sum(node->lhs, TY_PTR, array, index);
}

static Node *pointer_comparison_operand(Node *node) {
  if ((node->kind != ND_EQ && node->kind != ND_NE) ||
      node->lhs->ty->kind != TY_PTR)
    return NULL;
  Node *rhs = node->rhs;
  while (rhs->kind == ND_CAST && rhs->ty->kind == TY_PTR &&
         rhs->lhs->ty->kind == TY_PTR && !rescaling_cast(rhs))
    rhs = rhs->lhs;
  return rhs->kind == ND_VAR && rhs->ty->kind == TY_PTR ? rhs : NULL;
}

static char *direct_address(Node *node, int word) {
  while (node->kind == ND_CAST && node->ty->kind == TY_PTR)
    node = node->lhs;
  if (node->kind == ND_ADDR && node->lhs->kind == ND_VAR)
    return object_operand(node->lhs->var, node->tok, word);
  if (node->kind == ND_VAR && node->var->ty->kind == TY_ARRAY)
    return object_operand(node->var, node->tok, word);
  Obj *array;
  Node *index;
  bool indexed = node->kind == ND_ADDR ?
                 char_array_index(node->lhs, &array, &index) :
                 char_array_sum(node, &array, &index);
  if (indexed && index->kind == ND_NUM && index->val >= 0 &&
      index->val < array->ty->array_len && index->val % 5 == 0)
    return object_operand(array, node->tok, word + index->val / 5);
  return NULL;
}

static bool direct_byte(Node *node, char **operand, int *field) {
  if (node->kind == ND_VAR && byte_type(node->ty)) {
    *operand = object_operand(node->var, node->tok, 0);
    *field = 1;
    return true;
  }
  Obj *array;
  Node *index;
  if (!byte_array_index(node, &array, &index) || index->kind != ND_NUM ||
      index->val < 0 || index->val >= array->ty->array_len)
    return false;
  *operand = object_operand(array, node->tok, index->val / 5);
  *field = index->val % 5 + 1;
  return true;
}

static bool unit_scale(Node *node) {
  return node->kind == ND_MUL && node->rhs->kind == ND_NUM && node->rhs->val == 1 &&
         node->ty && node->ty->kind == TY_INT && node->lhs->ty &&
         node->lhs->ty->kind == TY_INT &&
         node->ty->is_unsigned == node->lhs->ty->is_unsigned;
}

static Node *integer_operand(Node *node) {
  while ((node->kind == ND_CAST && node->ty->kind == TY_INT &&
          node->lhs->ty->kind == TY_INT &&
          node->ty->is_unsigned == node->lhs->ty->is_unsigned) ||
         unit_scale(node))
    node = node->lhs;
  return node;
}

static bool integer_literal(Node *node, long *value) {
  node = integer_operand(node);
  if (node->ty->kind != TY_INT || node->ty->is_unsigned)
    return false;
  bool negative = node->kind == ND_NEG;
  if (negative)
    node = integer_operand(node->lhs);
  if (node->kind != ND_NUM || node->ty->kind != TY_INT || node->ty->is_unsigned ||
      node->val < 0 || node->val > 1073741823L)
    return false;
  *value = negative ? -node->val : node->val;
  return true;
}

static bool simple_int_index(Node *index) {
  return index->kind == ND_VAR && index->ty->kind == TY_INT &&
         !index->ty->is_unsigned;
}

static bool constant_int_index(Obj *array, Node *index, int *offset) {
  index = integer_operand(index);
  long value;
  if (index->kind == ND_NUM) {
    value = index->val;
  } else if (unroll_index && index->kind == ND_VAR && index->var == unroll_index) {
    value = unroll_value;
  } else if (unroll_index && index->kind == ND_ADD) {
    Node *base = integer_operand(index->lhs);
    Node *step = integer_operand(index->rhs);
    if (base->kind != ND_VAR || base->var != unroll_index || step->kind != ND_NUM)
      return false;
    value = unroll_value + step->val;
  } else {
    return false;
  }
  if (value < 0 || value >= array->ty->array_len)
    return false;
  *offset = value;
  return true;
}

static bool int_index_parts(Obj *array, Node *index, Obj **variable, int *offset) {
  index = integer_operand(index);
  *offset = 0;
  if (index->kind == ND_ADD) {
    Node *step = integer_operand(index->rhs);
    if (step->kind != ND_NUM || step->val < 0 ||
        step->val >= array->ty->array_len)
      return false;
    *offset = step->val;
    index = integer_operand(index->lhs);
  }
  if (!simple_int_index(index))
    return false;
  *variable = index->var;
  return true;
}

static bool simple_int_value(Node *node) {
  if (node->kind == ND_CAST && node->ty->kind == TY_INT &&
      node->lhs->ty->kind == TY_INT)
    return simple_int_value(node->lhs);
  if (node->kind == ND_NUM || (node->kind == ND_VAR && node->ty->kind == TY_INT))
    return !node->ty->is_unsigned;
  if (node->kind == ND_DEREF) {
    Obj *array;
    Node *index;
    Obj *variable;
    int offset;
    return int_array_index(node, &array, &index) &&
           (int_index_parts(array, index, &variable, &offset) ||
            constant_int_index(array, index, &offset));
  }
  if (node->kind == ND_ADD || node->kind == ND_SUB || node->kind == ND_MUL ||
      node->kind == ND_DIV || node->kind == ND_MOD)
    return simple_int_value(node->lhs) && simple_int_value(node->rhs);
  return false;
}

static bool uses_object(Node *node, Obj *object) {
  if (!node)
    return false;
  return (node->kind == ND_VAR && node->var == object) ||
         uses_object(node->next, object) || uses_object(node->lhs, object) ||
         uses_object(node->rhs, object) || uses_object(node->cond, object) ||
         uses_object(node->then, object) || uses_object(node->els, object) ||
         uses_object(node->init, object) || uses_object(node->inc, object) ||
         uses_object(node->body, object) || uses_object(node->args, object) ||
         uses_object(node->cas_addr, object) || uses_object(node->cas_old, object) ||
         uses_object(node->cas_new, object) || uses_object(node->atomic_expr, object);
}

static bool takes_address(Node *node, Obj *object) {
  if (!node)
    return false;
  if (node->kind == ND_ADDR && node->lhs->kind == ND_VAR && node->lhs->var == object)
    return true;
  return takes_address(node->next, object) || takes_address(node->lhs, object) ||
         takes_address(node->rhs, object) || takes_address(node->cond, object) ||
         takes_address(node->then, object) || takes_address(node->els, object) ||
         takes_address(node->init, object) || takes_address(node->inc, object) ||
         takes_address(node->body, object) || takes_address(node->args, object) ||
         takes_address(node->cas_addr, object) || takes_address(node->cas_old, object) ||
         takes_address(node->cas_new, object) || takes_address(node->atomic_expr, object);
}

static bool initialized_int_elements(Node *node, Obj *object, bool *seen) {
  if (node->kind == ND_NULL_EXPR)
    return true;
  if (node->kind == ND_COMMA)
    return initialized_int_elements(node->lhs, object, seen) &&
           initialized_int_elements(node->rhs, object, seen);
  if (node->kind != ND_ASSIGN)
    return false;
  Obj *array;
  Node *index;
  Node *value = integer_operand(node->rhs);
  if (!int_array_index(node->lhs, &array, &index) || array != object ||
      index->kind != ND_NUM || index->val < 0 ||
      index->val >= object->ty->array_len || seen[index->val] ||
      value->kind != ND_NUM)
    return false;
  seen[index->val] = true;
  return true;
}

static bool fully_initialized_int_array(Node *node, Obj *object) {
  if (object->ty->kind != TY_ARRAY || object->ty->base->kind != TY_INT ||
      object->ty->array_len <= 0)
    return false;
  bool *seen = calloc(object->ty->array_len, sizeof(*seen));
  if (!seen)
    error("allocating initializer state failed: %s", strerror(errno));
  bool complete = initialized_int_elements(node, object, seen);
  for (int i = 0; i < object->ty->array_len; i++)
    complete &= seen[i];
  free(seen);
  return complete;
}

static bool fits_char(Node *node) {
  if (byte_type(node->ty))
    return true;
  if (node->kind == ND_NUM)
    return node->val >= 0 && node->val <= 63;
  if (node->kind == ND_CAST && node->ty->kind == TY_INT)
    return fits_char(node->lhs);
  return false;
}

static void zero_object(Node *node) {
  Obj *v = node->var;
  for (int i = 0; i < (v->ty->size + 4) / 5; i++)
    emit("        STZ %s", object_operand(v, node->tok, i));
}

static bool has_call(Node *node, Obj *target) {
  if (!node)
    return false;
  if (target && node->kind == ND_VAR && node->var == target)
    return true;
  if (node->kind == ND_FUNCALL) {
    if (!target && (node->lhs->kind != ND_VAR || !node->lhs->var->is_function))
      return true;
    if (node->lhs->kind == ND_VAR && node->lhs->var->is_function) {
      Obj *fn = node->lhs->var;
      if (target ? fn == target :
          fn->is_definition ||
          (strcmp(fn->name, "in") && strcmp(fn->name, "out") &&
           strcmp(fn->name, "chr") && strcmp(fn->name, "num") &&
           strcmp(fn->name, "printf") && strcmp(fn->name, "scanf") &&
           strcmp(fn->name, "exit")))
        return true;
    }
  }
  return has_call(node->next, target) || has_call(node->lhs, target) ||
         has_call(node->rhs, target) || has_call(node->cond, target) ||
         has_call(node->then, target) || has_call(node->els, target) ||
         has_call(node->init, target) || has_call(node->inc, target) ||
         has_call(node->body, target) || has_call(node->args, target) ||
         has_call(node->cas_addr, target) || has_call(node->cas_old, target) ||
         has_call(node->cas_new, target) || has_call(node->atomic_expr, target);
}

static bool has_user_call(Node *node) {
  return has_call(node, NULL);
}

static bool uses_function_address(Node *node, Obj *target) {
  if (!node)
    return false;
  if (node->kind == ND_VAR && node->var == target)
    return true;
  bool direct = node->kind == ND_FUNCALL && node->lhs->kind == ND_VAR &&
                node->lhs->var == target;
  return uses_function_address(node->next, target) ||
         (!direct && uses_function_address(node->lhs, target)) ||
         uses_function_address(node->rhs, target) ||
         uses_function_address(node->cond, target) ||
         uses_function_address(node->then, target) ||
         uses_function_address(node->els, target) ||
         uses_function_address(node->init, target) ||
         uses_function_address(node->inc, target) ||
         uses_function_address(node->body, target) ||
         uses_function_address(node->args, target) ||
         uses_function_address(node->cas_addr, target) ||
         uses_function_address(node->cas_old, target) ||
         uses_function_address(node->cas_new, target) ||
         uses_function_address(node->atomic_expr, target);
}

static bool function_address_taken(Obj *target) {
  for (Obj *fn = program; fn; fn = fn->next)
    if (fn->is_function && fn->is_definition &&
        uses_function_address(fn->body, target))
      return true;
  return false;
}

static char *source_line_start(Token *tok) {
  while (tok->origin)
    tok = tok->origin;
  char *start = tok->loc;
  while (start > tok->file->contents && start[-1] != '\n')
    start--;
  return start;
}

static int source_line(Token *tok) {
  while (tok->origin)
    tok = tok->origin;
  char *start = source_line_start(tok);
  if (source_file != tok->file || start < source_position) {
    source_file = tok->file;
    source_position = source_file->contents;
    source_line_number = 1;
  }
  while (source_position < start)
    if (*source_position++ == '\n')
      source_line_number++;
  return source_line_number;
}

static void source_comment(FILE *out, Token *tok) {
  char *start = source_line_start(tok);
  if (start == last_source_line)
    return;
  last_source_line = start;
  int line = source_line(tok);
  char *end = start;
  while (*end && *end != '\n')
    end++;
  while (start < end && (*start == ' ' || *start == '\t'))
    start++;
  fprintf(out, "* %d: %.*s\n", line, (int)(end - start), start);
}

static void variable_declarator(FILE *out, Type *ty, char *name) {
  if (ty->kind == TY_PTR || ty->kind == TY_ARRAY) {
    char *declarator;
    if (ty->kind == TY_ARRAY)
      declarator = format("%s[%d]", name, ty->array_len);
    else if (ty->base->kind == TY_ARRAY || ty->base->kind == TY_FUNC)
      declarator = format("(*%s)", name);
    else
      declarator = format("*%s", name);
    variable_declarator(out, ty->base, declarator);
    free(declarator);
    return;
  }
  switch (ty->kind) {
  case TY_FUNC: {
    char *params = NULL;
    size_t len = 0;
    FILE *stream = open_memstream(&params, &len);
    if (!stream)
      error("allocating function declaration failed: %s", strerror(errno));
    if (!ty->params && !ty->is_variadic)
      fprintf(stream, "void");
    for (Type *p = ty->params; p; p = p->next) {
      if (p != ty->params)
        fprintf(stream, ", ");
      variable_declarator(stream, p, "");
    }
    if (ty->is_variadic)
      fprintf(stream, "%s...", ty->params ? ", " : "");
    if (fclose(stream))
      error("writing function declaration failed: %s", strerror(errno));
    char *declarator = format("%s(%s)", name, params);
    variable_declarator(out, ty->return_ty, declarator);
    free(declarator);
    free(params);
    return;
  }
  case TY_VOID:
    fprintf(out, "void %s", name);
    return;
  case TY_BOOL:
    fprintf(out, "_Bool %s", name);
    return;
  case TY_CHAR:
    while (ty->origin)
      ty = ty->origin;
    fprintf(out, "%s %s", ty == ty_uchar ? "unsigned char" : "char", name);
    return;
  case TY_INT:
    fprintf(out, "%sint %s", ty->is_unsigned ? "unsigned " : "", name);
    return;
  case TY_LONG:
    fprintf(out, "long long %s", name);
    return;
  default:
    error("unsupported type in MIX variable declaration");
  }
}

static void variable_comment(FILE *out, Obj *v) {
  Token *tok = v->tok;
  char *name = format("%.*s", tok->len, tok->loc);
  fprintf(out, "* %d: ", source_line(tok));
  variable_declarator(out, v->ty, name);
  fprintf(out, ";\n");
  free(name);
}

static void source_comment_through(Token *first, Token *last) {
  Token *end = first;
  while (end && end != last)
    end = end->next;
  if (!end) {
    source_comment(code, first);
    source_comment(code, last);
    return;
  }
  for (Token *tok = first; tok; tok = tok->next) {
    source_comment(code, tok);
    if (tok == last)
      break;
  }
}

static void block_end_comment(Node *body, char *kind) {
  if (body && body->kind == ND_BLOCK && body->block_open) {
    if (body->block_close)
      fprintf(code, "* %d: } // %s\n", source_line(body->block_close), kind);
    else
      fprintf(code, "* } // %s\n", kind);
  }
}

static void push(void) {
  if (static_frame)
    main_uses_stack = true;
  emit("        STA 0,6");
  emit("        DEC6 1");
}

static void pop(void) {
  emit("        INC6 1");
  emit("        LDA 0,6");
}

static void expr(Node *node);
static void wide_expr(Node *node);
static void check_integer_casts(Node *node, Node *unwrapped);
static void branch_condition(Node *node, int target, bool when_true);
static void stmt(Node *node);
static void scoped_stmt(Node *node, char *kind);
static bool register_parameter(Obj *fn);

static void byte_address_to_word(bool aligned) {
  emit("        SRAX 5");
  emit("        DIV %s", constant(5));
  if (!optimize)
    emit("        JOV FAIL");
  if (aligned)
    emit("        JXNZ FAIL");
  emit("        STA TMPA");
  emit("        LD1 TMPA");
}

static void word_address_to_index(void) {
  emit("        STA TMPA");
  emit("        LD1 TMPA");
}

static void word_to_byte_address(void) {
  emit("        MUL %s", constant(5));
  emit("        SLAX 5");
}

static void byte_to_word_address(void) {
  emit("        SRAX 5");
  emit("        DIV %s", constant(5));
  emit("        JXNZ FAIL");
}

static bool null_constant(Node *node) {
  while (node->kind == ND_CAST)
    node = node->lhs;
  return node->kind == ND_NUM && node->val == 0;
}

// Leaves in rI1 the word address of the word-aligned object that a points to.
static void device_address(Node *a) {
  Node *inner = strip_pointer_casts(a);
  if (word_value(inner->ty)) {
    expr(inner);
    word_address_to_index();
  } else {
    expr(a);
    byte_address_to_word(true);
  }
}

static void byte_field(int id) {
  if (optimize)
    emit("        SLAX 5");
  else {
    emit("        STX TMPR");
    emit("        LDA TMPR");
  }
  emit("        INCA 1");
  emit("        MUL %s", constant(9));
  emit("        STX B%d(4:4)", id);
}

static char *indexed_char_address(Obj *array, Node *index, Token *tok) {
  char *base = object_operand(array, tok, 0);
  expr(index);
  emit("        SRAX 5");
  emit("        DIV %s", constant(5));
  emit("        STA TMPA");
  emit("        LD1 TMPA");
  if (array->is_local && !array->mix_static_local) {
    emit("        INC1 %s", base);
    return "0,1";
  }
  return format("%s,1", base);
}

static char *indexed_int_address(Obj *array, Node *index, Token *tok) {
  Obj *variable;
  int offset;
  if (!int_index_parts(array, index, &variable, &offset))
    unreachable();
  emit("        LD1 %s", object_operand(variable, index->tok, 0));
  char *base = object_operand(array, tok, offset);
  if (array->is_local && !array->mix_static_local) {
    emit("        INC1 %s", base);
    return "0,1";
  }
  return format("%s,1", base);
}

static bool simple_word_array_address(Node *node, Obj **array, Node **index) {
  node = strip_address_casts(node);
  if (node->kind != ND_ADDR)
    return false;
  node = node->lhs;
  if (!int_array_index(node, array, index) &&
      !pointer_array_index(node, array, index))
    return false;
  Obj *variable;
  int offset;
  return constant_int_index(*array, *index, &offset) ||
         int_index_parts(*array, *index, &variable, &offset);
}

static void narrow_char(void) {
  int done = label();
  emit("        STA TMPA");
  emit("        LDX TMPA");
  emit("        SRA 5");
  emit("        DIV %s", constant(64));
  emit("        STX TMPA");
  emit("        LDA TMPA");
  emit("        JANN L%d", done);
  emit("        ADD %s", constant(64));
  emit("L%d     NOP", done);
}

static void normalize_unsigned(void) {
  int done = label();
  emit("        JANN L%d", done);
  emit("        ADD %s", constant(1073741823));
  emit("        INCA 1");
  emit("L%d     NOP", done);
}

static void clear_overflow(void) {
  int done = label();
  emit("        JOV L%d", done);
  emit("L%d     NOP", done);
}

static void address(Node *node) {
  switch (node->kind) {
  case ND_VAR:
    if (node->var->is_function && !node->var->is_definition)
      error_tok(node->tok, "function %s has no definition", node->var->name);
    check_type(node->var->ty, node->tok);
    if (!node->var->is_local && node->var->init_data)
      error_tok(node->tok, "initialized data and string literals are not supported");
    emit("        ENTA %s", node->var->is_function ?
         object_label(node->var) : object_operand(node->var, node->tok, 0));
    if (!node->var->is_function && !mix_word_type(node->var->ty))
      word_to_byte_address();
    return;
  case ND_DEREF:
    if (optimize) {
      Obj *array, *variable;
      Node *index;
      int offset;
      if ((int_array_index(node, &array, &index) ||
           pointer_array_index(node, &array, &index)) &&
          (constant_int_index(array, index, &offset) ||
           int_index_parts(array, index, &variable, &offset))) {
        char *operand = constant_int_index(array, index, &offset) ?
                        object_operand(array, node->tok, offset) :
                        indexed_int_address(array, index, node->tok);
        emit("        ENTA %s", operand);
        return;
      }
    }
    expr(node->lhs);
    return;
  case ND_COMMA:
    expr(node->lhs);
    address(node->rhs);
    return;
  default:
    error_tok(node->tok, "unsupported lvalue on MIX");
  }
}

static void load(Type *ty, Token *tok) {
  check_type(ty, tok);
  if (ty->kind == TY_ARRAY || ty->kind == TY_FUNC)
    return;
  if (byte_type(ty)) {
    int id = label();
    byte_address_to_word(false);
    byte_field(id);
    emit("B%d     LDA 0,1(1:1)", id);
  } else {
    word_address_to_index();
    emit("        LDA 0,1");
  }
}

static void store(Type *ty, Token *tok) {
  check_type(ty, tok);
  if (ty->kind == TY_CHAR && !optimize)
    narrow_char();
  if (!byte_type(ty)) {
    emit("        INC6 1");
    emit("        LD1 0,6");
    emit("        STA 0,1");
    return;
  }
  emit("        STA TMPV");
  pop();
  byte_address_to_word(false);
  int id = label();
  byte_field(id);
  emit("        LDA TMPV");
  emit("B%d     STA 0,1(1:1)", id);
}

static void comparison(char *jump, char *operand) {
  int yes = label(), end = label();
  emit("        CMPA %s", operand);
  emit("        %s L%d", jump, yes);
  emit("        ENTA 0");
  emit("        JMP L%d", end);
  emit("L%d     ENTA 1", yes);
  emit("L%d     NOP", end);
}

static long device_value(Node *node) {
  while (node->kind == ND_CAST)
    node = node->lhs;
  if (node->kind != ND_NUM || node->val < 16 || node->val > 19)
    error_tok(node->tok, "MIX device must be a constant from 16 to 19");
  return node->val;
}

static int format_character(int c, Token *tok) {
  char *chars = " ABCDEFGHI~JKLMNOPQR[#STUVWXYZ0123456789.,()+-*/=$<>@;:'";
  if ('a' <= c && c <= 'z')
    c = toupper(c);
  char *p = c > 0 && c < 128 ? strchr(chars, c) : NULL;
  if (!p)
    error_tok(tok, "format character is not in the MIX character set");
  return p - chars;
}

static Node *format_literal(Node *arg, Token *tok) {
  if (!arg)
    error_tok(tok, "printf/scanf require a constant format string");
  while (arg->kind == ND_CAST)
    arg = arg->lhs;
  if (arg->kind != ND_VAR || arg->tok->kind != TK_STR ||
      arg->var->ty->kind != TY_ARRAY ||
      arg->var->ty->base->kind != TY_CHAR || !arg->var->init_data)
    error_tok(tok, "printf/scanf require a constant format string");
  int len = arg->var->ty->array_len - 1;
  if (len > 70)
    error_tok(arg->tok, "format string exceeds 70 characters");
  if (memchr(arg->var->init_data, 0, len))
    error_tok(arg->tok, "embedded NUL in format string is not supported");
  return arg;
}

static void format_buffer_clear(void) {
  int loop = label();
  need_format_buffer = true;
  emit("        ENT1 PBUF");
  emit("        ENT4 14");
  emit("L%d     STZ 0,1", loop);
  emit("        INC1 1");
  emit("        DEC4 1");
  emit("        J4NZ L%d", loop);
}

static void format_out(char *buffer) {
  int before = label(), after = label();
  emit("L%d     JBUS L%d(19)", before, before);
  emit("        OUT %s(19)", buffer);
  emit("L%d     JBUS L%d(19)", after, after);
}

static void print_word(long word, int len) {
  if (!len)
    return;
  need_print_word = true;
  load_constant(word);
  emit("        ENT4 %d", len);
  emit("        JMP PWORD");
}

static void print_call(Node *node, bool discard_result) {
  Node *literal = format_literal(node->args, node->tok);
  char *fmt = literal->var->init_data;
  int len = literal->var->ty->array_len - 1;
  bool newline = len && fmt[len - 1] == '\n';
  int end = len - newline;
  int max_output = 0, count = 0;
  bool single_nonnegative = false;
  Node *arg = node->args->next;
  for (int i = 0; i < end; i++) {
    if (fmt[i] == '%') {
      if (++i == end || fmt[i] != 'd')
        error_tok(literal->tok, "printf supports only %%d conversions");
      if (!arg)
        error_tok(node->tok, "not enough printf arguments");
      add_type(arg);
      if (arg->ty->kind != TY_INT && arg->ty->kind != TY_CHAR &&
          arg->ty->kind != TY_BOOL)
        error_tok(arg->tok, "printf %%d requires a one-word integer");
      Node *value = integer_operand(arg);
      bool nonnegative = byte_type(arg->ty) ||
                         (value->kind == ND_NUM && value->val >= 0);
      single_nonnegative = nonnegative;
      max_output += nonnegative ? 10 : 11;
      count++;
      arg = arg->next;
    } else {
      format_character((unsigned char)fmt[i], literal->tok);
      max_output++;
    }
  }
  if (arg)
    error_tok(node->tok, "too many printf arguments");
  if (max_output > 70)
    error_tok(literal->tok, "printf output may exceed 70 characters");

  if (!count) {
    FormatData *data = calloc(1, sizeof(*data));
    if (!data)
      error("allocating printf data failed: %s", strerror(errno));
    data->id = label();
    data->words = (end + 4) / 5;
    for (int i = 0; i < end; i++)
      data->values[i / 5] |= (long)format_character((unsigned char)fmt[i], literal->tok)
                             << (24 - 6 * (i % 5));
    data->next = format_data;
    format_data = data;
    format_out(format("S%d", data->id));
    if (!discard_result)
      load_constant(len);
    return;
  }

  int prefix = end - 2;
  if (count == 1 && prefix >= 0 && prefix % 5 == 0 &&
      !memcmp(fmt + prefix, "%d", 2)) {
    int negative = label(), done = label();
    char *first_word = prefix ? format("PBUF+%d", prefix / 5) : "PBUF";
    expr(node->args->next);
    emit("        STA TMPW");
    format_buffer_clear();
    for (int i = 0; i < prefix; i += 5) {
      long word = 0;
      for (int j = 0; j < 5; j++)
        word |= (long)format_character((unsigned char)fmt[i + j], literal->tok)
                << (24 - 6 * j);
      load_constant(word);
      if (i)
        emit("        STA PBUF+%d", i / 5);
      else
        emit("        STA PBUF");
    }
    emit("        LDA TMPW");
    emit("        CHAR");
    if (!single_nonnegative)
      emit("        JAN L%d", negative);
    emit("        STA %s", first_word);
    emit("        STX PBUF+%d", prefix / 5 + 1);
    if (!single_nonnegative) {
      emit("        JMP L%d", done);
      emit("L%d     STX PBUF+%d(1:1)", negative, prefix / 5 + 2);
      emit("        SRAX 1");
      emit("        STA %s", first_word);
      emit("        STX PBUF+%d", prefix / 5 + 1);
      emit("        ENTA %d", format_character('-', literal->tok));
      emit("        STA %s(1:1)", first_word);
      emit("L%d     NOP", done);
    }
    format_out("PBUF");
    if (!discard_result) {
      if (single_nonnegative) {
        load_constant(prefix + 10 + newline);
      } else {
        int neg_return = label(), ret_done = label();
        emit("        LDA TMPW");
        emit("        JAN L%d", neg_return);
        emit("        ENTA %d", prefix + 10 + newline);
        emit("        JMP L%d", ret_done);
        emit("L%d     ENTA %d", neg_return, prefix + 11 + newline);
        emit("L%d     NOP", ret_done);
      }
    }
    return;
  }

  for (arg = node->args->next; arg; arg = arg->next) {
    expr(arg);
    push();
  }
  format_buffer_clear();
  emit("        ENT3 0");
  int arg_index = 0, size = 0;
  long word = 0;
  for (int i = 0; i < end; i++) {
    if (fmt[i] == '%') {
      print_word(word, size);
      word = size = 0;
      emit("        LDA %d,6", count - arg_index++);
      need_print_number = true;
      emit("        JMP PNUM");
      i++;
    } else {
      word |= (long)format_character((unsigned char)fmt[i], literal->tok) << (24 - 6 * size);
      if (++size == 5) {
        print_word(word, size);
        word = size = 0;
      }
    }
  }
  print_word(word, size);
  format_out("PBUF");
  if (count)
    emit("        INC6 %d", count);
  if (!discard_result)
    emit("        ENTA %d,3", newline);
}

static void scan_call(Node *node, bool discard_result) {
  Node *literal = format_literal(node->args, node->tok);
  char *fmt = literal->var->init_data;
  int len = literal->var->ty->array_len - 1;
  char *direct[35] = {};
  int stack_index[35] = {};
  int count = 0, stacked = 0;
  Node *arg = node->args->next;
  for (int i = 0; i < len; i++) {
    if (fmt[i] == '%') {
      if (++i == len || fmt[i] != 'd')
        error_tok(literal->tok, "scanf supports only %%d conversions");
      if (!arg)
        error_tok(node->tok, "not enough scanf arguments");
      add_type(arg);
      if (arg->ty->kind != TY_PTR || arg->ty->base->kind != TY_INT ||
          arg->ty->base->is_unsigned)
        error_tok(arg->tok, "scanf %%d requires a pointer to int");
      direct[count] = optimize ? direct_address(arg, 0) : NULL;
      if (!direct[count])
        stack_index[count] = ++stacked;
      count++;
      arg = arg->next;
    } else if (!isspace((unsigned char)fmt[i])) {
      format_character((unsigned char)fmt[i], literal->tok);
    }
  }
  if (arg)
    error_tok(node->tok, "too many scanf arguments");

  int index = 0;
  for (arg = node->args->next; arg; arg = arg->next, index++) {
    if (!direct[index]) {
      expr(arg);
      push();
    }
  }
  need_format_buffer = need_scan_count = true;
  int before = label(), after = label(), done = label();
  emit("L%d     JBUS L%d(19)", before, before);
  emit("        IN PBUF(19)");
  emit("L%d     JBUS L%d(19)", after, after);
  emit("        STZ SCOUNT");
  emit("        ENT3 0");
  index = 0;
  for (int i = 0; i < len; i++) {
    if (fmt[i] == '%') {
      need_scan_number = need_scan_get = true;
      emit("        JMP SNUM");
      emit("        J4Z L%d", done);
      if (direct[index]) {
        emit("        STA %s", direct[index]);
      } else {
        emit("        LD1 %d,6", stacked - stack_index[index] + 1);
        emit("        STA 0,1");
      }
      emit("        LDA SCOUNT");
      emit("        INCA 1");
      emit("        STA SCOUNT");
      index++;
      i++;
    } else if (isspace((unsigned char)fmt[i])) {
      int loop = label(), stop = label();
      while (i + 1 < len && isspace((unsigned char)fmt[i + 1]))
        i++;
      need_scan_get = true;
      emit("L%d     CMP3 %s", loop, constant(70));
      emit("        JGE L%d", stop);
      emit("        JMP SGET");
      emit("        JANZ L%d", stop);
      emit("        INC3 1");
      emit("        JMP L%d", loop);
      emit("L%d     NOP", stop);
    } else {
      need_scan_get = true;
      emit("        CMP3 %s", constant(70));
      emit("        JGE L%d", done);
      emit("        JMP SGET");
      emit("        CMPA %s", constant(format_character((unsigned char)fmt[i], literal->tok)));
      emit("        JNE L%d", done);
      emit("        INC3 1");
    }
  }
  emit("L%d     NOP", done);
  if (stacked)
    emit("        INC6 %d", stacked);
  if (!discard_result)
    emit("        LDA SCOUNT");
}

static void call(Node *node, bool discard_result) {
  if (node->lhs->kind != ND_VAR || !node->lhs->var->is_function) {
    expr(node->lhs);
    push();
    int n = 0;
    for (Node *arg = node->args; arg; arg = arg->next) {
      expr(arg);
      push();
      n++;
      if (arg->ty->kind == TY_LONG) {
        emit("        STX TMPA");
        emit("        LDA TMPA");
        push();
        n++;
      }
    }
    emit("        LD1 %d,6", n + 1);
    emit("        JMP 0,1");
    emit("        INC6 %d", n + 1);
    return;
  }
  Obj *fn = node->lhs->var;
  Node *a = node->args;
  if (!strcmp(fn->name, "exit")) {
    Type *p = fn->ty->params;
    if (fn->is_definition || fn->ty->is_variadic ||
        fn->ty->return_ty->kind != TY_VOID || !p || p->kind != TY_INT ||
        p->is_unsigned || p->next || !a || a->next)
      error_tok(node->tok, "exit must be declared as void (int) and called with one argument");
    expr(a);
    emit("        HLT");
    return;
  }
  if (!strcmp(fn->name, "printf")) {
    Type *p = fn->ty->params;
    if (fn->is_definition || !fn->ty->is_variadic ||
        fn->ty->return_ty->kind != TY_INT || !p || p->kind != TY_PTR ||
        p->base->kind != TY_CHAR || p->next)
      error_tok(node->tok, "printf must be declared as int (const char *, ...)");
    print_call(node, discard_result);
    return;
  }
  if (!strcmp(fn->name, "scanf")) {
    Type *p = fn->ty->params;
    if (fn->is_definition || !fn->ty->is_variadic ||
        fn->ty->return_ty->kind != TY_INT || !p || p->kind != TY_PTR ||
        p->base->kind != TY_CHAR || p->next)
      error_tok(node->tok, "scanf must be declared as int (const char *, ...)");
    scan_call(node, discard_result);
    return;
  }
  if (!strcmp(fn->name, "in") || !strcmp(fn->name, "out")) {
    Type *p = fn->ty->params;
    if (fn->is_definition || fn->ty->is_variadic ||
        fn->ty->return_ty->kind != TY_VOID || !p || p->kind != TY_PTR ||
        !p->next || p->next->kind != TY_INT || p->next->is_unsigned ||
        p->next->next)
      error_tok(node->tok, "in/out must be declared as void (pointer, int)");
    if (!a || !a->next || a->next->next)
      error_tok(node->tok, "in/out require an address and device");
    int device = device_value(a->next);
    int before = label(), after = label();
    char *direct = optimize ? direct_address(a, 0) : NULL;
    if (!direct)
      device_address(a);
    emit("L%d     JBUS L%d(%d)", before, before, device);
    emit("        %s %s(%d)", !strcmp(fn->name, "in") ? "IN" : "OUT",
         direct ? direct : "0,1", device);
    emit("L%d     JBUS L%d(%d)", after, after, device);
    if (!discard_result)
      emit("        ENTA 0");
    return;
  }
  if (!strcmp(fn->name, "chr")) {
    Type *p = fn->ty->params;
    if (fn->is_definition || fn->ty->is_variadic ||
        fn->ty->return_ty->kind != TY_VOID || !p || p->kind != TY_INT ||
        p->is_unsigned || !p->next || p->next->kind != TY_PTR || p->next->next)
      error_tok(node->tok, "chr must be declared as void (int, pointer)");
    if (!a || !a->next || a->next->next)
      error_tok(node->tok, "chr requires a value and address");
    char *direct = optimize ? direct_address(a->next, 0) : NULL;
    expr(a);
    if (!direct) {
      push();
      device_address(a->next);
      pop();
    }
    emit("        CHAR");
    if (direct) {
      emit("        STA %s", direct);
      emit("        STX %s", direct_address(a->next, 1));
    } else {
      emit("        STA 0,1");
      emit("        STX 1,1");
    }
    if (!discard_result)
      emit("        ENTA 0");
    return;
  }
  if (!strcmp(fn->name, "num")) {
    Type *p = fn->ty->params;
    if (fn->is_definition || fn->ty->is_variadic ||
        fn->ty->return_ty->kind != TY_INT || fn->ty->return_ty->is_unsigned ||
        !p || p->kind != TY_PTR || p->next)
      error_tok(node->tok, "num must be declared as int (pointer)");
    if (!a || a->next)
      error_tok(node->tok, "num requires an address");
    char *direct = optimize ? direct_address(a, 0) : NULL;
    if (direct) {
      emit("        LDA %s", direct);
      emit("        LDX %s", direct_address(a, 1));
    } else {
      device_address(a);
      emit("        LDA 0,1");
      emit("        LDX 1,1");
    }
    emit("        NUM");
    emit("        JOV FAIL");
    return;
  }
  if (!fn->is_definition)
    error_tok(node->tok, "function %s has no definition", fn->name);
  if (fn->ty->is_variadic)
    error_tok(node->tok, "variadic functions are not supported");
  if (register_parameter(fn)) {
    expr(a);
    emit("        JMP %s", object_label(fn));
    return;
  }
  if (static_frame)
    main_uses_stack = true;
  int n = 0;
  for (; a; a = a->next) {
    expr(a);
    push();
    n++;
    if (a->ty->kind == TY_LONG) {
      emit("        STX TMPA");
      emit("        LDA TMPA");
      push();
      n++;
    }
  }
  emit("        JMP %s", object_label(fn));
  if (n)
    emit("        INC6 %d", n);
}

static bool direct_division(Node *node, bool remainder_in_x) {
  if (node->kind != ND_DIV && node->kind != ND_MOD)
    return false;
  Node *rhs = integer_operand(node->rhs);
  if (!((rhs->kind == ND_NUM && rhs->val != 0) ||
        (rhs->kind == ND_VAR && rhs->ty->kind == TY_INT)))
    return false;
  check_type(node->ty, node->tok);
  for (Node *operand = node->rhs; operand != rhs; operand = operand->lhs)
    check_type(operand->ty, operand->tok);
  check_type(rhs->ty, rhs->tok);
  bool literal = rhs->kind == ND_NUM;
  char *operand = literal ? constant(rhs->val) :
                           object_operand(rhs->var, rhs->tok, 0);
  expr(node->lhs);
  emit("        STA TMPA");
  if (!literal) {
    emit("        LDA %s", operand);
    emit("        JAZ FAIL");
  }
  emit("        LDX TMPA");
  if (!literal)
    emit("        LDA TMPA");
  emit("        SRA 5");
  // The one-word dividend and nonzero divisor cannot overflow DIV.
  // An earlier signed overflow is undefined by C, even though MIX's flag is sticky.
  emit("        DIV %s", operand);
  if (node->kind == ND_MOD && !remainder_in_x) {
    if (literal && rhs->val > 0) {
      emit("        SLAX 5");
    } else {
      emit("        STX TMPA");
      emit("        LDA TMPA");
    }
  }
  return true;
}

static bool wide_division(Node *node, bool remainder_in_x, bool save_quotient) {
  if (node->kind != ND_DIV && node->kind != ND_MOD)
    return false;
  Node *rhs = node->rhs;
  while (rhs->kind == ND_CAST && rhs->ty->kind == TY_LONG) {
    check_type(rhs->ty, rhs->tok);
    rhs = rhs->lhs;
  }
  rhs = integer_operand(rhs);
  if (!((rhs->kind == ND_NUM && rhs->val >= 0 && rhs->val <= 1073741823LL) ||
        (rhs->kind == ND_VAR && rhs->ty->kind == TY_INT && !rhs->ty->is_unsigned)))
    return false;
  if (rhs->kind == ND_NUM && rhs->val == 0) {
    wide_expr(node->lhs);
    emit("        JMP FAIL");
    return true;
  }
  char *divisor = rhs->kind == ND_NUM ? constant(rhs->val) :
                  object_operand(rhs->var, rhs->tok, 0);
  wide_expr(node->lhs);
  emit("        STA TMPA");
  emit("        STX TMPV");
  if (rhs->kind == ND_VAR) {
    emit("        LDA %s", divisor);
    emit("        JAZ FAIL");
  }
  emit("        LDX TMPA");
  emit("        LDA TMPA");
  emit("        SRA 5");
  emit("        DIV %s", divisor);
  if (node->kind == ND_DIV || save_quotient)
    emit("        STA TMPA");
  emit("        STX TMPR");
  emit("        LDA TMPR");
  emit("        LDX TMPV");
  emit("        DIV %s", divisor);
  if (node->kind == ND_DIV) {
    emit("        STA TMPV");
    emit("        LDX TMPV");
    emit("        LDA TMPA");
  } else if (!remainder_in_x) {
    emit("        STX TMPV");
    emit("        LDA TMPV");
    emit("        SRA 5");
  }
  return true;
}

static void wide_add(Node *node) {
  int carry = label(), negative_carry = label(), normalize = label();
  int positive = label(), negative = label(), done = label();
  wide_expr(node->lhs);
  push();
  emit("        STX TMPA");
  emit("        LDA TMPA");
  push();
  wide_expr(node->rhs);
  if (node->kind == ND_SUB) {
    emit("        STA TMPA");
    emit("        STX TMPV");
    emit("        LDAN TMPA");
    emit("        LDXN TMPV");
  }
  emit("        STA TMPA");
  emit("        STX TMPV");
  pop();
  emit("        ADD TMPV");
  emit("        STA TMPR");
  emit("        JOV L%d", carry);
  pop();
  emit("        ADD TMPA");
  emit("        STA TMPA");
  emit("        JMP L%d", normalize);
  emit("L%d     LDA 0,6", carry);
  emit("        JAN L%d", negative_carry);
  pop();
  emit("        ADD TMPA");
  emit("        INCA 1");
  emit("        STA TMPA");
  emit("        JMP L%d", normalize);
  emit("L%d     INC6 1", negative_carry);
  emit("        LDA 0,6");
  emit("        ADD TMPA");
  emit("        DECA 1");
  emit("        STA TMPA");
  emit("L%d     LDA TMPA", normalize);
  emit("        JAP L%d", positive);
  emit("        JAN L%d", negative);
  emit("        LDA TMPR");
  emit("        SRA 5");
  emit("        STA TMPA");
  emit("        JMP L%d", done);
  emit("L%d     LDA TMPR", positive);
  emit("        JANN L%d", done);
  emit("        ADD %s", constant(1073741823));
  emit("        INCA 1");
  emit("        STA TMPR");
  emit("        LDA TMPA");
  emit("        DECA 1");
  emit("        STA TMPA");
  emit("        JMP L%d", done);
  emit("L%d     LDA TMPR", negative);
  emit("        JANP L%d", done);
  emit("        SUB %s", constant(1073741823));
  emit("        DECA 1");
  emit("        STA TMPR");
  emit("        LDA TMPA");
  emit("        INCA 1");
  emit("        STA TMPA");
  emit("L%d     LDA TMPA", done);
  emit("        LDX TMPR");
}

static void wide_multiply(Node *node) {
  wide_expr(node->lhs);
  push();
  emit("        STX TMPA");
  emit("        LDA TMPA");
  push();
  wide_expr(node->rhs);
  emit("        STA TMPA");
  emit("        STX TMPV");
  pop();
  emit("        STA TMPR");
  emit("        MUL TMPV");
  push();
  emit("        STX TMPW");
  emit("        LDA 2,6");
  emit("        MUL TMPV");
  emit("        STX TMPV");
  emit("        LDA TMPR");
  emit("        MUL TMPA");
  emit("        STX TMPA");
  pop();
  emit("        ADD TMPV");
  emit("        ADD TMPA");
  emit("        LDX TMPW");
  emit("        INC6 1");
}

static void wide_expr(Node *node) {
  add_type(node);
  check_type(node->ty, node->tok);
  switch (node->kind) {
  case ND_NUM: {
    long high = node->val >> 30;
    long low = node->val & 1073741823LL;
    load_constant(high);
    if (low <= 4095)
      emit("        ENTX %ld", low);
    else
      emit("        LDX %s", constant(low));
    return;
  }
  case ND_VAR:
    emit("        LDA %s", object_operand(node->var, node->tok, 0));
    emit("        LDX %s", object_operand(node->var, node->tok, 1));
    return;
  case ND_ASSIGN:
    if (node->lhs->kind != ND_VAR)
      break;
    wide_expr(node->rhs);
    emit("        STA %s", object_operand(node->lhs->var, node->tok, 0));
    emit("        STX %s", object_operand(node->lhs->var, node->tok, 1));
    return;
  case ND_CAST:
    if (node->lhs->ty->kind == TY_LONG) {
      wide_expr(node->lhs);
      return;
    }
    if (node->lhs->ty->kind == TY_INT || node->lhs->ty->kind == TY_CHAR ||
        node->lhs->ty->kind == TY_BOOL) {
      expr(node->lhs);
      emit("        STA TMPA");
      emit("        LDX TMPA");
      emit("        SRA 5");
      return;
    }
    break;
  case ND_NEG:
    wide_expr(node->lhs);
    emit("        STA TMPA");
    emit("        STX TMPV");
    emit("        LDAN TMPA");
    emit("        LDXN TMPV");
    return;
  case ND_FUNCALL:
    call(node, false);
    return;
  case ND_ADD:
  case ND_SUB:
    wide_add(node);
    return;
  case ND_MUL:
    wide_multiply(node);
    return;
  case ND_DIV:
  case ND_MOD:
    if (wide_division(node, false, false))
      return;
    break;
  default:
    break;
  }
  error_tok(node->tok, "long long operation is not supported on MIX");
}

static bool compound_parts(Node *node, Node **target, NodeKind *operation, Node **rhs) {
  if (node->kind != ND_COMMA)
    return false;
  add_type(node);
  Node *save = node->lhs, *assign = node->rhs;
  if (save->kind != ND_ASSIGN || save->lhs->kind != ND_VAR ||
      assign->kind != ND_ASSIGN)
    return false;
  Node *address = strip_address_casts(save->rhs);
  if (address->kind != ND_ADDR)
    return false;
  Node *dest = assign->lhs;
  Node *value = integer_operand(assign->rhs);
  if (dest->kind != ND_DEREF || dest->ty->kind != TY_INT ||
      dest->ty->is_unsigned ||
      dest->lhs->kind != ND_VAR || dest->lhs->var != save->lhs->var ||
      (value->kind != ND_ADD && value->kind != ND_SUB && value->kind != ND_MUL))
    return false;
  Node *old = integer_operand(value->lhs);
  if (old->kind != ND_DEREF || old->lhs->kind != ND_VAR ||
      old->lhs->var != save->lhs->var)
    return false;
  *target = address->lhs;
  *operation = value->kind;
  *rhs = integer_operand(value->rhs);
  return true;
}

static bool constant_compound_parts(Node *node, Node **target, long *change) {
  NodeKind operation;
  Node *step;
  if (!compound_parts(node, target, &operation, &step) ||
      (operation != ND_ADD && operation != ND_SUB) ||
      step->kind != ND_NUM || step->val < -4095 || step->val > 4095)
    return false;
  *change = operation == ND_ADD ? step->val : -step->val;
  return true;
}

static bool postfix_index(Node *node, Node **target, long *change) {
  node = integer_operand(node);
  if (node->kind != ND_ADD)
    return false;
  Node *step = integer_operand(node->rhs);
  Node *update = integer_operand(node->lhs);
  if (step->kind != ND_NUM || step->ty->is_unsigned ||
      !constant_compound_parts(update, target, change) ||
      (*target)->kind != ND_VAR || (*target)->ty->kind != TY_INT ||
      (*target)->ty->is_unsigned || step->val != -*change)
    return false;
  Node *temp = update->lhs->lhs;
  return temp->kind == ND_VAR && temp->var->is_local && !*temp->var->name;
}

static bool constant_pointer_step(Node *node, long *change) {
  node = strip_address_casts(node);
  if (node->kind != ND_MUL)
    return false;
  Node *count = integer_operand(node->lhs);
  Node *size = integer_operand(node->rhs);
  if (count->kind != ND_NUM || size->kind != ND_NUM ||
      count->ty->is_unsigned || size->ty->is_unsigned ||
      count->val < -4095 || count->val > 4095 ||
      size->val < 1 || size->val > 4095 ||
      count->val * size->val < -4095 || count->val * size->val > 4095)
    return false;
  *change = count->val * size->val;
  return true;
}

// Matches a word pointer variable plus a constant element offset.
static bool simple_pointer(Node *node, Obj **var, long *offset) {
  node = strip_address_casts(node);
  *offset = 0;
  if ((node->kind == ND_ADD || node->kind == ND_SUB) && word_value(node->ty)) {
    long step;
    if (!constant_pointer_step(node->rhs, &step))
      return false;
    *offset = node->kind == ND_ADD ? step : -step;
    node = strip_address_casts(node->lhs);
  }
  if (node->kind != ND_VAR || node->ty->kind != TY_PTR || !word_value(node->ty))
    return false;
  *var = node->var;
  return true;
}

// Matches a one-word load through a simple word pointer.
static bool pointer_deref(Node *node, Obj **var, long *offset) {
  return node->kind == ND_DEREF &&
         (node->ty->kind == TY_INT || node->ty->kind == TY_PTR) &&
         simple_pointer(node->lhs, var, offset);
}

static char *load_pointer(Obj *var, long offset, Token *tok) {
  emit("        LD1 %s", object_operand(var, tok, 0));
  return format("%ld,1", offset);
}

static bool constant_compound_update(Node *node) {
  Node *target;
  long change;
  if (!constant_compound_parts(node, &target, &change))
    return false;
  if (target->kind == ND_VAR && target->ty->kind == TY_INT) {
    char *operand = object_operand(target->var, node->tok, 0);
    emit("        LDA %s", operand);
    emit("        INCA %ld", change);
    emit("        STA %s", operand);
    return true;
  }
  Obj *array;
  Node *index;
  if (!int_array_index(target, &array, &index) || !simple_int_index(index))
    return false;
  char *operand = indexed_int_address(array, index, node->tok);
  emit("        LDA %s", operand);
  emit("        INCA %ld", change);
  emit("        STA %s", operand);
  return true;
}

static bool pointer_compound_update(Node *node) {
  if (node->kind != ND_COMMA)
    return false;
  add_type(node);
  Node *save = node->lhs, *assign = node->rhs;
  if (save->kind != ND_ASSIGN || save->lhs->kind != ND_VAR ||
      !save->lhs->var->is_local || *save->lhs->var->name ||
      assign->kind != ND_ASSIGN)
    return false;
  Node *address = strip_address_casts(save->rhs);
  Node *dest = assign->lhs;
  Node *value = strip_address_casts(assign->rhs);
  if (address->kind != ND_ADDR || address->lhs->kind != ND_VAR ||
      address->lhs->ty->kind != TY_PTR || dest->kind != ND_DEREF ||
      dest->ty->kind != TY_PTR || dest->lhs->kind != ND_VAR ||
      dest->lhs->var != save->lhs->var ||
      (value->kind != ND_ADD && value->kind != ND_SUB))
    return false;
  Node *old = strip_address_casts(value->lhs);
  Node *scaled = strip_address_casts(value->rhs);
  if (old->kind != ND_DEREF || old->lhs->kind != ND_VAR ||
      old->lhs->var != save->lhs->var || scaled->kind != ND_MUL)
    return false;
  Node *count = integer_operand(scaled->lhs);
  Node *size = integer_operand(scaled->rhs);
  if (count->kind != ND_NUM || size->kind != ND_NUM ||
      count->ty->is_unsigned || size->ty->is_unsigned ||
      size->val != mix_pointer_scale(address->lhs->ty->base) ||
      count->val < -4095 || count->val > 4095 ||
      size->val < 1 || size->val > 4095 ||
      count->val * size->val < -4095 || count->val * size->val > 4095)
    return false;
  long change = count->val * size->val;
  if (value->kind == ND_SUB)
    change = -change;
  char *operand = object_operand(address->lhs->var, node->tok, 0);
  emit("        LDA %s", operand);
  emit("        INCA %ld", change);
  emit("        STA %s", operand);
  return true;
}

static bool simple_scalar_rhs(Node *node) {
  node = integer_operand(node);
  if (node->kind == ND_CAST && node->ty->kind == TY_INT &&
      node->lhs->ty->kind == TY_CHAR) {
    char *operand;
    int field;
    return direct_byte(node->lhs, &operand, &field);
  }
  if (node->kind == ND_NUM || (node->kind == ND_VAR && node->ty->kind == TY_INT))
    return !node->ty->is_unsigned;
  if (node->kind == ND_ADD || node->kind == ND_SUB || node->kind == ND_MUL)
    return simple_scalar_rhs(node->lhs) && simple_scalar_rhs(node->rhs);
  return false;
}

// A local that only this activation can read or change: other code cannot
// reach it while an expression is evaluated.
static bool address_escapes(Node *node, Obj *object) {
  if (!node)
    return false;
  // The temporary pointer of a compound assignment does not escape.
  if (node->kind == ND_COMMA && node->lhs->kind == ND_ASSIGN &&
      node->lhs->lhs->kind == ND_VAR && node->lhs->lhs->var->is_local &&
      !*node->lhs->lhs->var->name) {
    Node *address = strip_pointer_casts(node->lhs->rhs);
    if (address->kind == ND_ADDR && address->lhs->kind == ND_VAR &&
        address->lhs->var == object)
      return address_escapes(node->rhs, object);
  }
  if (node->kind == ND_ADDR && node->lhs->kind == ND_VAR && node->lhs->var == object)
    return true;
  return address_escapes(node->next, object) || address_escapes(node->lhs, object) ||
         address_escapes(node->rhs, object) || address_escapes(node->cond, object) ||
         address_escapes(node->then, object) || address_escapes(node->els, object) ||
         address_escapes(node->init, object) || address_escapes(node->inc, object) ||
         address_escapes(node->body, object) || address_escapes(node->args, object);
}

static bool private_local(Obj *var) {
  return var->is_local && !address_escapes(current_function->body, var);
}

static bool scalar_compound_update(Node *node) {
  Node *target, *rhs;
  NodeKind operation;
  if (!compound_parts(node, &target, &operation, &rhs) ||
      target->kind != ND_VAR || target->ty->kind != TY_INT ||
      target->ty->is_unsigned || rhs->ty->kind != TY_INT || rhs->ty->is_unsigned)
    return false;
  char *operand = object_operand(target->var, node->tok, 0);
  if ((!simple_scalar_rhs(rhs) && !private_local(target->var)) ||
      uses_object(rhs, target->var)) {
    emit("        LDA %s", operand);
    push();
    expr(rhs);
    emit("        STA TMPV");
    pop();
    if (operation == ND_ADD)
      emit("        ADD TMPV");
    else if (operation == ND_SUB)
      emit("        SUB TMPV");
    else {
      emit("        MUL TMPV");
      emit("        SLAX 5");
    }
    emit("        STA %s", operand);
    return true;
  }
  expr(rhs);
  if (operation == ND_SUB) {
    emit("        STA TMPV");
    emit("        LDA %s", operand);
    emit("        SUB TMPV");
  } else if (operation == ND_ADD) {
    emit("        ADD %s", operand);
  } else {
    emit("        MUL %s", operand);
    emit("        SLAX 5");
  }
  emit("        STA %s", operand);
  return true;
}

static void expr(Node *node) {
  if (optimize && (constant_compound_update(node) || scalar_compound_update(node) ||
                   pointer_compound_update(node)))
    return;
  if (node->kind == ND_COMMA) {
    expr(node->lhs);
    expr(node->rhs);
    return;
  }
  if (node->kind == ND_NULL_EXPR) {
    emit("        ENTA 0");
    return;
  }
  if (node->kind == ND_MEMZERO) {
    zero_object(node);
    emit("        ENTA 0");
    return;
  }
  add_type(node);
  if (!node->ty)
    error_tok(node->tok, "expression is not supported by the MIX target");
  check_type(node->ty, node->tok);
  if (node == reused_char)
    return;
  if (node->ty->kind == TY_LONG) {
    wide_expr(node);
    return;
  }
  if ((node->kind == ND_EQ || node->kind == ND_NE ||
       node->kind == ND_LT || node->kind == ND_LE) &&
      node->lhs->ty->kind == TY_LONG) {
    int yes = label(), end = label();
    branch_condition(node, yes, true);
    emit("        ENTA 0");
    emit("        JMP L%d", end);
    emit("L%d     ENTA 1", yes);
    emit("L%d     NOP", end);
    return;
  }
  Node *pointer = optimize ? pointer_comparison_operand(node) : NULL;
  if (pointer) {
    expr(node->lhs);
    comparison(node->kind == ND_EQ ? "JE" : "JNE",
               object_operand(pointer->var, pointer->tok, 0));
    return;
  }
  if (unit_scale(node)) {
    expr(node->lhs);
    return;
  }
  switch (node->kind) {
  case ND_NUM:
    if (node->val < -1073741823LL || node->val > 1073741823LL)
      error_tok(node->tok, "integer literal out of MIX range");
    load_constant(node->val);
    return;
  case ND_VAR:
  case ND_DEREF:
    if (optimize) {
      Obj *pointer;
      long offset;
      if (pointer_deref(node, &pointer, &offset)) {
        emit("        LDA %s", load_pointer(pointer, offset, node->tok));
        return;
      }
    }
    if (optimize && (node->ty->kind == TY_INT || node->ty->kind == TY_PTR)) {
      Obj *array;
      Node *index;
      if (int_array_index(node, &array, &index) ||
          pointer_array_index(node, &array, &index)) {
        int constant_index;
        if (constant_int_index(array, index, &constant_index)) {
          emit("        LDA %s", object_operand(array, node->tok, constant_index));
          return;
        }
        Obj *variable;
        int offset;
        if (int_index_parts(array, index, &variable, &offset)) {
          emit("        LDA %s", indexed_int_address(array, index, node->tok));
          return;
        }
      }
    }
    if (optimize && byte_type(node->ty)) {
      char *operand;
      int field;
      if (direct_byte(node, &operand, &field)) {
        emit("        LDA %s(%d:%d)", operand, field, field);
        return;
      }
      Obj *array;
      Node *index;
      if (byte_array_index(node, &array, &index) && index->kind != ND_NUM) {
        int id = label();
        char *base = indexed_char_address(array, index, node->tok);
        byte_field(id);
        emit("B%d     LDA %s(1:1)", id, base);
        return;
      }
    }
    if (optimize && node->kind == ND_VAR &&
        (node->ty->kind == TY_INT || node->ty->kind == TY_PTR)) {
      emit("        LDA %s", object_operand(node->var, node->tok, 0));
      return;
    }
    address(node);
    load(node->ty, node->tok);
    return;
  case ND_ADDR:
    address(node->lhs);
    return;
  case ND_ASSIGN:
    if (optimize && node->ty->kind == TY_PTR) {
      Obj *array, *variable;
      Node *index;
      int offset;
      Node *value = strip_address_casts(node->rhs);
      Obj *source;
      Node *source_index;
      if (pointer_array_index(node->lhs, &array, &index) &&
          ((value->kind == ND_VAR && value->ty->kind == TY_PTR) ||
           simple_word_array_address(node->rhs, &source, &source_index)) &&
          (constant_int_index(array, index, &offset) ||
           int_index_parts(array, index, &variable, &offset))) {
        expr(node->rhs);
        char *operand = constant_int_index(array, index, &offset) ?
                        object_operand(array, node->tok, offset) :
                        indexed_int_address(array, index, node->tok);
        emit("        STA %s", operand);
        return;
      }
    }
    if (optimize && (node->ty->kind == TY_INT || node->ty->kind == TY_PTR)) {
      Obj *pointer;
      long offset;
      if (pointer_deref(node->lhs, &pointer, &offset) && simple_int_value(node->rhs)) {
        expr(node->rhs);
        emit("        STA %s", load_pointer(pointer, offset, node->tok));
        return;
      }
    }
    if (optimize && node->ty->kind == TY_INT) {
      Obj *array;
      Node *index;
      if (int_array_index(node->lhs, &array, &index)) {
        int constant_index;
        if (constant_int_index(array, index, &constant_index)) {
          expr(node->rhs);
          emit("        STA %s", object_operand(array, node->tok, constant_index));
          return;
        }
        Obj *variable;
        int offset;
        Node *target;
        long change;
        Node *value = integer_operand(node->rhs);
        if (postfix_index(index, &target, &change) &&
            value->kind == ND_VAR && value->ty->kind == TY_INT &&
            !value->ty->is_unsigned && !uses_object(value, target->var)) {
          char *operand = indexed_int_address(array, target, node->tok);
          char *counter = object_operand(target->var, target->tok, 0);
          emit("        LDA %s", counter);
          emit("        INCA %ld", change);
          emit("        STA %s", counter);
          expr(node->rhs);
          emit("        STA %s", operand);
          return;
        }
        if (int_index_parts(array, index, &variable, &offset) &&
            simple_int_value(node->rhs)) {
          expr(node->rhs);
          emit("        STA %s", indexed_int_address(array, index, node->tok));
          return;
        }
      }
    }
    if (optimize && byte_type(node->ty)) {
      char *operand;
      int field;
      if (direct_byte(node->lhs, &operand, &field)) {
        expr(node->rhs);
        emit("        STA %s(%d:%d)", operand, field, field);
        return;
      }
      Obj *array;
      Node *index;
      Node *value = node->rhs;
      while (value->kind == ND_CAST &&
             (byte_type(value->ty) || value->ty->kind == TY_INT))
        value = value->lhs;
      if (byte_array_index(node->lhs, &array, &index) &&
          index->kind == ND_VAR && index->ty->kind == TY_INT &&
          value->kind == ND_NUM && value->val >= 0 && value->val <= 63) {
        int id = label();
        expr(node->rhs);
        emit("        STA TMPV");
        char *base = indexed_char_address(array, index, node->tok);
        byte_field(id);
        emit("        LDA TMPV");
        emit("B%d     STA %s(1:1)", id, base);
        return;
      }
    }
    if (optimize && node->lhs->kind == ND_VAR &&
        (node->ty->kind == TY_INT || node->ty->kind == TY_PTR)) {
      char *dest = object_operand(node->lhs->var, node->tok, 0);
      expr(node->rhs);
      emit("        STA %s", dest);
      return;
    }
    address(node->lhs);
    push();
    expr(node->rhs);
    store(node->ty, node->tok);
    return;
  case ND_CAST:
    if (node->ty->kind == TY_BOOL) {
      if (node->lhs->kind == ND_NUM) {
        load_constant(node->lhs->val != 0);
      } else if (node->lhs->ty->kind == TY_BOOL) {
        expr(node->lhs);
      } else {
        int yes = label(), end = label();
        branch_condition(node->lhs, yes, true);
        emit("        ENTA 0");
        emit("        JMP L%d", end);
        emit("L%d     ENTA 1", yes);
        emit("L%d     NOP", end);
      }
      return;
    }
    if (node->lhs->ty->kind == TY_LONG)
      error_tok(node->tok, "conversion from long long is not supported on MIX");
    expr(node->lhs);
    if (rescaling_cast(node) && !null_constant(node->lhs)) {
      if (word_value(node->lhs->ty))
        word_to_byte_address();
      else
        byte_to_word_address();
    }
    if (node->ty->kind == TY_CHAR && (!optimize || !fits_char(node->lhs)))
      narrow_char();
    long literal;
    if (node->ty->kind == TY_INT && node->ty->is_unsigned &&
        !(node->lhs->ty->kind == TY_INT && node->lhs->ty->is_unsigned) &&
        !(optimize && integer_literal(node->lhs, &literal) && literal >= 0))
      normalize_unsigned();
    return;
  case ND_NEG:
    if (optimize) {
      long value;
      if (integer_literal(node, &value)) {
        load_constant(value);
        return;
      }
    }
    expr(node->lhs);
    emit("        STA TMPV");
    emit("        LDAN TMPV");
    if (node->ty->kind == TY_INT && node->ty->is_unsigned)
      normalize_unsigned();
    return;
  case ND_NOT: {
    int yes = label(), end = label();
    if (node->lhs->ty->kind == TY_LONG)
      branch_condition(node->lhs, yes, false);
    else {
      expr(node->lhs);
      emit("        JAZ L%d", yes);
    }
    emit("        ENTA 0");
    emit("        JMP L%d", end);
    emit("L%d     ENTA 1", yes);
    emit("L%d     NOP", end);
    return;
  }
  case ND_LOGAND:
  case ND_LOGOR: {
    int decisive = label(), end = label();
    char *jump = node->kind == ND_LOGAND ? "JAZ" : "JANZ";
    if ((optimize && pointer_comparison_operand(node->lhs)) ||
        node->lhs->ty->kind == TY_LONG)
      branch_condition(node->lhs, decisive, node->kind == ND_LOGOR);
    else {
      expr(node->lhs);
      emit("        %s L%d", jump, decisive);
    }
    if ((optimize && pointer_comparison_operand(node->rhs)) ||
        node->rhs->ty->kind == TY_LONG)
      branch_condition(node->rhs, decisive, node->kind == ND_LOGOR);
    else {
      expr(node->rhs);
      emit("        %s L%d", jump, decisive);
    }
    emit("        ENTA %d", node->kind == ND_LOGAND);
    emit("        JMP L%d", end);
    emit("L%d     ENTA %d", decisive, node->kind == ND_LOGOR);
    emit("L%d     NOP", end);
    return;
  }
  case ND_COND: {
    int otherwise = label(), end = label();
    if (optimize || node->cond->ty->kind == TY_LONG)
      branch_condition(node->cond, otherwise, false);
    else {
      expr(node->cond);
      emit("        JAZ L%d", otherwise);
    }
    expr(node->then);
    emit("        JMP L%d", end);
    emit("L%d     NOP", otherwise);
    expr(node->els);
    emit("L%d     NOP", end);
    return;
  }
  case ND_FUNCALL:
    call(node, false);
    return;
  default:
    break;
  }

  long pointer_step;
  if (optimize && node->ty->kind == TY_PTR &&
      (node->kind == ND_ADD || node->kind == ND_SUB) &&
      constant_pointer_step(node->rhs, &pointer_step)) {
    expr(node->lhs);
    emit("        INCA %ld", node->kind == ND_ADD ? pointer_step : -pointer_step);
    return;
  }

  switch (node->kind) {
  case ND_ADD: case ND_SUB: case ND_MUL: case ND_DIV: case ND_MOD:
  case ND_EQ: case ND_NE: case ND_LT: case ND_LE:
    break;
  default:
    error_tok(node->tok, "expression is not supported by the MIX target");
  }
  if (optimize && direct_division(node, false))
    return;
  if (optimize && !(node->ty->kind == TY_INT && node->ty->is_unsigned) &&
      (node->kind == ND_ADD || node->kind == ND_SUB ||
                   node->kind == ND_MUL || node->kind == ND_EQ ||
                   node->kind == ND_NE || node->kind == ND_LT ||
                   node->kind == ND_LE)) {
    Node *rhs = integer_operand(node->rhs);
    Obj *array;
    Node *index;
    Obj *variable;
    int offset;
    Obj *pointer_var;
    long pointer_offset;
    bool through_pointer = pointer_deref(rhs, &pointer_var, &pointer_offset) &&
                           rhs->ty->kind == TY_INT && !rhs->ty->is_unsigned;
    if (through_pointer ||
        (int_array_index(rhs, &array, &index) &&
         (constant_int_index(array, index, &offset) ||
          int_index_parts(array, index, &variable, &offset)))) {
      for (Node *operand = node->rhs; operand != rhs; operand = operand->lhs)
        check_type(operand->ty, operand->tok);
      check_type(rhs->ty, rhs->tok);
      expr(node->lhs);
      int constant_index;
      char *operand = through_pointer ?
                      load_pointer(pointer_var, pointer_offset, rhs->tok) :
                      constant_int_index(array, index, &constant_index) ?
                      object_operand(array, rhs->tok, constant_index) :
                      indexed_int_address(array, index, rhs->tok);
      switch (node->kind) {
      case ND_ADD: emit("        ADD %s", operand); break;
      case ND_SUB: emit("        SUB %s", operand); break;
      case ND_MUL:
        emit("        MUL %s", operand);
        emit("        SLAX 5");
        break;
      case ND_EQ: comparison("JE", operand); break;
      case ND_NE: comparison("JNE", operand); break;
      case ND_LT: comparison("JL", operand); break;
      case ND_LE: comparison("JLE", operand); break;
      default: unreachable();
      }
      return;
    }
    long literal_value;
    bool literal = integer_literal(rhs, &literal_value);
    if (literal || (rhs->kind == ND_VAR && rhs->ty->kind == TY_INT)) {
      bool immediate = literal && literal_value >= -4095 &&
                       literal_value <= 4095 &&
                       (node->kind == ND_ADD || node->kind == ND_SUB);
      char *operand = immediate ? NULL :
                      literal ? constant(literal_value) :
                      object_operand(rhs->var, rhs->tok, 0);
      expr(node->lhs);
      switch (node->kind) {
      case ND_ADD:
      case ND_SUB:
        if (immediate)
          emit("        %s %ld", node->kind == ND_ADD ? "INCA" : "DECA", literal_value);
        else
          emit("        %s %s", node->kind == ND_ADD ? "ADD" : "SUB", operand);
        break;
      case ND_MUL:
        emit("        MUL %s", operand);
        emit("        SLAX 5");
        break;
      case ND_EQ: comparison("JE", operand); break;
      case ND_NE: comparison("JNE", operand); break;
      case ND_LT: comparison("JL", operand); break;
      case ND_LE: comparison("JLE", operand); break;
      default: unreachable();
      }
      return;
    }
  }
  Node *left = integer_operand(node->lhs);
  if (optimize && left->kind == ND_VAR && left->ty->kind == TY_INT &&
      !left->ty->is_unsigned && node->ty->kind == TY_INT && !node->ty->is_unsigned &&
      private_local(left->var) && !uses_object(node->rhs, left->var) &&
      (node->kind == ND_ADD || node->kind == ND_SUB || node->kind == ND_MUL)) {
    check_integer_casts(node->lhs, left);
    char *operand = object_operand(left->var, left->tok, 0);
    expr(node->rhs);
    if (node->kind == ND_ADD) {
      emit("        ADD %s", operand);
    } else if (node->kind == ND_MUL) {
      emit("        MUL %s", operand);
      emit("        SLAX 5");
    } else {
      emit("        STA TMPV");
      emit("        LDA %s", operand);
      emit("        SUB TMPV");
    }
    return;
  }
  expr(node->lhs);
  push();
  expr(node->rhs);
  emit("        STA TMPV");
  pop();
  switch (node->kind) {
  case ND_ADD:
    emit("        ADD TMPV");
    if (node->ty->kind == TY_INT && node->ty->is_unsigned)
      clear_overflow();
    break;
  case ND_SUB:
    emit("        SUB TMPV");
    if (node->ty->kind == TY_INT && node->ty->is_unsigned)
      normalize_unsigned();
    break;
  case ND_MUL:
    emit("        MUL TMPV");
    emit("        STX TMPV");
    emit("        LDA TMPV");
    break;
  case ND_DIV:
  case ND_MOD:
    emit("        STA TMPA");
    emit("        LDA TMPV");
    emit("        JAZ FAIL");
    emit("        LDX TMPA");
    emit("        LDA TMPA");
    emit("        SRA 5");
    emit("        DIV TMPV");
    if (!optimize)
      emit("        JOV FAIL");
    if (node->kind == ND_MOD) {
      emit("        STX TMPA");
      emit("        LDA TMPA");
    }
    break;
  case ND_EQ: comparison("JE", "TMPV"); break;
  case ND_NE: comparison("JNE", "TMPV"); break;
  case ND_LT: comparison("JL", "TMPV"); break;
  case ND_LE: comparison("JLE", "TMPV"); break;
  default: unreachable();
  }
}

static void expr_discard(Node *node) {
  if (constant_compound_update(node) || scalar_compound_update(node) ||
      pointer_compound_update(node))
    return;
  add_type(node);
  Node *pointer_value = strip_address_casts(node);
  if (pointer_value->kind == ND_ADD && pointer_value->ty->kind == TY_PTR) {
    Node *step = strip_address_casts(pointer_value->rhs);
    if (step->kind == ND_MUL &&
        integer_operand(step->lhs)->kind == ND_NUM &&
        integer_operand(step->rhs)->kind == ND_NUM &&
        pointer_compound_update(strip_address_casts(pointer_value->lhs)))
      return;
  }
  Node *value = integer_operand(node);
  if (value->kind == ND_ADD) {
    Node *step = integer_operand(value->rhs);
    if (step->kind == ND_NUM && (step->val == 1 || step->val == -1) &&
        constant_compound_update(integer_operand(value->lhs)))
      return;
  }
  if (node->kind == ND_NULL_EXPR)
    return;
  if (node->kind == ND_COMMA) {
    if (node->lhs->kind == ND_MEMZERO) {
      add_type(node->rhs);
      if (fully_initialized_int_array(node->rhs, node->lhs->var)) {
        expr_discard(node->rhs);
        return;
      }
      if (node->lhs->var->ty->kind == TY_LONG &&
          node->rhs->kind == ND_ASSIGN && node->rhs->lhs->kind == ND_VAR &&
          node->rhs->lhs->var == node->lhs->var) {
        Node *value = node->rhs->rhs;
        while (value->kind == ND_CAST && value->ty->kind == TY_LONG)
          value = value->lhs;
        if (value->kind == ND_NUM) {
          expr_discard(node->rhs);
          return;
        }
      }
    }
    if (node->lhs->kind == ND_MEMZERO &&
        node->lhs->var->ty->kind == TY_INT &&
        node->rhs->kind == ND_ASSIGN &&
        node->rhs->lhs->kind == ND_VAR &&
        node->rhs->lhs->var == node->lhs->var) {
      Node *value = node->rhs->rhs;
      while (value->kind == ND_CAST && value->ty->kind == TY_INT &&
             value->lhs->ty->kind == TY_INT)
        value = value->lhs;
      if (value->kind == ND_NUM ||
          (simple_int_value(value) && !uses_object(value, node->lhs->var)) ||
          (node->lhs->var->is_local && !uses_object(value, node->lhs->var) &&
           !takes_address(current_function->body, node->lhs->var))) {
        expr_discard(node->rhs);
        return;
      }
    }
    expr_discard(node->lhs);
    expr_discard(node->rhs);
    return;
  }
  if (node->kind == ND_MEMZERO) {
    zero_object(node);
    return;
  }
  if (node->kind == ND_FUNCALL) {
    add_type(node);
    if (!node->ty)
      error_tok(node->tok, "expression is not supported by the MIX target");
    check_type(node->ty, node->tok);
    call(node, true);
    return;
  }
  expr(node);
}

static Node *wide_comparison_operand(Node *node) {
  while (node->kind == ND_CAST &&
         (node->ty->kind == TY_LONG || node->ty->kind == TY_INT) &&
         (node->lhs->ty->kind == TY_LONG || node->lhs->ty->kind == TY_INT ||
          node->lhs->ty->kind == TY_BOOL) &&
         !(node->ty->kind == TY_INT && node->lhs->ty->kind == TY_INT &&
           node->ty->is_unsigned != node->lhs->ty->is_unsigned)) {
    check_type(node->ty, node->tok);
    check_type(node->lhs->ty, node->lhs->tok);
    node = node->lhs;
  }
  return node;
}

static bool wide_comparison_simple(Node *node) {
  if (node->kind == ND_NEG)
    return wide_comparison_operand(node->lhs)->kind == ND_NUM;
  return node->kind == ND_NUM ||
         (node->kind == ND_VAR && (node->ty->kind == TY_LONG ||
                                   node->ty->kind == TY_INT ||
                                   node->ty->kind == TY_BOOL));
}

static void branch_condition(Node *node, int target, bool when_true) {
  add_type(node);
  check_type(node->ty, node->tok);
  if (node->ty->kind == TY_LONG) {
    wide_expr(node);
    if (when_true) {
      emit("        JANZ L%d", target);
      emit("        JXNZ L%d", target);
    } else {
      int skip = label();
      emit("        JANZ L%d", skip);
      emit("        JXZ L%d", target);
      emit("L%d     NOP", skip);
    }
    return;
  }
  if ((node->kind == ND_LOGAND && !when_true) ||
      (node->kind == ND_LOGOR && when_true)) {
    branch_condition(node->lhs, target, when_true);
    branch_condition(node->rhs, target, when_true);
    return;
  }
  if (node->kind == ND_LOGAND || node->kind == ND_LOGOR) {
    int skip = label();
    branch_condition(node->lhs, skip, !when_true);
    branch_condition(node->rhs, target, when_true);
    emit("L%d     NOP", skip);
    return;
  }
  if (node->kind == ND_EQ || node->kind == ND_NE ||
      node->kind == ND_LT || node->kind == ND_LE) {
    if (node->lhs->ty->kind == TY_LONG) {
      Node *rhs = wide_comparison_operand(node->rhs);
      Node *value = node->lhs;
      bool reversed = false;
      if (!wide_comparison_simple(rhs)) {
        Node *other = wide_comparison_operand(node->lhs);
        if (other->kind == ND_NUM ||
            (other->kind == ND_NEG &&
             wide_comparison_operand(other->lhs)->kind == ND_NUM)) {
          rhs = other;
          value = node->rhs;
          reversed = true;
        }
      }
      if (!wide_comparison_simple(rhs))
        error_tok(node->tok, "long long comparison operand is not supported on MIX");
      char *high, *low;
      long literal = 0;
      bool is_literal = rhs->kind != ND_VAR;
      if (is_literal) {
        bool negative = rhs->kind == ND_NEG;
        Node *number = negative ? wide_comparison_operand(rhs->lhs) : rhs;
        literal = negative ? -number->val : number->val;
        long magnitude = negative ? -literal : literal;
        long high_value = magnitude >> 30;
        long low_value = magnitude & 1073741823LL;
        high = constant(negative ? -high_value : high_value);
        low = constant(negative ? -low_value : low_value);
      } else {
        check_type(rhs->ty, rhs->tok);
        high = rhs->ty->kind == TY_LONG ? object_operand(rhs->var, rhs->tok, 0) :
                                          constant(0);
        low = object_operand(rhs->var, rhs->tok, rhs->ty->kind == TY_LONG);
      }
      Node *lhs = value;
      while (lhs->kind == ND_CAST && lhs->lhs->ty->kind == TY_LONG)
        lhs = lhs->lhs;
      if ((node->kind == ND_EQ || node->kind == ND_NE) && is_literal && literal == 0 &&
          lhs->kind == ND_MOD && wide_division(lhs, true, false)) {
        bool zero = (node->kind == ND_EQ) == when_true;
        emit("        %s L%d", zero ? "JXZ" : "JXNZ", target);
        return;
      }
      wide_expr(value);
      if (!is_literal && rhs->ty->kind == TY_BOOL) {
        emit("        STA TMPA");
        emit("        STX TMPV");
        emit("        LDA %s(1:1)", low);
        emit("        STA TMPR");
        emit("        LDA TMPA");
        emit("        LDX TMPV");
        low = "TMPR";
      }
      char *jump = node->kind == ND_EQ ? (when_true ? "JE" : "JNE") :
                   node->kind == ND_NE ? (when_true ? "JNE" : "JE") :
                   node->kind == ND_LT ? (reversed ? (when_true ? "JG" : "JLE") :
                                                     (when_true ? "JL" : "JGE")) :
                                         (reversed ? (when_true ? "JGE" : "JL") :
                                                     (when_true ? "JLE" : "JG"));
      bool unequal = (node->kind == ND_NE) == when_true;
      if (node->kind == ND_EQ || node->kind == ND_NE) {
        int skip = label();
        emit("        CMPA %s", high);
        emit("        JNE L%d", unequal ? target : skip);
        emit("        CMPX %s", low);
        emit("        %s L%d", jump, target);
        if (!unequal)
          emit("L%d     NOP", skip);
      } else {
        int skip = label();
        emit("        CMPA %s", high);
        emit("        JL L%d", when_true != reversed ? target : skip);
        emit("        JG L%d", when_true != reversed ? skip : target);
        emit("        CMPX %s", low);
        emit("        %s L%d", jump, target);
        emit("L%d     NOP", skip);
      }
      return;
    }
    Node *rhs = integer_operand(node->rhs);
    Node *lhs = integer_operand(node->lhs);
    Node *pointer = pointer_comparison_operand(node);
    if (pointer) {
      expr(node->lhs);
      emit("        CMPA %s", object_operand(pointer->var, pointer->tok, 0));
      bool equal = (node->kind == ND_EQ) == when_true;
      emit("        %s L%d", equal ? "JE" : "JNE", target);
      return;
    }
    if ((node->kind == ND_EQ || node->kind == ND_NE) &&
        rhs->kind == ND_NUM && rhs->val == 0 && lhs->kind == ND_MOD) {
      for (Node *operand = node->lhs; operand != lhs; operand = operand->lhs)
        check_type(operand->ty, operand->tok);
      for (Node *operand = node->rhs; operand != rhs; operand = operand->lhs)
        check_type(operand->ty, operand->tok);
      check_type(rhs->ty, rhs->tok);
      if (direct_division(lhs, true)) {
        bool zero = (node->kind == ND_EQ) == when_true;
        emit("        %s L%d", zero ? "JXZ" : "JXNZ", target);
        return;
      }
    }
    Obj *array;
    Obj *variable;
    Node *index;
    int offset;
    Obj *pointer_var;
    long pointer_offset;
    bool through_pointer = pointer_deref(rhs, &pointer_var, &pointer_offset) &&
                           rhs->ty->kind == TY_INT && !rhs->ty->is_unsigned &&
                           !lhs->ty->is_unsigned;
    if (through_pointer ||
        (int_array_index(rhs, &array, &index) &&
         (constant_int_index(array, index, &offset) ||
          int_index_parts(array, index, &variable, &offset)))) {
      for (Node *operand = node->rhs; operand != rhs; operand = operand->lhs)
        check_type(operand->ty, operand->tok);
      check_type(rhs->ty, rhs->tok);
      expr(node->lhs);
      char *operand = through_pointer ?
                      load_pointer(pointer_var, pointer_offset, rhs->tok) :
                      constant_int_index(array, index, &offset) ?
                      object_operand(array, rhs->tok, offset) :
                      indexed_int_address(array, index, rhs->tok);
      char *jump = node->kind == ND_EQ ? (when_true ? "JE" : "JNE") :
                   node->kind == ND_NE ? (when_true ? "JNE" : "JE") :
                   node->kind == ND_LT ? (when_true ? "JL" : "JGE") :
                                         (when_true ? "JLE" : "JG");
      emit("        CMPA %s", operand);
      emit("        %s L%d", jump, target);
      return;
    }
    long literal_value;
    bool literal = integer_literal(rhs, &literal_value);
    if (literal || (rhs->kind == ND_VAR && rhs->ty->kind == TY_INT)) {
      for (Node *operand = node->rhs; operand != rhs; operand = operand->lhs)
        check_type(operand->ty, operand->tok);
      check_type(rhs->ty, rhs->tok);
      expr(node->lhs);
      if (literal && literal_value == 0) {
        char *jump = node->kind == ND_EQ ? (when_true ? "JAZ" : "JANZ") :
                     node->kind == ND_NE ? (when_true ? "JANZ" : "JAZ") :
                     node->kind == ND_LT ? (when_true ? "JAN" : "JANN") :
                                           (when_true ? "JANP" : "JAP");
        emit("        %s L%d", jump, target);
      } else {
        char *operand = literal ? constant(literal_value) :
                        object_operand(rhs->var, rhs->tok, 0);
        char *jump = node->kind == ND_EQ ? (when_true ? "JE" : "JNE") :
                     node->kind == ND_NE ? (when_true ? "JNE" : "JE") :
                     node->kind == ND_LT ? (when_true ? "JL" : "JGE") :
                                           (when_true ? "JLE" : "JG");
        emit("        CMPA %s", operand);
        emit("        %s L%d", jump, target);
      }
      return;
    }
    if (lhs->kind == ND_NUM ||
        (optimize && lhs->kind == ND_VAR && lhs->ty->kind == TY_INT &&
         !lhs->ty->is_unsigned)) {
      for (Node *operand = node->lhs; operand != lhs; operand = operand->lhs)
        check_type(operand->ty, operand->tok);
      check_type(lhs->ty, lhs->tok);
      expr(node->rhs);
      char *jump = node->kind == ND_EQ ? (when_true ? "JE" : "JNE") :
                   node->kind == ND_NE ? (when_true ? "JNE" : "JE") :
                   node->kind == ND_LT ? (when_true ? "JG" : "JLE") :
                                         (when_true ? "JGE" : "JL");
      emit("        CMPA %s", lhs->kind == ND_NUM ? constant(lhs->val) :
                                 object_operand(lhs->var, lhs->tok, 0));
      emit("        %s L%d", jump, target);
      return;
    }
    if (optimize) {
      // Evaluate the right operand first and compare against the stack.
      char *jump = node->kind == ND_EQ ? (when_true ? "JE" : "JNE") :
                   node->kind == ND_NE ? (when_true ? "JNE" : "JE") :
                   node->kind == ND_LT ? (when_true ? "JL" : "JGE") :
                                         (when_true ? "JLE" : "JG");
      expr(node->rhs);
      push();
      expr(node->lhs);
      emit("        INC6 1");
      emit("        CMPA 0,6");
      emit("        %s L%d", jump, target);
      return;
    }
  }
  expr(node);
  emit("        %s L%d", when_true ? "JANZ" : "JAZ", target);
}

static void branch_false(Node *node, int target) {
  branch_condition(node, target, false);
}

static Node *copy_loop_init(Node *init) {
  if (!init)
    return NULL;
  if (init->kind == ND_BLOCK) {
    Node *found = NULL;
    for (Node *n = init->body; n; n = n->next) {
      if (n->kind != ND_EXPR_STMT)
        return NULL;
      if (n->lhs->kind == ND_NULL_EXPR)
        continue;
      if (found)
        return NULL;
      found = n->lhs;
    }
    if (!found)
      return NULL;
    if (found->kind == ND_COMMA && found->lhs->kind == ND_MEMZERO)
      found = found->rhs;
    return found;
  }
  return init->kind == ND_EXPR_STMT ? init->lhs : NULL;
}

static bool unroll_safe(Node *node, bool *specialized) {
  for (; node; node = node->next) {
    add_type(node);
    if (node->kind == ND_FUNCALL || node->kind == ND_ADDR ||
        node->kind == ND_FOR || node->kind == ND_DO ||
        node->kind == ND_SWITCH || node->kind == ND_CASE ||
        node->kind == ND_GOTO || node->kind == ND_LABEL ||
        node->kind == ND_RETURN || node->kind == ND_STMT_EXPR ||
        node->kind == ND_CAS || node->kind == ND_EXCH)
      return false;
    if ((node->kind == ND_VAR || node->kind == ND_MEMZERO) &&
        node->var == unroll_index)
      return false;
    if (node->kind == ND_DEREF) {
      Obj *array;
      Node *index;
      int offset;
      if (!int_array_index(node, &array, &index))
        return false;
      if (uses_object(index, unroll_index)) {
        if (!constant_int_index(array, index, &offset))
          return false;
        *specialized = true;
      } else if (!unroll_safe(index, specialized)) {
        return false;
      }
      continue;
    }
    if (node->kind == ND_ASSIGN && node->lhs->kind != ND_VAR &&
        node->lhs->kind != ND_DEREF)
      return false;
    if (!unroll_safe(node->lhs, specialized) || !unroll_safe(node->rhs, specialized) ||
        !unroll_safe(node->cond, specialized) || !unroll_safe(node->then, specialized) ||
        !unroll_safe(node->els, specialized) || !unroll_safe(node->body, specialized))
      return false;
  }
  return true;
}

static bool small_loop_condition(Node *cond, Obj *index, long value, bool *result) {
  if (!cond || (cond->kind != ND_LT && cond->kind != ND_LE))
    return false;
  Node *lhs = integer_operand(cond->lhs), *rhs = integer_operand(cond->rhs);
  if (!((lhs->kind == ND_VAR && lhs->var == index && rhs->kind == ND_NUM) ||
        (rhs->kind == ND_VAR && rhs->var == index && lhs->kind == ND_NUM)))
    return false;
  long left = lhs->kind == ND_NUM ? lhs->val : value;
  long right = rhs->kind == ND_NUM ? rhs->val : value;
  *result = cond->kind == ND_LT ? left < right : left <= right;
  return true;
}

static bool uses_outside_loop(Node *node, Node *loop, Obj *index) {
  for (; node; node = node->next) {
    if (node == loop)
      continue;
    if ((node->kind == ND_VAR || node->kind == ND_MEMZERO ||
         node->kind == ND_VLA_PTR) && node->var == index)
      return true;
    if (uses_outside_loop(node->lhs, loop, index) ||
        uses_outside_loop(node->rhs, loop, index) ||
        uses_outside_loop(node->cond, loop, index) ||
        uses_outside_loop(node->then, loop, index) ||
        uses_outside_loop(node->els, loop, index) ||
        uses_outside_loop(node->init, loop, index) ||
        uses_outside_loop(node->inc, loop, index) ||
        uses_outside_loop(node->body, loop, index) ||
        uses_outside_loop(node->args, loop, index))
      return true;
  }
  return false;
}

static bool unroll_small_loop(Node *node) {
  Node *init = copy_loop_init(node->init);
  if (!allow_unroll || unroll_index || !init || init->kind != ND_ASSIGN ||
      init->lhs->kind != ND_VAR || !node->inc || !node->cond)
    return false;
  add_type(init);
  add_type(node->inc);
  add_type(node->cond);
  Obj *index = init->lhs->var;
  Node *initial = integer_operand(init->rhs);
  if (index->ty->kind != TY_INT || index->ty->is_unsigned ||
      initial->kind != ND_NUM || initial->val < -4093 || initial->val > 4093)
    return false;
  Node *inc = integer_operand(node->inc);
  if (inc->kind == ND_ADD) {
    Node *correction = integer_operand(inc->rhs);
    if (correction->kind != ND_NUM || (correction->val != 1 && correction->val != -1))
      return false;
    inc = integer_operand(inc->lhs);
  }
  Node *target;
  long step;
  if (!constant_compound_parts(inc, &target, &step) ||
      target->kind != ND_VAR || target->var != index || (step != 1 && step != -1))
    return false;
  long value = initial->val;
  bool condition;
  bool specialized = false;
  for (int i = 0; i < 2; i++) {
    if (!small_loop_condition(node->cond, index, value, &condition) || !condition)
      return false;
    unroll_index = index;
    unroll_value = value;
    bool safe = unroll_safe(node->then, &specialized);
    unroll_index = NULL;
    if (!safe)
      return false;
    value += step;
  }
  if (!specialized || !small_loop_condition(node->cond, index, value, &condition) || condition)
    return false;
  did_unroll = true;
  bool dead_index = index->is_local &&
                    !uses_outside_loop(current_function->body, node, index);
  if (dead_index)
    index->mix_dead_unroll_index = true;
  else
    stmt(node->init);
  for (int i = 0; i < 2; i++) {
    unroll_index = index;
    unroll_value = initial->val + i * step;
    scoped_stmt(node->then, "for");
    unroll_index = NULL;
  }
  if (!dead_index) {
    load_constant(value);
    emit("        STA %s", object_operand(index, node->tok, 0));
  }
  return true;
}

static bool copy_word_loop(Node *node) {
  Node *init = copy_loop_init(node->init);
  if (!init || init->kind != ND_ASSIGN || init->lhs->kind != ND_VAR)
    return false;
  add_type(init);
  Node *initial = integer_operand(init->rhs);
  Obj *index = init->lhs->var;
  if (index->ty->kind != TY_INT || index->ty->is_unsigned ||
      initial->kind != ND_NUM || initial->val != 0 || !node->cond || !node->inc)
    return false;
  add_type(node->cond);
  add_type(node->inc);
  Node *cond = node->cond;
  Node *limit = cond->kind == ND_LT ? integer_operand(cond->rhs) : NULL;
  Node *condition_index = cond->kind == ND_LT ? integer_operand(cond->lhs) : NULL;
  if (!limit || condition_index->kind != ND_VAR || condition_index->var != index ||
      limit->kind != ND_NUM || limit->val < 1 || limit->val > 63)
    return false;
  Node *inc = node->inc;
  if (inc->kind != ND_ASSIGN || inc->lhs->kind != ND_VAR || inc->lhs->var != index)
    return false;
  Node *sum = integer_operand(inc->rhs);
  if (sum->kind != ND_ADD)
    return false;
  Node *increment_index = integer_operand(sum->lhs);
  if (increment_index->kind != ND_VAR || increment_index->var != index)
    return false;
  Node *step = integer_operand(sum->rhs);
  if (step->kind != ND_NUM || step->val != 1)
    return false;
  Node *body = node->then;
  if (body->kind == ND_BLOCK) {
    body = body->body;
    if (!body || body->next)
      return false;
  }
  if (body->kind != ND_EXPR_STMT)
    return false;
  add_type(body->lhs);
  Node *assign = body->lhs;
  if (assign->kind != ND_ASSIGN)
    return false;
  Node *value = integer_operand(assign->rhs);
  Obj *dest, *src;
  Node *dest_index, *src_index;
  if (!int_array_index(assign->lhs, &dest, &dest_index) ||
      !int_array_index(value, &src, &src_index) || dest == src ||
      dest_index->kind != ND_VAR || dest_index->var != index ||
      src_index->kind != ND_VAR || src_index->var != index ||
      limit->val > dest->ty->array_len || limit->val > src->ty->array_len)
    return false;

  stmt(node->init);
  if (node->then->block_open)
    source_comment(code, node->then->block_open);
  source_comment(code, body->tok);
  emit("        ENT1 %s", object_operand(dest, body->tok, 0));
  emit("        MOVE %s(%ld)", object_operand(src, body->tok, 0), limit->val);
  block_end_comment(node->then, "for");
  load_constant(limit->val);
  emit("        STA %s", object_operand(index, body->tok, 0));
  return true;
}

static void check_integer_casts(Node *node, Node *unwrapped) {
  for (; node != unwrapped; node = node->lhs)
    check_type(node->ty, node->tok);
  check_type(node->ty, node->tok);
}

static bool divmod_pair(Node *first, Node *second) {
  if (!second || first->kind != ND_EXPR_STMT || second->kind != ND_EXPR_STMT)
    return false;
  add_type(first->lhs);
  add_type(second->lhs);
  Node *quotient = first->lhs, *remainder = second->lhs;
  if (quotient->kind != ND_ASSIGN || remainder->kind != ND_ASSIGN ||
      remainder->lhs->kind != ND_VAR || remainder->lhs->ty->kind != TY_INT)
    return false;
  Node *division = integer_operand(quotient->rhs);
  Node *modulus = integer_operand(remainder->rhs);
  if (division->kind != ND_DIV || modulus->kind != ND_MOD)
    return false;
  Node *dividend = integer_operand(division->lhs);
  Node *divisor = integer_operand(division->rhs);
  Node *mod_dividend = integer_operand(modulus->lhs);
  Node *mod_divisor = integer_operand(modulus->rhs);
  if (dividend->kind != ND_VAR || divisor->kind != ND_VAR ||
      mod_dividend->kind != ND_VAR || mod_divisor->kind != ND_VAR ||
      dividend->var != mod_dividend->var || divisor->var != mod_divisor->var ||
      dividend->ty->kind != TY_INT || dividend->ty->is_unsigned ||
      divisor->ty->kind != TY_INT || divisor->ty->is_unsigned)
    return false;
  Obj *array;
  Node *index;
  if (!int_array_index(quotient->lhs, &array, &index) || !simple_int_index(index))
    return false;

  check_type(quotient->ty, quotient->tok);
  check_type(remainder->ty, remainder->tok);
  check_integer_casts(quotient->rhs, division);
  check_integer_casts(remainder->rhs, modulus);
  check_integer_casts(modulus->lhs, mod_dividend);
  check_integer_casts(modulus->rhs, mod_divisor);
  source_comment(code, first->tok);
  if (!direct_division(division, false))
    unreachable();
  emit("        STA %s", indexed_int_address(array, index, quotient->tok));
  source_comment(code, second->tok);
  emit("        STX %s", object_operand(remainder->lhs->var, remainder->tok, 0));
  return true;
}

static bool terminates(Node *node) {
  if (!node)
    return false;
  if (node->kind == ND_RETURN || node->kind == ND_GOTO)
    return true;
  if (node->kind == ND_BLOCK) {
    Node *last = node->body;
    while (last && last->next)
      last = last->next;
    return terminates(last);
  }
  return node->kind == ND_IF && node->els &&
         terminates(node->then) && terminates(node->els);
}

static Node *promoted_char(Node *node) {
  while (node->kind == ND_CAST &&
         (node->ty->kind == TY_INT || node->ty->kind == TY_CHAR) &&
         node->lhs->ty->kind == TY_CHAR)
    node = node->lhs;
  return node;
}

static Node *reusable_char_after_if(Node *first, Node *second) {
  if (!second || first->kind != ND_IF || first->els || !terminates(first->then))
    return NULL;
  if (second->kind == ND_BLOCK && !second->block_open) {
    second = second->body;
    while (second && second->kind == ND_EXPR_STMT &&
           second->lhs->kind == ND_NULL_EXPR)
      second = second->next;
    if (!second || second->next)
      return NULL;
  }
  if (second->kind != ND_EXPR_STMT)
    return NULL;
  add_type(first->cond);
  Node *cond = first->cond;
  long value;
  if (cond->kind != ND_EQ || !integer_literal(cond->rhs, &value) || value != 0)
    return NULL;
  Node *checked = promoted_char(cond->lhs);
  Obj *array;
  Node *index;
  if (!char_array_index(checked, &array, &index) || !simple_int_index(index))
    return NULL;

  add_type(second->lhs);
  Node *assign = second->lhs;
  Obj *zeroed = NULL;
  if (assign->kind == ND_COMMA && assign->lhs->kind == ND_MEMZERO) {
    zeroed = assign->lhs->var;
    assign = assign->rhs;
  }
  if (assign->kind != ND_ASSIGN || assign->lhs->kind != ND_VAR ||
      assign->lhs->ty->kind != TY_INT || zeroed == index->var)
    return NULL;
  Node *call_node = integer_operand(assign->rhs);
  if (call_node->kind != ND_FUNCALL || call_node->lhs->kind != ND_VAR ||
      !call_node->lhs->var->is_function || !call_node->lhs->var->is_definition ||
      !call_node->args || call_node->args->next)
    return NULL;
  Node *argument = promoted_char(call_node->args);
  Obj *arg_array;
  Node *arg_index;
  if (!char_array_index(argument, &arg_array, &arg_index) ||
      !simple_int_index(arg_index) || arg_array != array ||
      arg_index->var != index->var)
    return NULL;
  return argument;
}

static bool wide_divmod_if(Node *node) {
  add_type(node->cond);
  Node *cond = node->cond;
  if (cond->kind != ND_EQ || cond->lhs->ty->kind != TY_LONG)
    return false;
  Node *mod = wide_comparison_operand(cond->lhs);
  Node *zero = wide_comparison_operand(cond->rhs);
  if (mod->kind != ND_MOD || zero->kind != ND_NUM || zero->val != 0)
    return false;
  Node *dividend = wide_comparison_operand(mod->lhs);
  Node *divisor = wide_comparison_operand(mod->rhs);
  if (dividend->kind != ND_VAR || dividend->ty->kind != TY_LONG ||
      divisor->kind != ND_VAR || divisor->ty->kind != TY_INT)
    return false;
  Node *first = node->then;
  if (first->kind == ND_BLOCK)
    first = first->body;
  if (!first || first->kind != ND_EXPR_STMT)
    return false;
  add_type(first->lhs);
  Node *assign = first->lhs;
  if (assign->kind != ND_ASSIGN || assign->lhs->kind != ND_VAR ||
      assign->lhs->var != dividend->var)
    return false;
  Node *division = wide_comparison_operand(assign->rhs);
  if (division->kind != ND_DIV)
    return false;
  Node *div_lhs = wide_comparison_operand(division->lhs);
  Node *div_rhs = wide_comparison_operand(division->rhs);
  if (div_lhs->kind != ND_VAR || div_lhs->var != dividend->var ||
      div_rhs->kind != ND_VAR || div_rhs->var != divisor->var)
    return false;

  int otherwise = label(), end = label();
  if (!wide_division(mod, true, true))
    unreachable();
  emit("        JXNZ L%d", otherwise);
  if (node->then->block_open)
    source_comment(code, node->then->block_open);
  source_comment(code, first->tok);
  emit("        STA TMPV");
  emit("        LDX TMPV");
  emit("        LDA TMPA");
  emit("        STA %s", object_operand(dividend->var, assign->tok, 0));
  emit("        STX %s", object_operand(dividend->var, assign->tok, 1));
  if (node->then->kind == ND_BLOCK)
    for (Node *n = first->next; n; n = n->next)
      stmt(n);
  block_end_comment(node->then, "if");
  if (node->els)
    emit("        JMP L%d", end);
  emit("L%d     NOP", otherwise);
  if (node->els) {
    source_comment(code, node->else_tok);
    scoped_stmt(node->els, "else");
    emit("L%d     NOP", end);
  }
  return true;
}

static void block_contents(Node *node) {
  for (Node *n = node->body; n; n = n->next) {
    Node *reuse = optimize ? reusable_char_after_if(n, n->next) : NULL;
    if (reuse) {
      stmt(n);
      reused_char = reuse;
      stmt(n->next);
      reused_char = NULL;
      n = n->next;
    } else if (optimize && divmod_pair(n, n->next))
      n = n->next;
    else
      stmt(n);
  }
}

static void scoped_stmt(Node *node, char *kind) {
  if (node->kind == ND_BLOCK && node->block_open) {
    source_comment(code, node->block_open);
    block_contents(node);
    block_end_comment(node, kind);
  } else {
    stmt(node);
  }
}

static void stmt(Node *node) {
  if (node->kind == ND_EXPR_STMT || node->kind == ND_RETURN ||
      node->kind == ND_IF || node->kind == ND_FOR || node->kind == ND_DO ||
      node->kind == ND_SWITCH || node->kind == ND_CASE ||
      node->kind == ND_GOTO || node->kind == ND_LABEL) {
    source_comment(code, node->tok);
    if ((node->kind == ND_IF || node->kind == ND_FOR || node->kind == ND_DO) &&
        node->then->kind == ND_BLOCK && node->then->block_open)
      source_comment_through(node->tok, node->then->block_open);
  }
  switch (node->kind) {
  case ND_BLOCK:
    if (node->block_open)
      scoped_stmt(node, "block");
    else
      block_contents(node);
    return;
  case ND_EXPR_STMT:
    if (optimize)
      expr_discard(node->lhs);
    else
      expr(node->lhs);
    return;
  case ND_RETURN:
    if (static_frame) {
      if (node->lhs)
        expr(node->lhs);
      else
        emit("        ENTA 0");
      emit("        HLT");
    } else {
      if (node->lhs)
        expr(node->lhs);
      else if (!optimize || !void_return)
        emit("        ENTA 0");
      emit("        JMP L%d", return_label);
    }
    return;
  case ND_SWITCH: {
    add_type(node->cond);
    if (node->cond->ty->kind != TY_INT && node->cond->ty->kind != TY_CHAR &&
        node->cond->ty->kind != TY_BOOL)
      error_tok(node->tok, "switch requires a one-word signed integer on MIX");
    check_type(node->cond->ty, node->tok);
    expr(node->cond);
    for (Node *c = node->case_next; c; c = c->case_next) {
      if (c->begin == c->end) {
        emit("        CMPA %s", constant(c->begin));
        emit("        JE L%d", named_label(c->label));
      } else {
        int next = label();
        emit("        CMPA %s", constant(c->begin));
        emit("        JL L%d", next);
        emit("        CMPA %s", constant(c->end));
        emit("        JLE L%d", named_label(c->label));
        emit("L%d     NOP", next);
      }
    }
    emit("        JMP L%d", named_label(node->default_case ?
                                        node->default_case->label : node->brk_label));
    scoped_stmt(node->then, "switch");
    emit("L%d     NOP", named_label(node->brk_label));
    return;
  }
  case ND_CASE:
    emit("L%d     NOP", named_label(node->label));
    stmt(node->lhs);
    return;
  case ND_IF: {
    if (optimize && wide_divmod_if(node))
      return;
    int otherwise = label(), end = label();
    add_type(node->cond);
    if (optimize || node->cond->ty->kind == TY_LONG)
      branch_false(node->cond, otherwise);
    else {
      expr(node->cond);
      emit("        JAZ L%d", otherwise);
    }
    scoped_stmt(node->then, "if");
    if (!optimize || (node->els && !terminates(node->then)))
      emit("        JMP L%d", end);
    emit("L%d     NOP", otherwise);
    if (node->els) {
      source_comment(code, node->else_tok);
      scoped_stmt(node->els, "else");
      emit("L%d     NOP", end);
    } else if (!optimize) {
      emit("L%d     NOP", end);
    }
    return;
  }
  case ND_FOR: {
    if (optimize && copy_word_loop(node))
      return;
    if (optimize && unroll_small_loop(node))
      return;
    int begin = label(), end = named_label(node->brk_label);
    int cont = named_label(node->cont_label);
    if (node->init)
      stmt(node->init);
    emit("L%d     NOP", begin);
    if (node->cond) {
      add_type(node->cond);
      bool always_true = node->cond->kind == ND_NUM &&
                         node->cond->ty->kind == TY_INT &&
                         !node->cond->ty->is_unsigned &&
                         node->cond->val > 0 && node->cond->val <= 1073741823;
      if (!optimize || !always_true) {
        if (optimize || node->cond->ty->kind == TY_LONG)
          branch_false(node->cond, end);
        else {
          expr(node->cond);
          emit("        JAZ L%d", end);
        }
      }
    }
    scoped_stmt(node->then, equal(node->tok, "while") ? "while" : "for");
    emit("L%d     NOP", cont);
    if (node->inc) {
      if (optimize)
        expr_discard(node->inc);
      else
        expr(node->inc);
    }
    emit("        JMP L%d", begin);
    emit("L%d     NOP", end);
    return;
  }
  case ND_DO: {
    int begin = label(), end = named_label(node->brk_label);
    int cont = named_label(node->cont_label);
    emit("L%d     NOP", begin);
    scoped_stmt(node->then, "do");
    if (node->then->kind == ND_BLOCK && node->then->block_close)
      source_comment(code, node->then->block_close);
    emit("L%d     NOP", cont);
    add_type(node->cond);
    if ((optimize && pointer_comparison_operand(node->cond)) ||
        node->cond->ty->kind == TY_LONG)
      branch_condition(node->cond, begin, true);
    else {
      expr(node->cond);
      emit("        JANZ L%d", begin);
    }
    emit("L%d     NOP", end);
    return;
  }
  case ND_GOTO:
    emit("        JMP L%d", named_label(node->unique_label));
    return;
  case ND_LABEL:
    emit("L%d     NOP", named_label(node->unique_label));
    stmt(node->lhs);
    return;
  default:
    error_tok(node->tok, "statement is not supported by the MIX target");
  }
}

static bool direct_integer_parameter(Obj *fn, Obj *var) {
  if (!optimize || var->mix_static_local ||
      (var->ty->kind != TY_INT && var->ty->kind != TY_PTR))
    return false;
  for (Obj *p = fn->params; p; p = p->next)
    if (p == var)
      return true;
  return false;
}

static bool stack_free_scalar(Node *node);

static bool stack_free_condition(Node *node) {
  add_type(node);
  node = integer_operand(node);
  if (node->kind == ND_EQ || node->kind == ND_NE ||
      node->kind == ND_LT || node->kind == ND_LE) {
    Node *rhs = integer_operand(node->rhs);
    long value;
    return (integer_literal(rhs, &value) ||
            (rhs->kind == ND_VAR && rhs->ty->kind == TY_INT && !rhs->ty->is_unsigned)) &&
           stack_free_scalar(node->lhs);
  }
  return stack_free_scalar(node);
}

static bool stack_free_scalar(Node *node) {
  add_type(node);
  node = integer_operand(node);
  if (node->ty->kind != TY_INT || node->ty->is_unsigned)
    return false;
  if (node->kind == ND_NUM || node->kind == ND_VAR)
    return true;
  long value;
  if (integer_literal(node, &value))
    return true;
  if (node->kind == ND_COND)
    return stack_free_condition(node->cond) &&
           stack_free_scalar(node->then) && stack_free_scalar(node->els);
  if (node->kind == ND_ADD || node->kind == ND_SUB || node->kind == ND_MUL) {
    Node *rhs = integer_operand(node->rhs);
    return (integer_literal(rhs, &value) ||
            (rhs->kind == ND_VAR && rhs->ty->kind == TY_INT && !rhs->ty->is_unsigned)) &&
           stack_free_scalar(node->lhs);
  }
  return false;
}

static bool stack_free_buffer(Node *node) {
  node = strip_address_casts(strip_pointer_casts(node));
  if (node->kind == ND_VAR)
    return !node->var->is_local && node->var->ty->kind == TY_ARRAY;
  return node->kind == ND_ADDR && node->lhs->kind == ND_VAR &&
         !node->lhs->var->is_local;
}

static bool stack_free_builtin(Node *node) {
  if (node->kind != ND_FUNCALL || node->lhs->kind != ND_VAR ||
      !node->lhs->var->is_function || node->lhs->var->is_definition)
    return false;
  char *name = node->lhs->var->name;
  Node *a = node->args;
  if (!a)
    return false;
  if (!strcmp(name, "chr"))
    return a->next && !a->next->next && stack_free_scalar(a) &&
           stack_free_buffer(a->next);
  if (!strcmp(name, "in") || !strcmp(name, "out"))
    return a->next && !a->next->next && stack_free_buffer(a) &&
           stack_free_scalar(a->next) && integer_operand(a->next)->kind == ND_NUM;
  if (!strcmp(name, "num"))
    return !a->next && stack_free_buffer(a);
  return false;
}

static bool stack_free_leaf_body(Node *node) {
  if (node->kind == ND_BLOCK) {
    for (Node *n = node->body; n; n = n->next)
      if (!stack_free_leaf_body(n))
        return false;
    return true;
  }
  if (node->kind == ND_RETURN)
    return !node->lhs || stack_free_scalar(node->lhs);
  if (node->kind == ND_EXPR_STMT)
    return node->lhs->kind == ND_NULL_EXPR || stack_free_builtin(node->lhs);
  return false;
}

static bool register_parameter(Obj *fn) {
  if (!optimize || !fn->is_definition || !fn->params || fn->params->next ||
      fn->params->ty->kind != TY_INT || fn->params->ty->is_unsigned ||
      has_user_call(fn->body) || !stack_free_leaf_body(fn->body) ||
      function_address_taken(fn))
    return false;
  for (Obj *v = fn->locals; v; v = v->next)
    if (v != fn->params && v != fn->alloca_bottom)
      return false;
  return true;
}

static void function(Obj *fn) {
  current_function = fn;
  check_type(fn->ty->return_ty, fn->tok);
  if (fn->ty->is_variadic)
    error_tok(fn->tok, "variadic functions are not supported");
  void_return = fn->ty->return_ty->kind == TY_VOID;
  static_frame = direct_main && !strcmp(fn->name, "main");
  bool leaf = optimize && !static_frame && !has_user_call(fn->body);
  int local_words = 0;
  for (Obj *v = fn->locals; v; v = v->next)
    if (v != fn->alloca_bottom)
      local_words += (v->ty->size + 4) / 5;
  bool static_leaf = leaf && local_words > 0 && local_words <= 4;
  int words = 0, nparams = 0;
  for (Obj *v = fn->locals; v; v = v->next) {
    v->mix_dead_unroll_index = false;
    if (v == fn->alloca_bottom)
      continue;
    check_type(v->ty, v->tok ? v->tok : fn->tok);
    v->mix_static_local = static_frame || static_leaf;
    if (v->mix_static_local) {
      v->offset = label();
      static_local_words += (v->ty->size + 4) / 5;
      name_object(v);
      continue;
    }
    if (direct_integer_parameter(fn, v))
      continue;
    int size = (v->ty->size + 4) / 5;
    v->offset = -words - size;
    words += size;
  }
  for (Obj *p = fn->params; p; p = p->next)
    nparams += p->ty->kind == TY_LONG ? 2 : 1;
  if ((static_frame && local_words > 3990) || words > 3990 || nparams > 3990)
    error_tok(fn->tok, "function frame is too large for MIX");
  int param_word = 0;
  for (Obj *p = fn->params; p; p = p->next) {
    if (direct_integer_parameter(fn, p))
      p->offset = nparams + !leaf - param_word;
    param_word += p->ty->kind == TY_LONG ? 2 : 1;
  }
  frameless_parameters = leaf && !static_leaf && !words && nparams &&
                         stack_free_leaf_body(fn->body);
  return_label = label();
  last_source_line = NULL;
  source_comment_through(fn->tok, fn->body->block_open);
  if (static_frame) {
    fprintf(code, "START   EQU *\n");
    if (main_referenced)
      fprintf(code, "%s     EQU *\n", object_label(fn));
    block_contents(fn->body);
    Node *last = fn->body->body;
    while (last && last->next)
      last = last->next;
    if (!last || last->kind != ND_RETURN) {
      emit("        ENTA 0");
      emit("        HLT");
    }
    block_end_comment(fn->body, fn->name);
    static_frame = false;
    return;
  }
  if (leaf) {
    emit("%s     STJ TMPA", object_label(fn));
    emit("        LD2 TMPA(0:2)");
    if (static_leaf) {
      int i = 0;
      for (Obj *p = fn->params; p; p = p->next) {
        if (!register_parameter(fn))
          emit("        LDA %d,6", nparams - i);
        if (byte_type(p->ty)) {
          emit("        STZ %s", object_operand(p, p->tok, 0));
          emit("        STA %s(1:1)", object_operand(p, p->tok, 0));
        } else {
          emit("        STA %s", object_operand(p, p->tok, 0));
          if (p->ty->kind == TY_LONG) {
            emit("        LDA %d,6", nparams - i - 1);
            emit("        STA %s", object_operand(p, p->tok, 1));
          }
        }
        i += p->ty->kind == TY_LONG ? 2 : 1;
      }
      block_contents(fn->body);
      if (!void_return && !terminates(fn->body))
        emit("        ENTA 0");
      emit("L%d     JSJ 0,2", return_label);
      block_end_comment(fn->body, fn->name);
      return;
    }
    if (!words && (!nparams || frameless_parameters)) {
      block_contents(fn->body);
      if (!optimize || (!void_return && !terminates(fn->body)))
        emit("        ENTA 0");
      emit("L%d     JSJ 0,2", return_label);
      block_end_comment(fn->body, fn->name);
      frameless_parameters = false;
      return;
    }
  } else {
    emit("%s     STZ 0,6", object_label(fn));
  }
  if (!leaf) {
    emit("        STJ 0,6");
    emit("        DEC6 1");
  }
  emit("        ST5 0,6");
  emit("        ENT5 0,6");
  emit("        DEC6 %d", words + 1);
  int i = 0;
  for (Obj *p = fn->params; p; p = p->next) {
    if (direct_integer_parameter(fn, p)) {
      i++;
      continue;
    }
    emit("        LDA %d,5", nparams + !leaf - i);
    if (byte_type(p->ty)) {
      emit("        STZ %d,5", p->offset);
      emit("        STA %d,5(1:1)", p->offset);
    } else if (p->ty->kind == TY_LONG) {
      emit("        STA %d,5", p->offset);
      emit("        LDA %d,5", nparams + !leaf - i - 1);
      emit("        STA %d,5", p->offset + 1);
    } else {
      emit("        STA %d,5", p->offset);
    }
    i += p->ty->kind == TY_LONG ? 2 : 1;
  }
  block_contents(fn->body);
  if (!optimize || (!void_return && !terminates(fn->body)))
    emit("        ENTA 0");
  emit("L%d     ENT6 0,5", return_label);
  if (!leaf)
    emit("        LD1 1,5(0:2)");
  emit("        LD5 0,5");
  if (!leaf)
    emit("        INC6 1");
  emit("        JSJ 0,%d", leaf ? 2 : 1);
  block_end_comment(fn->body, fn->name);
}

// Index registers hold a sign and two bytes, so an integer can live in one
// only if its value is known to stay small. These checks accept a local
// int whose only writes are small constants and loop increments that the
// loop condition bounds by a small constant.
#define SMALL_LIMIT 4000

static bool small_literal(Node *node) {
  long value;
  return integer_literal(node, &value) && value >= -SMALL_LIMIT && value <= SMALL_LIMIT;
}

static bool has_jump_labels(Node *node) {
  if (!node)
    return false;
  if (node->kind == ND_LABEL || node->kind == ND_CASE)
    return true;
  return has_jump_labels(node->next) || has_jump_labels(node->lhs) ||
         has_jump_labels(node->rhs) || has_jump_labels(node->cond) ||
         has_jump_labels(node->then) || has_jump_labels(node->els) ||
         has_jump_labels(node->init) || has_jump_labels(node->inc) ||
         has_jump_labels(node->body);
}

// Recognizes a loop increment that adds a constant to v.
static bool loop_step(Node *inc, Obj *v, long *step) {
  add_type(inc);
  Node *node = integer_operand(inc);
  if (node->kind == ND_ADD) {
    Node *back = node->rhs;
    while (back->kind == ND_CAST)
      back = back->lhs;
    if (back->kind == ND_NUM && (back->val == 1 || back->val == -1))
      node = integer_operand(node->lhs);
  }
  Node *target;
  if (constant_compound_parts(node, &target, step))
    return target->kind == ND_VAR && target->var == v;
  if (node->kind == ND_ASSIGN && node->lhs->kind == ND_VAR && node->lhs->var == v) {
    Node *sum = integer_operand(node->rhs);
    Node *base = (sum->kind == ND_ADD || sum->kind == ND_SUB) ? integer_operand(sum->lhs) : NULL;
    if (base && base->kind == ND_VAR && base->var == v && integer_literal(sum->rhs, step)) {
      if (sum->kind == ND_SUB)
        *step = -*step;
      return true;
    }
  }
  return false;
}

// Whether the loop condition stops v before it passes a small constant.
static bool loop_bound(Node *cond, Obj *v, long step) {
  if (!cond)
    return false;
  add_type(cond);
  if (cond->kind != ND_LT && cond->kind != ND_LE)
    return false;
  Node *lhs = integer_operand(cond->lhs), *rhs = integer_operand(cond->rhs);
  if (lhs->ty->kind != TY_INT || lhs->ty->is_unsigned ||
      rhs->ty->kind != TY_INT || rhs->ty->is_unsigned)
    return false;
  if (step > 0)
    return lhs->kind == ND_VAR && lhs->var == v && small_literal(rhs);
  return rhs->kind == ND_VAR && rhs->var == v && small_literal(lhs);
}

static bool small_writes(Node *node, Obj *v) {
  if (!node)
    return true;
  if (node->kind == ND_FOR) {
    long step;
    bool bounded = node->inc && loop_step(node->inc, v, &step) && step != 0 &&
                   step >= -64 && step <= 64 && loop_bound(node->cond, v, step) &&
                   !has_jump_labels(node->then);
    return small_writes(node->init, v) && small_writes(node->cond, v) &&
           (bounded || small_writes(node->inc, v)) && small_writes(node->then, v) &&
           small_writes(node->next, v);
  }
  if (node->kind == ND_ADDR && node->lhs->kind == ND_VAR && node->lhs->var == v)
    return false;
  if (node->kind == ND_ASSIGN && node->lhs->kind == ND_VAR && node->lhs->var == v &&
      !small_literal(node->rhs))
    return false;
  return small_writes(node->next, v) && small_writes(node->lhs, v) &&
         small_writes(node->rhs, v) && small_writes(node->cond, v) &&
         small_writes(node->then, v) && small_writes(node->els, v) &&
         small_writes(node->init, v) && small_writes(node->inc, v) &&
         small_writes(node->body, v) && small_writes(node->args, v);
}

static bool is_parameter(Obj *fn, Obj *v) {
  for (Obj *p = fn->params; p; p = p->next)
    if (p == v)
      return true;
  return false;
}

// Operands of the locals of fn that may be kept in an index register.
static void register_candidates(Obj *fn, MixFunction *out) {
  out->ncandidates = 0;
  out->candidates = NULL;
  int cap = 0;
  for (Obj *v = fn->locals; v; v = v->next) {
    if (v == fn->alloca_bottom)
      continue;
    bool pointer = v->ty->kind == TY_PTR && word_value(v->ty);
    bool small = v->ty->kind == TY_INT && !v->ty->is_unsigned &&
                 !is_parameter(fn, v) && small_writes(fn->body, v);
    if (!pointer && !small)
      continue;
    char *operand;
    if (v->mix_static_local)
      operand = object_label(v);
    else if (!is_parameter(fn, v) && v->offset < 0)
      operand = format("%d,5", v->offset);
    else
      continue;
    if (out->ncandidates == cap) {
      cap = cap ? cap * 2 : 8;
      out->candidates = realloc(out->candidates, sizeof(char *) * cap);
    }
    out->candidates[out->ncandidates++] = operand;
  }
}

static void format_helpers(void) {
  if (!need_print_word && !need_print_number)
    return;

  emit("PPUT    STJ PPRET");
  emit("        STA PCHAR");
  emit("        ENTX 0,3");
  emit("        ENTA 0");
  emit("        DIV %s", constant(5));
  emit("        STA TMPA");
  emit("        LD1 TMPA");
  emit("        SLAX 5");
  emit("        INCA 1");
  emit("        MUL %s", constant(9));
  emit("        STX PBYTE(4:4)");
  emit("        LDA PCHAR");
  emit("PBYTE   STA PBUF,1(1:1)");
  emit("        INC3 1");
  emit("        LD1 PPRET(0:2)");
  emit("        JSJ 0,1");

  if (need_print_word) {
    int loop = label();
    emit("PWORD   STJ PWRET");
    emit("        STA PWVAL");
    emit("L%d     LDA PWVAL(1:1)", loop);
    emit("        JMP PPUT");
    emit("        LDA PWVAL");
    emit("        SLA 1");
    emit("        STA PWVAL");
    emit("        DEC4 1");
    emit("        J4NZ L%d", loop);
    emit("        LD1 PWRET(0:2)");
    emit("        JSJ 0,1");
  }
  if (need_print_number) {
    int positive = label(), loop = label();
    emit("PNUM    STJ PNRET");
    emit("        STA PNVAL");
    emit("        JANN L%d", positive);
    emit("        ENTA %d", format_character('-', NULL));
    emit("        JMP PPUT");
    emit("L%d     LDA PNVAL", positive);
    emit("        CHAR");
    emit("        STA PNHIGH");
    emit("        STX PNLOW");
    emit("        ENT4 10");
    emit("L%d     LDA PNHIGH(1:1)", loop);
    emit("        JMP PPUT");
    emit("        LDA PNHIGH");
    emit("        LDX PNLOW");
    emit("        SLAX 1");
    emit("        STA PNHIGH");
    emit("        STX PNLOW");
    emit("        DEC4 1");
    emit("        J4NZ L%d", loop);
    emit("        LD1 PNRET(0:2)");
    emit("        JSJ 0,1");
  }
}

static void scan_helpers(void) {
  if (!need_scan_get)
    return;
  emit("SGET    STJ SGRET");
  emit("        ENTX 0,3");
  emit("        ENTA 0");
  emit("        DIV %s", constant(5));
  emit("        STA TMPA");
  emit("        LD1 TMPA");
  emit("        SLAX 5");
  emit("        INCA 1");
  emit("        MUL %s", constant(9));
  emit("        STX SBYTE(4:4)");
  emit("SBYTE   LDA PBUF,1(1:1)");
  emit("        LD1 SGRET(0:2)");
  emit("        JSJ 0,1");

  if (need_scan_number) {
    int skip = label(), space = label(), minus = label(), first = label();
    int loop = label(), finish = label(), positive = label(), done = label();
    int failure = label();
    emit("SNUM    STJ SNRET");
    emit("        STZ SSIGN");
    emit("        STZ SVAL");
    emit("L%d     CMP3 %s", skip, constant(70));
    emit("        JGE L%d", failure);
    emit("        JMP SGET");
    emit("        JAZ L%d", space);
    emit("        CMPA %s", constant(format_character('-', NULL)));
    emit("        JE L%d", minus);
    emit("        CMPA %s", constant(format_character('+', NULL)));
    emit("        JNE L%d", first);
    emit("        INC3 1");
    emit("        JMP L%d", first);
    emit("L%d     INC3 1", space);
    emit("        JMP L%d", skip);
    emit("L%d     ENTA 1", minus);
    emit("        STA SSIGN");
    emit("        INC3 1");
    emit("L%d     CMP3 %s", first, constant(70));
    emit("        JGE L%d", failure);
    emit("        JMP SGET");
    emit("        CMPA %s", constant(format_character('0', NULL)));
    emit("        JL L%d", failure);
    emit("        CMPA %s", constant(format_character('9', NULL)));
    emit("        JG L%d", failure);
    emit("L%d     SUB %s", loop, constant(format_character('0', NULL)));
    emit("        STA SDIG");
    emit("        LDA SVAL");
    emit("        MUL %s", constant(10));
    emit("        JANZ FAIL");
    emit("        STX SVAL");
    emit("        LDA SVAL");
    emit("        ADD SDIG");
    emit("        JOV FAIL");
    emit("        STA SVAL");
    emit("        INC3 1");
    emit("        CMP3 %s", constant(70));
    emit("        JGE L%d", finish);
    emit("        JMP SGET");
    emit("        CMPA %s", constant(format_character('0', NULL)));
    emit("        JL L%d", finish);
    emit("        CMPA %s", constant(format_character('9', NULL)));
    emit("        JLE L%d", loop);
    emit("L%d     LDA SSIGN", finish);
    emit("        JAZ L%d", positive);
    emit("        LDAN SVAL");
    emit("        JMP L%d", done);
    emit("L%d     LDA SVAL", positive);
    emit("L%d     ENT4 1", done);
    emit("        LD1 SNRET(0:2)");
    emit("        JSJ 0,1");
    emit("L%d     ENT4 0", failure);
    emit("        LD1 SNRET(0:2)");
    emit("        JSJ 0,1");
  }
}

static bool used_static_local(Obj *var, char *body) {
  return !optimize || (var->name[0] && !var->mix_dead_unroll_index) ||
         uses_symbol(body, object_label(var));
}

static void reset_codegen(void) {
  code = NULL;
  constants = NULL;
  object_labels = NULL;
  format_data = NULL;
  next_id = return_label = code_words = static_local_words = 0;
  program = NULL;
  current_function = NULL;
  labels = (HashMap){0};
  optimize = static_frame = main_uses_stack = main_referenced = false;
  direct_main = frameless_parameters = void_return = false;
  unroll_index = NULL;
  reused_char = NULL;
  unroll_value = 0;
  allow_unroll = did_unroll = false;
  last_source_line = source_position = NULL;
  source_file = NULL;
  source_line_number = 0;
  need_fail = need_tmpa = need_tmpv = need_tmpr = need_tmpw = need_tmpi = false;
  need_format_buffer = need_print_word = need_print_number = false;
  need_scan_get = need_scan_number = need_scan_count = false;
  free(last_store);
  last_store = NULL;
  pending_labels = (StringArray){0};
}

static void mix_codegen_pass(Obj *prog, FILE *out, bool enable_optimization,
                             bool enable_unroll) {
  program = prog;
  optimize = enable_optimization;
  allow_unroll = enable_unroll;
  Obj *main_fn = NULL;
  for (Obj *v = program; v; v = v->next) {
    v->offset = label();
    if (v->is_function && v->is_definition && !strcmp(v->name, "main"))
      main_fn = v;
    if (v->is_definition && (v->is_function || v->ty->kind == TY_ARRAY))
      name_object(v);
  }
  if (!main_fn || main_fn->params)
    error("MIX program requires main(void)");
  for (Obj *fn = program; fn; fn = fn->next)
    if (fn->is_function && fn->is_definition && fn->is_live &&
        has_call(fn->body, main_fn))
      main_referenced = true;
  direct_main = optimize && (!has_user_call(main_fn->body) || !main_referenced);

  char *body = NULL;
  size_t len = 0;
  code = open_memstream(&body, &len);
  if (!code)
    error("open_memstream: %s", strerror(errno));
  long starts[4000];
  MixFunction mix_functions[4000] = {0};
  int functions = 0;
  for (Obj *fn = program; fn; fn = fn->next)
    if (fn->is_function && fn->is_definition && fn->is_live) {
      if (functions == sizeof(starts) / sizeof(*starts) - 1)
        error("too many functions for MIX");
      fflush(code);
      starts[functions] = ftell(code);
      bool direct = direct_main && !strcmp(fn->name, "main");
      function(fn);
      MixFunction *mf = &mix_functions[functions++];
      mf->entry = direct ? "START" : object_label(fn);
      mf->keeps_i5 = direct;
      if (optimize)
        register_candidates(fn, mf);
    }
  fflush(code);
  starts[functions] = ftell(code);
  format_helpers();
  scan_helpers();
  if (!optimize || need_fail) {
    emit("FAIL    OUT MESSAGE(19)");
    emit("        ENTA 1");
    emit("        HLT");
  }
  if (fclose(code))
    error("closing code buffer: %s", strerror(errno));
  if (optimize) {
    char *optimized = NULL;
    size_t optimized_len = 0;
    FILE *stream = open_memstream(&optimized, &optimized_len);
    if (!stream)
      error("open_memstream: %s", strerror(errno));
    for (int i = 0; i < functions; i++)
      mix_functions[i].text = strndup(body + starts[i], starts[i + 1] - starts[i]);
    mix_optimize_program(mix_functions, functions);
    for (int i = 0; i < functions; i++) {
      fputs(mix_functions[i].text, stream);
      free(mix_functions[i].text);
    }
    fputs(body + starts[functions], stream);
    if (fclose(stream))
      error("closing code buffer: %s", strerror(errno));
    free(body);
    body = optimized;
    len = optimized_len;
    code_words = mix_count_words(body);
    need_tmpi = uses_symbol(body, "TMPI");
  }

  for (Obj *fn = program; fn; fn = fn->next)
    if (fn->is_function && fn->is_definition && fn->is_live)
      for (Obj *v = fn->locals; v; v = v->next)
        if (v->mix_static_local && !used_static_local(v, body))
          static_local_words -= (v->ty->size + 4) / 5;

  bool needs_startup = !direct_main || main_uses_stack;
  int startup_words = needs_startup ? (direct_main ? 2 : 4) : 0;
  int image_words = code_words + startup_words + static_local_words +
                    (!optimize || need_tmpa) + (!optimize || need_tmpv) +
                    (!optimize || need_tmpr) + need_tmpw + need_tmpi +
                    14 * need_format_buffer +
                    2 * (need_print_word || need_print_number) +
                    2 * need_print_word + 4 * need_print_number +
                    need_scan_get + 4 * need_scan_number + need_scan_count +
                    14 * (!optimize || need_fail);
  for (Constant *c = constants; c; c = c->next)
    image_words++;
  for (FormatData *data = format_data; data; data = data->next)
    image_words += 14;
  for (Obj *v = program; v; v = v->next) {
    if (v->is_function || !v->is_definition || v->init_data)
      continue;
    check_type(v->ty, v->tok);
    int words = (v->ty->size + 4) / 5;
    if (words < 1 || words > 3990)
      error_tok(v->tok, "global object is too large for MIX");
    image_words += words;
  }
  if (image_words >= 3999 && did_unroll) {
    free(body);
    reset_codegen();
    mix_codegen_pass(prog, out, enable_optimization, false);
    return;
  }
  if (image_words >= 3999)
    error("program and static data do not fit in MIX memory");

  // Leave the entire region below the image available for the downward stack.
  int image_start = 4000 - image_words;
  fprintf(out, "        ORIG %d\n", image_start);
  if (!optimize || need_tmpa)
    fprintf(out, "TMPA    CON 0\n");
  if (!optimize || need_tmpv)
    fprintf(out, "TMPV    CON 0\n");
  if (!optimize || need_tmpr)
    fprintf(out, "TMPR    CON 0\n");
  if (need_tmpw)
    fprintf(out, "TMPW    CON 0\n");
  if (need_tmpi)
    fprintf(out, "TMPI    CON 0\n");
  if (need_format_buffer)
    fprintf(out, "PBUF    ORIG *+14\n");
  if (need_print_word || need_print_number)
    fprintf(out, "PCHAR   CON 0\nPPRET   CON 0\n");
  if (need_print_word)
    fprintf(out, "PWRET   CON 0\nPWVAL   CON 0\n");
  if (need_print_number)
    fprintf(out, "PNRET   CON 0\nPNVAL   CON 0\nPNHIGH  CON 0\nPNLOW   CON 0\n");
  if (need_scan_get)
    fprintf(out, "SGRET   CON 0\n");
  if (need_scan_number)
    fprintf(out, "SNRET   CON 0\nSVAL    CON 0\nSDIG    CON 0\nSSIGN   CON 0\n");
  if (need_scan_count)
    fprintf(out, "SCOUNT  CON 0\n");
  if (!optimize || need_fail) {
    fprintf(out, "MESSAGE ALF MIX E\n        ALF RROR \n");
    fprintf(out, "        ORIG *+12\n");
  }
  for (Constant *c = constants; c; c = c->next)
    fprintf(out, "%s      CON %ld\n", c->name, c->value);
  for (FormatData *data = format_data; data; data = data->next) {
    if (!data->words)
      fprintf(out, "S%d      ORIG *+14\n", data->id);
    else {
      fprintf(out, "S%d      CON %ld\n", data->id, data->values[0]);
      for (int i = 1; i < data->words; i++)
        fprintf(out, "        CON %ld\n", data->values[i]);
      if (data->words < 14)
        fprintf(out, "        ORIG *+%d\n", 14 - data->words);
    }
  }
  last_source_line = NULL;
  for (Obj *v = program; v; v = v->next) {
    if (v->is_function || !v->is_definition || v->init_data)
      continue;
    int words = (v->ty->size + 4) / 5;
    if (v->tok)
      variable_comment(out, v);
    fprintf(out, "%s      ORIG *+%d\n", object_label(v), words);
  }
  for (Obj *fn = program; fn; fn = fn->next)
    if (fn->is_function && fn->is_definition)
      for (Obj *v = fn->locals; v; v = v->next)
        if (v->mix_static_local && used_static_local(v, body)) {
          if (v->tok)
            variable_comment(out, v);
          fprintf(out, "%s      ORIG *+%d\n", object_label(v), (v->ty->size + 4) / 5);
        }
  fprintf(out, "* BEGIN PROGRAM CODE\n");
  if (needs_startup) {
    fprintf(out, "%s   ENT6 %d\n", direct_main ? "BOOT" : "START", image_start - 1);
    if (!direct_main)
      fprintf(out, "        ENT5 0\n");
    if (direct_main)
      fprintf(out, "        JMP START\n");
    else
      fprintf(out, "        JMP %s\n", object_label(main_fn));
    if (!direct_main)
      fprintf(out, "        HLT\n");
  }
  if (fwrite(body, 1, len, out) != len)
    error("writing MIXAL output failed");
  fprintf(out, "        END %s\n", needs_startup && direct_main ? "BOOT" : "START");
  free(body);
}

void mix_codegen(Obj *prog, FILE *out, int optimization_level) {
  mix_codegen_pass(prog, out, optimization_level >= 1, optimization_level >= 2);
}
