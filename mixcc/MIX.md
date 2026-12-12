# MIX cross-compiler

This is a basic MIXAL target for chibicc, based on upstream revision
`90d1f7f199cc55b13c7fdb5839d1409806633fdb`. The compiler runs on the
host; generated programs run on the MIX emulator in the parent directory.
The upstream MIT license is in [LICENSE](LICENSE).

```sh
make mixcc
./mixcc test-mix/example.c > test-mix/example.mixal
../mix test-mix/example.mixal
make test-mix
```

To compile and run any supported C program with `-O1`, use:

```sh
./run.sh examples/euler-1.c
```

The script builds the compiler and emulator if needed, passes standard input to
the program, and saves the generated MIXAL as `mix-build/<source-name>.mixal`.
Source paths are relative to the caller's current directory.

The `mixcc` driver takes one C source file and writes MIXAL to standard
output. Pass `-O1` before the source file to enable conservative optimizations,
or `-O2` to include loop unrolling. The runner above uses `-O1`; to use `-O2`:

```sh
make mixcc mix-build/mix
./mixcc -O2 examples/euler-1.c > mix-build/euler-1.mixal
mix-build/mix mix-build/euler-1.mixal
```

The MIX backend folds selected constant pointer offsets. The emitted MIXAL includes
function and braced block boundaries, `else` clauses, and numbered C source
lines as comments. Block endings use the line number of the closing brace.
Static data comments show each variable's resolved type and name without its
initializer or surrounding statement.
Each function's private and block-scope static storage appears immediately
before its generated code; file-scope objects remain in the global data area.
`#include <mix.h>`
provides the MIX builtins. Constant labels reflect their value when it fits in
a ten-character MIXAL symbol; larger values use generated labels. Functions,
global arrays, and statically allocated locals use uppercase C names where
possible. Underscores are removed and names are shortened to ten characters;
unsupported or conflicting symbols use generated names. The device argument to
`in` and `out` must be a compile-time constant between 16 and 19; buffer sizes
and alignment are specified in [mix.h](mix-include/mix.h). `chr` performs MIX's `CHAR`
operation, storing the ten decimal digits of the magnitude in two words.
`num` converts two words back to an integer, using the first word's sign
and each byte modulo 10; overflow prints `MIX ERROR` and halts.

For terminal input (device 19), the bundled emulator splits lines longer than
70 characters into consecutive blocks; the final short block is padded with
spaces. It supplies one space-filled block at end of input, whether or not
the last line ends in a newline. Reading again after that block reports an
error. This is an emulator convention, not a standard MIX EOF indicator: `in`
cannot distinguish EOF from an actual blank line.

`<stdio.h>` provides terminal-only `getchar`, `ungetc`, `fgets`, `scanf`,
`putchar`, `fputs`, and `printf`. Input calls share one buffer and a single
pushback slot. `ungetc` accepts only `stdin`, and `EOF` is -1. `fgets` accepts
only `stdin`, returns at most `count - 1` characters and appends `'\0'`.
A count of 1 returns an empty string without reading input; a nonpositive
count returns `NULL` without changing the buffer.
Blank or space-only blocks are treated as EOF; at EOF, a call that has read
no characters returns `NULL` without changing the buffer. Embedded spaces are
preserved, but trailing spaces cannot be distinguished from padding. A short
block gets a synthetic newline; full blocks are joined, so separate lines of
exactly 70 characters can be collapsed together, and a final full block has no
synthetic newline.

Output calls share a separate buffer. `fputs` accepts only `stdout`. Output is
emitted on newline, at 70 characters, or on normal return from `main` or
`exit`; a partial block receives a terminal newline and loses trailing spaces.
Fatal MIX halts do not flush. A prompt without a newline remains buffered even
when input is requested.

`printf` and `scanf` accept runtime formats containing literal characters,
`%d`, `%c`, and `%%`, without flags, widths, or other conversions. `scanf`
handles format whitespace, skips input whitespace before `%d` but not `%c`,
and returns the number of assignments or `EOF` on input failure before an
assignment. Formats given as string literals are checked at compile time for
unsupported conversions, missing arguments, and argument types. Invalid
runtime formats return `EOF` (or the number of assignments already made by
`scanf`). As in C, using the wrong number or type of arguments with a runtime
format is undefined. The functions are implemented in the header using
`<stdarg.h>` and can also be called through function pointers.

String literals use MIX characters and end in synthetic `'\0'` (63), while
`'\n'` is 62. These values are not terminal characters, and numeric zero is a
space, not a string terminator. `%` is an alias for `[` in character and string
literals, as requested: `%%` outputs `[` on the MIX terminal, and a literal
`[` in a format is indistinguishable from a conversion introducer. Lowercase
letters map to uppercase. The bundled emulator also accepts `%` as `[` on
terminal input. Only spaces and newlines are treated as whitespace.

