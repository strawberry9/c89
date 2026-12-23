/* <signal.h> - signal handling (ISO 9899:1990 7.7) */
#ifndef __C89_SIGNAL_H
#define __C89_SIGNAL_H

typedef int sig_atomic_t;

#define SIG_DFL ((void (*)(int))0)
#define SIG_IGN ((void (*)(int))1)
#define SIG_ERR ((void (*)(int))-1)

#define SIGINT 2
#define SIGILL 4
#define SIGABRT 6
#define SIGFPE 8
#define SIGSEGV 11
#define SIGTERM 15

extern void (*signal(int, void (*)(int)))(int);
extern int raise(int);

#endif
