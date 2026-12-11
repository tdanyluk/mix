# MIX C types

This reference covers the `mixcc` target, not host chibicc. See
[MIX.md](MIX.md) for other compiler and runtime limitations.

## Sizes and values

- A byte is **6 bits**; a word is **5 bytes**. Sizes and alignments below are
  in bytes. Separate objects start on word boundaries.
- `_Bool` and `char` promote to `int` in integer expressions.

| Type | Size | Alignment | Values / notes |
| --- | ---: | ---: | --- |
| `_Bool` / `bool` | 1 | 1 | 0 or 1; scalar conversion normalizes to 0 or 1. |
| `char`, `unsigned char` | 1 | 1 | 0 to 63; conversion retains the low six bits. |
| `int` | 5 | 5 | -1073741823 to 1073741823; sign and 30-bit magnitude. |
| `unsigned int` | 5 | 5 | 0 to 1073741823; arithmetic wraps modulo 1073741824. |
| `long long` | 10 | 5 | -1152921504606846975 to 1152921504606846975; sign and 60-bit magnitude. |
| Pointer | 5 | 5 | Word or byte address, depending on the pointed-to type. |
| `void` | N/A | N/A | No object values; used for void returns and generic pointers. |

### `long long` limits

- Supports assignment, addition, subtraction, multiplication, negation, widening
  from `int`, `char`, or `_Bool`, function arguments and returns.
- Comparisons support scalar variables or integer constants.
- Division and remainder require a nonzero signed `int` or positive one-word
  constant divisor.
- Other operations and conversions back to `int` are rejected. Fixed-size
  arrays exist, but arbitrary array expressions are not supported in every
  operation.

## Pointers and arrays

- Fixed-size arrays are supported; `char` and `_Bool` arrays pack one element
  per byte. Variable-length arrays are unsupported.
- `char *`, `_Bool *`, and `void *` hold byte addresses.
- Pointers to word-sized types, functions, and arrays of word-sized types hold
  word addresses. For example, `int *` advances one word per element and
  `long long *` advances two.
- Conversions between byte and word pointers scale addresses by five.
  Converting a misaligned byte address to a word pointer prints `MIX ERROR`
  and halts.
- Pointer/integer conversions retain the numeric address, whose units depend on
  the pointer type. Invalid pointers and out-of-bounds accesses are not
  generally checked.
- Function pointers can reference functions defined in the same source file,
  but not MIX builtins.

## C standard deviations

- Six-bit bytes and the 60-bit-magnitude `long long` are below the standard's
  minimum widths. Plain `char` is unsigned.
- `signed` is rejected, including `signed char` and `signed int`.
- `short`, `long` (other than `long long`), unsigned `long long`, floating
  point, enums, structs, unions, atomic and complex types are unsupported.
- Bit-fields, bitwise operators, variable-length arrays, variadic functions,
  thread-local declarations, and global initializers are unsupported.
- MIX characters are not ASCII: `'A'` is 1, `'0'` is 30, and space is 0.
  MIX has no lowercase letters.
- The `fgets` subset uses synthetic `'\n'` = 62 and `'\0'` = 63; its buffers
  are not standard C strings. Numeric zero does not match that `'\0'`.
- String literals are unsupported except for the supported `printf` format.
  The included `stdio.h` is a restricted implementation, not a full library.
- `<stddef.h>` defines `size_t` as `unsigned int` and `NULL` as `((void *)0)`.
- There is no linker; called functions and global objects must be defined in
  the same source file, except for builtins. Separate `extern` declarations
  cannot be used to reference globals.