For an optimized example with `12` hardcoded, run
[square-constant.sh](square-constant.sh), which compiles and runs
[square-constant.c](examples/square-constant.c) with `-O1`.

For a complete input/output example, run [square.sh](square.sh), which builds
and runs [square.c](examples/square.c):

```sh
printf '12\n' | ./square.sh
```

The program prints `N=` as a prompt and `N**2=0000000144` as the result.
MIX's character set has neither lowercase letters nor `^`. The example parses
leading decimal digits without padding, stopping at the first non-digit. It
does not validate input or check for overflow; use values from 0 to 32767.
The emulator reads one 70-character terminal block at a time.

The first three Project Euler solutions can be built and run with
`./euler-1.sh`, `./euler-2.sh`, and `./euler-3.sh`. Their answers are
printed as ten decimal digits. The third uses a two-word `long long` because
its input exceeds a MIX integer.
`./euler-3b.sh` runs the original version using base-10000 digits instead.
The [Project Euler 7 example](examples/euler-7.c) finds the 10001st prime;
run it with `./euler-7.sh`.
The [Euler 1 helper version](examples/euler-1-helper.c) uses a `print_int`
function built from `chr` and `out`; run it with `./euler-1-helper.sh`. Like
`chr`, this helper prints the magnitude, without a minus sign.
The [io2.inc.c](examples/io2.inc.c) helpers provide signed integer input and
output; `print_int` omits leading zeroes.
The [recursive factorial example](examples/factorial.c) prints 10!; run it
with `./factorial.sh`.
The [AoC 2026 day 1 example](examples/aoc2026_1_std.c) can be compiled with
standard C or run on MIX with
`./run.sh examples/aoc2026_1_std.c < examples/aoc2026_1.in`.
The [AoC 2026 day 3b bsearch example](examples/aoc2026_3b_bsearch.c) can be
run with `./run.sh examples/aoc2026_3b_bsearch.c < examples/aoc2026_3.in`.
[euler-1-stdio.c](examples/euler-1-stdio.c) runs with `./euler-1-stdio.sh`.
The fixed-width [AoC 2026 day 3b example](examples/aoc2026_3b_std.c) runs
either with `./run.sh examples/aoc2026_3b_std.c < examples/aoc2026_3.in` or
with a standard C compiler via `./aoc2026-3b-std-native.sh < examples/aoc2026_3.in`.
Its unoptimized MIX build exceeds available memory; use `-O1` or `-O2`.

The target is a **nonstandard C subset**: a byte is six bits, `char` is
unsigned (0 through 63), and `int` has a 30-bit magnitude and a sign
(-1073741823 through 1073741823). `unsigned int` ranges from 0 to 1073741823
and arithmetic wraps modulo 1073741824. A word is five bytes; `sizeof(int)` and
`sizeof(pointer)` are 5. Every separately allocated object begins at a word
boundary. Pointers to word-sized objects (`int`, `unsigned int`, `long long`,
pointers, functions, and arrays of these) hold word addresses, so `p + 1` on an
`int *` adds 1. Pointers to `char`, `_Bool`, and `void` hold byte addresses.
Converting between the two kinds multiplies or divides the address by five;
converting a misaligned byte address to a word pointer prints `MIX ERROR`.
Conversions between pointers and integers keep the address unchanged, so the
integer value of an `int *` is a word address. `_Bool` occupies one byte, converts
scalar values to 0 or 1, and its arrays are packed like `char` arrays.
`#include <stdbool.h>` provides `bool`, `true`, and `false`.
MIX character literals use the
MIX character set (`'A'` is 1 and `'0'` is 30), not ASCII. Arithmetic overflow,
invalid pointers, and out-of-bounds accesses are not checked.
See [TYPES.md](TYPES.md) for a type-by-type reference and C standard deviations.

