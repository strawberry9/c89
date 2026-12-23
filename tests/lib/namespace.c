/* 4.1.2: a program may define any external name that C89 does not reserve, whatever POSIX or C99
   call it (names in is*, to*, str*, mem* and wcs* are reserved, 4.13); the library must neither clash with these nor call them. Headers must not declare them. */
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static int calls;
#define F(name) int name(void) { calls++; return 1; }
F(open) F(close) F(read) F(write) F(lseek) F(creat) F(unlink) F(link) F(dup) F(dup2) F(pipe) F(fork) F(execve) F(execl) F(waitpid) F(wait) F(kill) F(getpid) F(brk) F(sbrk) F(mmap) F(munmap) F(mremap) F(ioctl) F(fcntl) F(stat) F(fstat) F(access) F(gettimeofday) F(times) F(nanosleep) F(sleep) F(sigaction) F(sigprocmask) F(sigemptyset) F(alarm) F(pause)
F(stpcpy) F(index) F(rindex) F(bcopy) F(bzero) F(snprintf) F(vsnprintf) F(vsscanf) F(vfscanf) F(fileno) F(fdopen) F(popen) F(pclose) F(getw) F(putw) F(getline) F(getdelim) F(tempnam) F(mkstemp) F(asprintf) F(dprintf) F(putc_unlocked) F(getc_unlocked)
F(atoll) F(llabs) F(lldiv) F(setenv) F(putenv) F(unsetenv) F(random) F(srandom) F(drand48) F(valloc) F(cfree) F(reallocf) F(environ) F(sys_errlist) F(program_invocation_name) F(tzset) F(tzname) F(timezone) F(daylight) F(timegm) F(gmtime_r) F(localtime_r) F(asctime_r) F(ctime_r) 
int round, trunc, rint, y0, y1, yn, j0, j1, jn, gamma, finite, signgam, uint, ushort, ulong, u_char, ssize_t, off_t, pid_t, bool, inline_, M_PI, PATH_MAX, fd, buf, optind, errno_, copysign, scalb, drem, significand, log2_, exp2, cbrt, hypot, erf, lgamma, tgamma, fmax, fmin, fdim, fma, remquo, nan, logb, nearbyint;
static void handler(int s) { (void)s; }
int main(void)
{
    char b[100]; FILE *f; time_t t = 1000000000; int n; double d; void *p;
    f = tmpfile(); fprintf(f, "%d %g %s\n", 42, 2.5, "text"); rewind(f); fscanf(f, "%d%lf%s", &n, &d, b); fclose(f); printf("%d %g %s\n", n, d, b); f = fopen("ns.tmp", "w"); fputs("x", f); fclose(f); f = fopen("ns.tmp", "r"); fseek(f, 0L, SEEK_END); printf("%ld\n", ftell(f)); fclose(f); rename("ns.tmp", "ns2.tmp"); printf("%d\n", remove("ns2.tmp")); p = malloc(1000000); p = realloc(p, 2000000); free(p); p = calloc(10, 10); free(p); signal(SIGINT, handler); raise(SIGINT); time(&t); t = 1000000000; localtime(&t); mktime(gmtime(&t)); strftime(b, 100, "%Y", gmtime(&t)); puts(b); clock(); setlocale(LC_ALL, ""); printf("%d\n", system("exit 0")); getenv("PATH"); printf("%g %ld %lu\n", strtod("1.5", NULL), strtol("12", NULL, 0), strtoul("7", NULL, 10)); sprintf(b, "%.3f|%Lg", sqrt(2.0), 1.5L); puts(b); printf("%g %g %g\n", floor(pow(2, 0.5) * 100), floor(exp(1) * 1000), fmod(7, 4)); strcpy(b, "a b"); puts(strtok(b, " ")); printf("%d calls into the program\n", calls); round = trunc = 1; return round - trunc;
}
