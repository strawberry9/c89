/* signal.c - signal, raise, abort */
#include <signal.h>
#include <stdlib.h>
#include "internal.h"

struct action {
    void (*handler)(int);
    Ulong flags;
    void (*restorer)(void);
    Ulong mask;
};

void __sigreturn(void);

void (*signal(int sig, void (*handler)(int)))(int)
{
    struct action new, old;

    new.handler = handler;
    new.flags = 0x14000000;           /* SA_RESTORER | SA_RESTART */
    new.restorer = __sigreturn;
    new.mask = 0;
    if (handler == SIG_ERR) {
        errno = E_INVAL;
        return SIG_ERR;
    }
    if (__sysret(SYS4(SYS_SIGACTION, sig, &new, &old, 8)) < 0)
        return SIG_ERR;
    return old.handler;
}

int raise(int sig)
{
    return (int)__sysret(SYS3(SYS_TGKILL, SYS0(SYS_GETPID),
                              SYS0(SYS_GETTID), sig));
}

void abort(void)
{
    Ulong set;

    set = 1UL << (SIGABRT - 1);
    SYS4(SYS_SIGPROCMASK, 1, &set, 0, 8);      /* SIG_UNBLOCK */
    raise(SIGABRT);
    signal(SIGABRT, SIG_DFL);                  /* the handler returned */
    raise(SIGABRT);
    for (;;)
        SYS1(SYS_EXIT_GROUP, 127);
}