With `-O1`, leaf functions save their return address in index register 2.
Leaf functions with at most four words of parameters and local storage use
private static slots and do not need a stack frame. Larger leaf functions use
stack frames when necessary. Recursive and other non-leaf functions retain
the ordinary calling convention. A non-reentrant `main` can
use static local storage even when it calls other functions; stack setup is
retained when needed. One-word integer parameters can use their incoming
stack slots directly instead of being copied into a second slot.
Simple leaf functions that cannot change the stack pointer can access integer
parameters relative to it without a frame. A stack-free leaf with exactly one
integer parameter and no other locals receives its argument in the accumulator,
including eligible arithmetic and conditional return expressions. `exit` is a
builtin and does not by itself make a function non-leaf.
Void functions do not generate a zero return value when returning or falling
through.
Compound addition and subtraction by a small constant on an integer array
element with a simple index use direct indexed word access.
Scalar compound addition, subtraction, and multiplication with side-effect-free,
independent operands use direct scalar access. Other one-word scalar compound
updates preserve the old value across the right-hand expression without
computing an indirect address.
For an immediately following single-argument call, a dynamically indexed
character tested against zero is reused when the matching branch cannot fall
through and the array and index are unchanged.
Eligible scalar initializers omit the preceding zero store when the initializer
cannot observe the old value.
Negative one-word integer literals and conditional-expression branches are
lowered directly.
Discarded postfix integer updates avoid computing their old value.
Eligible small constant-step updates of pointer variables use direct byte-address arithmetic;
discarded postfix updates do not compute the old value. Pointer equality and
inequality tests against pointer variables can branch directly.
Loop conditions that are positive one-word integer literals do not generate a test.
Integer array accesses with a variable index plus an in-array constant offset
use indexed word operands; comparisons can branch directly on those operands.
Pointer arrays also use indexed word operands for reads and simple stores.
Addresses of indexed word-array elements and stores using eligible postfix
indices use direct word indexing instead of converting through byte pointers.
Unused compiler-generated static temporaries do not reserve storage.
All optimization levels remove unreferenced static functions before code
generation and omit static variables not referenced by generated instructions.
After code generation, `-O1` optimizes each function's MIXAL using register
liveness: it removes dead register loads and stores that are overwritten
before being read, reuses register contents, merges stack pointer adjustments,
and simplifies jumps. It then keeps eligible locals in index registers 1-5 for
the whole function, keeping each assignment only if it makes the function
shorter. Eligible locals are word pointers (always valid index values) and `int`
locals that are only assigned constants from -4000 through 4000 or changed by
loop increments that the loop condition bounds by such a constant. Locals that
are never live at the same time can share a register. A register is used only
if the function and everything it calls leave it alone; `rI5` is used only in
a `main` that never returns to a caller, since other code relies on it as the
frame pointer. Recursive functions and locals whose address is taken are not
eligible. The scratch word `TMPI` holds values moved into index registers.
With `-O2`, eligible two-iteration loops with constant bounds are unrolled, specializing
array accesses by their loop index. Loops with calls, indirect accesses, or
control transfers retain their normal form. If unrolling would make the
program image too large, the compiler retries without unrolling.
An unrolled loop's local index does not require storage or updates when it
cannot be referenced outside the loop.

Supported features include scalar variables, fixed-size arrays, pointers,
function calls and recursion, local initializers, integer arithmetic and
comparisons, `if`, `while`, `for`, `do`, `break`, `continue`, `goto`, and
`switch` with integer cases, fallthrough, and GNU case ranges, and
short-circuit logical expressions. `main` must take no arguments. The
unsupported constructs include floating point, `short`,
`long`, unsigned `long long`, structs, unions,
enums, variable-length arrays, bitwise operators,
and global initializers. Function pointers can reference
functions defined in the same source file, but not MIX builtins. There is no
separately linked C library or linker; called functions and global objects must be
defined in the same source file, except for the MIX builtins. References to
globals through a separate `extern` declaration are not supported.

`#include <stdlib.h>` provides standard-signature `bsearch` and `exit(int)`.
The included `<stddef.h>` subset defines `size_t` as `unsigned int` and defines
`NULL`. `exit` flushes pending stdio output and halts with its argument in the accumulator.
Returning from `main` also halts with its return
value in the accumulator; falling off the end returns zero. Other functions
return normally. The bundled emulator uses the accumulator as its process exit
status after `HLT` (on Unix, only the low eight bits are exposed). Assembly
and simulation errors return a nonzero status.

The compiler invokes the live `__mix_on_exit(void)` runtime hook on normal
termination; stdio uses this hook to flush output. Larger programs using both
formatted input and output may require `-O1` to leave enough stack space.
The MIX `<stdarg.h>` supports `va_start`, `va_arg`, `va_copy`, and `va_end`
for the target's supported scalar and pointer types.

Signed `long long` occupies two words (ten bytes) and has a 60-bit magnitude.
Its current support is limited to scalar values, assignment, addition,
subtraction, multiplication, negation, widening from `int`, `char`, or `_Bool`,
function arguments and returns, comparisons with scalar variables or integer constants, and
division or remainder by a nonzero signed `int` or positive one-word constant.
Other long-long operations and conversions back to `int` are rejected.

Generated code uses a downward-growing stack below the program and static data
in the same 4000-word memory. A negative memory access stops the bundled emulator
with an error mentioning possible stack overflow; invalid pointers can also
cause this error. The emulator exits with a nonzero status on such an error.
On other MIX implementations, out-of-range address behavior
may differ. Division by zero and unaligned word or device addresses print
`MIX ERROR` on device 19 and halt with status 1. Device buffers must be large enough:
the compiler cannot check their size through a pointer.
Zero-initialized storage is reserved with `ORIG`; this relies on the bundled
emulator initializing memory to zero and is not portable to machines that do
not do so.
