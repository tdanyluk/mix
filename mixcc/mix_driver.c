#include "chibicc.h"

StringArray include_paths;
bool opt_fcommon = true;
bool opt_fpic;
char *base_file;

int align_to(int n, int align) {
  return (n + align - 1) / align * align;
}

bool file_exists(char *path) {
  struct stat st;
  return stat(path, &st) == 0;
}

void mix_codegen(Obj *prog, FILE *out, int optimization_level);

static void check_tokens(Token *tok) {
  for (; tok->kind != TK_EOF; tok = tok->next) {
    char *unsupported[] = {
      "short", "signed", "float", "double", "enum",
      "struct", "union", "_Atomic", "_Complex", "_Thread_local",
    };
    for (int i = 0; i < sizeof(unsupported) / sizeof(*unsupported); i++)
      if (equal(tok, unsupported[i]))
        error_tok(tok, "type is not supported by the MIX target");
    if (equal(tok, "long")) {
      if (!equal(tok->next, "long"))
        error_tok(tok, "only long long is supported on MIX");
      tok = tok->next;
      continue;
    }
    if (tok->kind == TK_NUM &&
        ((tok->ty->kind != TY_INT && tok->ty->kind != TY_LONG) ||
         (tok->ty->is_unsigned &&
          (tok->ty->kind != TY_INT || tok->val > 1073741823LL)) ||
         tok->val < 0 ||
         tok->val > 1152921504606846975LL))
      error_tok(tok, "numeric literal is not supported by the MIX target");
  }
}

int main(int argc, char **argv) {
  int optimization_level = 0;
  if (argc == 3 && !strcmp(argv[1], "-O1"))
    optimization_level = 1;
  else if (argc == 3 && !strcmp(argv[1], "-O2"))
    optimization_level = 2;
  if ((!optimization_level && argc != 2) || (argc == 2 && argv[1][0] == '-'))
    error("usage: mixcc [-O1|-O2] source.c > program.mixal");

  base_file = argv[optimization_level ? 2 : 1];
  init_macros();
  char *host_macros[] = {
    "_LP64", "__ELF__", "__LP64__", "__SIZEOF_DOUBLE__", "__SIZEOF_FLOAT__",
    "__SIZEOF_LONG_DOUBLE__", "__SIZEOF_LONG_LONG__", "__SIZEOF_LONG__",
    "__SIZEOF_PTRDIFF_T__", "__SIZEOF_SHORT__", "__SIZEOF_SIZE_T__",
    "__SIZE_TYPE__", "__STDC__", "__STDC_VERSION__", "__STDC_UTF_16__",
    "__STDC_UTF_32__", "__amd64", "__amd64__", "__gnu_linux__",
    "__linux", "__linux__", "__unix", "__unix__", "__x86_64",
    "__x86_64__", "linux", "unix",
  };
  for (int i = 0; i < sizeof(host_macros) / sizeof(*host_macros); i++)
    undef_macro(host_macros[i]);
  undef_macro("__SIZEOF_INT__");
  undef_macro("__SIZEOF_POINTER__");
  undef_macro("__STDC_HOSTED__");
  define_macro("__SIZEOF_INT__", "5");
  define_macro("__SIZEOF_LONG_LONG__", "10");
  define_macro("__SIZEOF_POINTER__", "5");
  define_macro("__SIZEOF_SIZE_T__", "5");
  define_macro("__SIZE_TYPE__", "unsigned int");
  define_macro("__CHAR_BIT__", "6");
  define_macro("__MIXCC__", "1");
  define_macro("__MIX__", "1");
  define_macro("__STDC_HOSTED__", "0");
  strarray_push(&include_paths, format("%s/mix-include", dirname(strdup(argv[0]))));
  Token *tok = tokenize_file(base_file);
  if (!tok)
    error("%s: %s", base_file, strerror(errno));
  tok = preprocess(tok);
  check_tokens(tok);
  Obj *prog = parse(tok);

  char *buf = NULL;
  size_t len = 0;
  FILE *out = open_memstream(&buf, &len);
  if (!out)
    error("open_memstream: %s", strerror(errno));
  mix_codegen(prog, out, optimization_level);
  if (fclose(out))
    error("closing output buffer: %s", strerror(errno));
  if (fwrite(buf, 1, len, stdout) != len || fflush(stdout))
    error("writing output: %s", strerror(errno));
  free(buf);
  return 0;
}
