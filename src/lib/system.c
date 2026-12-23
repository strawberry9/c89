/* system.c - run a command with /bin/sh */
#include <signal.h>
#include <stdlib.h>
#include "internal.h"

int system(const char *command)
{
    static char sh[] = "/bin/sh", dash[] = "-c";
    char *argv[4];
    void (*on_int)(int);
    void (*on_quit)(int);
    int status;
    long pid, r;

    if (!command)
        return SYS2(SYS_ACCESS, sh, 1) == 0;
    argv[0] = sh;
    argv[1] = dash;
    argv[2] = (char *)command;
    argv[3] = NULL;
    on_int = signal(SIGINT, SIG_IGN);
    on_quit = signal(3, SIG_IGN);
    pid = __sysret(SYS0(SYS_FORK));
    if (pid == 0) {
        signal(SIGINT, on_int);
        signal(3, on_quit);
        SYS3(SYS_EXECVE, sh, argv, __environ);
        SYS1(SYS_EXIT_GROUP, 127);
    }
    status = -1;
    if (pid > 0)
        do
            r = SYS4(SYS_WAIT4, pid, &status, 0, 0);
        while (r == -E_INTR);
    signal(SIGINT, on_int);
    signal(3, on_quit);
    return status;
}
