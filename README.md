# c89

A strict C89 (ANSI X3.159-1989, ISO 9899:1990) compiler, assembler, linker and
standard library for x86-64 Linux, written in C89 and a little assembly. It
compiles itself.

    make -j4              # build/c89 and build/lib/libc89.a
    make -j4 bootstrap    # rebuild both with themselves and compare
    make check            # run the test suite (needs gcc, GNU as and python3)
    build/c89 -o hello hello.c

Programs are static binaries using the project's own library. `c89` does all
the work in one process and runs no other program.

The very first build needs some C89 compiler, gcc by default. Any earlier
build of c89 will do: `make HOSTCC=/path/to/c89 HOSTCFLAGS=-w`.

`c89 -glibc` links with the system's C library instead, using the system's
`ld`, for programs that use other system libraries, or to compare the two. Its
headers are ours in either case.

## Layout

| File | Job |
|---|---|
| `src/main.c` | command line |
| `src/util.c` | memory, interned names, diagnostics |
| `src/lex.c` | trigraphs, line splicing, tokens, literals |
| `src/pp.c` | directives and macro expansion (Prosser's algorithm) |
| `src/type.c` | types, compatibility, composite types |
| `src/expr.c` | expressions: parsing, checking, constant folding |
| `src/parse.c` | scopes, declarations, initializers, statements |
| `src/ir.c` | turns the tree of a function into intermediate code, inlines small functions |
| `src/opt.c` | the optimizer: static single assignment form, value numbering, loop-invariant code |
| `src/x86.c` | instruction selection, register allocation, output |
| `src/gen.c` | System V ABI, data, and a simple stack-machine code generator |
| `src/as.c` | assembler: AT&T syntax in, ELF object out |
| `src/ld.c` | static linker for objects and archives |
| `src/include/` | the C89 standard headers |
| `src/lib/` | the standard library and program startup |
| `src/ar.c` | `c89-ar`, which makes the library archive |

The parser produces fully typed trees with every conversion explicit.
Each function is then translated to intermediate code, optimized, and given
registers by graph coloring. Lua, zlib and bzip2 run within about 20%
of their speed with `gcc -O1`. `-O0` selects the simple code generator in `src/gen.c` instead. That
one is also used for functions that call `setjmp`, so that their variables stay
in memory, and for functions too large for the optimizer.

The assembler knows the instructions that the compiler and library use and
their close relatives, not all of x86-64. It chooses the same encodings as GNU
`as`, and `tests/tools.sh` compares the two byte for byte.

The linker makes static executables only. Libraries may appear anywhere on the
command line. It has no thread-local storage, linker scripts, debugging
information, C++ support or removal of unused sections.

## Strictness

Constraint violations are errors, not warnings, and later or GNU features are
rejected: `//` comments, mixed declarations, `long long`, and so on. Initializer
lists for automatic arrays and structs must be constant, as C89 requires.
The headers declare the C89 library and nothing else.

Accepted without a diagnostic, because the behavior is merely undefined: empty
macro arguments.

## Implementation-defined choices

`char` is signed; `int` is 32 bits, `long` and pointers 64; `long double` is
x87 extended; `wchar_t` is `int`; every enumeration type is `int`; plain `int`
bit-fields are signed and laid out as gcc does; `>>` of a negative value is
arithmetic. `main` returns 0 if it falls off the end.

In the library: only the "C" locale exists, and a multibyte character is one
byte. `strtod` and `scanf` accept decimal numbers only, with no hexadecimal,
infinity or NaN. Number conversions are correctly rounded in both directions.
Local time follows `TZ`, else `/etc/localtime`, else UTC. A `signal` handler
stays installed after it runs.

Objects compiled by gcc can be linked in if they stick to C89 functions and
are built with `-fno-stack-protector -U_FORTIFY_SOURCE`.

## History

This repository is pushed as a single commit, which each push replaces, so it
has no history. If you have a clone, get a new version with `git fetch` and
`git reset --hard origin/master`, which discards local changes.

Last push: 2026-12-23 23:12:35 UTC

## License

Everything in this repository, code and documentation, is under the
[BSD Zero Clause License](LICENSE) (0BSD): do what you like with it, with no
conditions, not even credit. That includes the standard library that is linked
into your programs.
