/* files.c - remove, rename and temporary files */
#include <string.h>
#include "internal.h"

int remove(const char *path)
{
    long r;

    r = SYS1(SYS_UNLINK, path);
    if (r == -E_ISDIR)
        r = SYS1(SYS_RMDIR, path);
    return (int)__sysret(r);
}

int rename(const char *from, const char *to)
{
    return (int)__sysret(SYS2(SYS_RENAME, from, to));
}

/* For the linker; plain C89 cannot do this.  Honors the umask. */
int __chmod(const char *path, int mode)
{
    long mask;

    mask = SYS1(SYS_UMASK, 0);
    SYS1(SYS_UMASK, mask);
    return (int)__sysret(SYS2(SYS_CHMOD, path, mode & ~mask));
}

/* A fresh name in /tmp each time, unlikely to be anyone else's. */
static void make_name(char *s)
{
    static const char digits[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    static Ulong state;
    long now[2];
    Ulong v;
    int i;

    if (state == 0) {
        SYS2(SYS_CLOCK_GETTIME, 0, now);
        state = (Ulong)now[1] * 1000003 + (Ulong)now[0]
            + (Ulong)SYS0(SYS_GETPID) * 7919;
    }
    state = state * 6364136223846793005UL + 1442695040888963407UL;
    v = state >> 16;
    strcpy(s, "/tmp/c");
    for (i = 6; i < 15; i++) {
        s[i] = digits[v % 36];
        v /= 36;
    }
    s[i] = 0;
}

char *tmpnam(char *s)
{
    static char own[L_tmpnam];
    int tries;

    if (!s)
        s = own;
    for (tries = 0; tries < 1000; tries++) {
        make_name(s);
        if (SYS2(SYS_ACCESS, s, 0) == -2)      /* ENOENT */
            return s;
    }
    return NULL;
}

FILE *tmpfile(void)
{
    char name[L_tmpnam];
    long fd;
    File *f;

    do {
        make_name(name);
        fd = SYS3(SYS_OPEN, name, O_RDWR | O_CREAT | O_EXCL, 0600);
    } while (fd == -E_EXIST);
    if (__sysret(fd) < 0)
        return NULL;
    SYS1(SYS_UNLINK, name);           /* vanishes when closed */
    f = __new_stream((int)fd, F_READ | F_WRITE, NULL);
    if (!f)
        SYS1(SYS_CLOSE, fd);
    return (FILE *)f;
}
