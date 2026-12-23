/* errno.c - errno and raw system interface helpers */
#include "internal.h"

static int value;
char **__environ;

int *__errno_location(void)
{
    return &value;
}

long __sysret(long r)
{
    if (r < 0 && r >= -4095) {
        value = (int)-r;
        return -1;
    }
    return r;
}

void *__pages(size_t n)
{
    long r;

    /* PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS */
    r = __syscall(SYS_MMAP, 0, (long)n, 3, 0x22, -1, 0);
    return __sysret(r) == -1 ? NULL : (void *)r;
}
