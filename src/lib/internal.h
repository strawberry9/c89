/* internal.h - shared by the C library's own sources.
 *
 * The library uses Linux system calls only.  Names with external linkage
 * that are not in the standard are reserved ones, so that they cannot
 * collide with a program's. */
#ifndef LIB_INTERNAL_H
#define LIB_INTERNAL_H

#include <errno.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

typedef unsigned long Ulong;
typedef unsigned char Uchar;

/* ---- system calls ---- */

enum {
    SYS_READ = 0, SYS_WRITE = 1, SYS_OPEN = 2, SYS_CLOSE = 3, SYS_LSEEK = 8,
    SYS_MMAP = 9, SYS_MUNMAP = 11, SYS_BRK = 12, SYS_SIGACTION = 13,
    SYS_SIGPROCMASK = 14, SYS_IOCTL = 16, SYS_ACCESS = 21, SYS_MREMAP = 25,
    SYS_GETPID = 39, SYS_FORK = 57, SYS_EXECVE = 59, SYS_EXIT = 60,
    SYS_WAIT4 = 61, SYS_RENAME = 82, SYS_RMDIR = 84, SYS_UNLINK = 87,
    SYS_CHMOD = 90, SYS_UMASK = 95,
    SYS_GETTID = 186, SYS_CLOCK_GETTIME = 228, SYS_EXIT_GROUP = 231,
    SYS_TGKILL = 234
};

enum {
    E_INTR = 4, E_BADF = 9, E_NOMEM = 12, E_EXIST = 17, E_ISDIR = 21,
    E_INVAL = 22
};

enum {
    O_RDONLY = 0, O_WRONLY = 1, O_RDWR = 2, O_CREAT = 0100, O_EXCL = 0200,
    O_TRUNC = 01000, O_APPEND = 02000
};

long __syscall(long n, long a, long b, long c, long d, long e, long f);
long __sysret(long r);        /* sets errno and returns -1 on failure */

#define SYS0(n) __syscall(n, 0, 0, 0, 0, 0, 0)
#define SYS1(n, a) __syscall(n, (long)(a), 0, 0, 0, 0, 0)
#define SYS2(n, a, b) __syscall(n, (long)(a), (long)(b), 0, 0, 0, 0)
#define SYS3(n, a, b, c) \
    __syscall(n, (long)(a), (long)(b), (long)(c), 0, 0, 0)
#define SYS4(n, a, b, c, d) \
    __syscall(n, (long)(a), (long)(b), (long)(c), (long)(d), 0, 0)

void *__pages(size_t n);      /* fresh zeroed pages, or NULL */
extern char **__environ;

/* ---- streams ---- */

enum {
    F_READ = 1, F_WRITE = 2,  /* allowed directions */
    F_APPEND = 4,
    F_EOF = 8, F_ERR = 16,
    F_RD = 32, F_WR = 64,     /* current direction */
    F_OWNBUF = 128,           /* buffer came from malloc */
    F_STATIC = 256,           /* not from malloc */
    F_STR = 512               /* a string, for sprintf and sscanf */
};

typedef struct File {
    int fd;
    int flags;
    int mode;                 /* _IOFBF and so on, or -1 if undecided */
    int nunget;
    Uchar *buf;
    size_t size;
    Uchar *pos, *end;         /* unread data, or room for output */
    Uchar unget[8];
    Uchar tiny[8];            /* buffer of an unbuffered stream */
    struct File *next;
} File;

extern File __stdio_files[3];
extern File *__open_files;

int __flush(File *f);
int __refill(File *f);        /* next byte (consumed) or EOF */
int __getc(File *f);
void __ungetc(int c, File *f);
size_t __write_bytes(File *f, const char *s, size_t n);
File *__new_stream(int fd, int flags, File *f);

extern void (*__exit_streams)(void);

/* ---- floating point conversion ---- */

/* The exact decimal digits of a finite v >= 0: d[0].d[1]d[2]... * 10^*exp,
 * without trailing zeros.  Returns the count, 0 for zero. */
enum { MAX_DIGITS = 11600 };
int __digits(long double v, char *d, int *exp);

/* Parse a decimal number, correctly rounded to float (24), double (53) or
 * long double (64 bits).  Sets errno to ERANGE when out of range. */
long double __parse_float(const char *s, char **end, int bits);

/* Integer parsing for strtol and strtoul: magnitude, sign and overflow. */
Ulong __parse_int(const char *s, char **end, int base, int *neg, int *over);

#endif
