/* setjmp/longjmp: values, nesting, volatile locals, unwinding recursion. */
#include <stdio.h>
#include <setjmp.h>
static jmp_buf env, inner; static int depth;
static void dive(int n) { char pad[100]; pad[0] = n; depth++; if (n == 0) longjmp(env, 42); dive(n - 1); depth += pad[0]; }
static void thrower(int v) { longjmp(env, v); }
static int try_(int v)
{
    volatile int state = 1; int r;
    switch (setjmp(env)) { case 0: state = 2; thrower(v); return -1; case 1: r = 100; break; case 5: r = 500; break; default: r = 900; }
    return r + state;
}
static int nested(void)
{
    volatile int log = 0; jmp_buf save;
    if (setjmp(env) == 0) { if (setjmp(inner) == 0) longjmp(inner, 1); else { log = log * 10 + 1; longjmp(env, 1); } } else log = log * 10 + 2;
    if (!setjmp(save)) { log = log * 10 + 3; longjmp(save, 7); } else log = log * 10 + 4;
    return log;
}
int main(void)
{
    volatile int count = 0; volatile double d = 1.5; int regs = 7; static int s; const int k = regs * 2;
    if (setjmp(env)) { printf("back from depth %d\n", depth); } else { dive(10); puts("unreachable"); }
    printf("%d %d %d %d\n", try_(1), try_(5), try_(0), try_(77)); printf("%d\n", nested());
    if (setjmp(env) < 5) { count++; d *= 2; s++; longjmp(env, count + 1); }
    printf("%d %g %d %d %d\n", count, d, s, regs, k);
    while (setjmp(env) != 3) { count++; thrower(count == 7 ? 3 : 2); }
    printf("%d\n", count);
    return 0;
}
