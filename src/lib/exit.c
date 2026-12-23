/* exit.c - exit, atexit */
#include <stdlib.h>
#include "internal.h"

typedef struct Block {
    struct Block *prev;
    int n;
    void (*f[510])(void);
} Block;

static void (*first[32])(void);
static int nfirst;
static Block *blocks;

void (*__exit_streams)(void);

int atexit(void (*f)(void))
{
    Block *b;

    if (nfirst < 32) {
        first[nfirst++] = f;
        return 0;
    }
    if (!blocks || blocks->n == 510) {
        b = __pages(sizeof *b);
        if (!b)
            return -1;
        b->prev = blocks;
        blocks = b;
    }
    blocks->f[blocks->n++] = f;
    return 0;
}

void exit(int status)
{
    /* handlers may register more handlers */
    for (;;) {
        if (blocks && blocks->n)
            (*blocks->f[--blocks->n])();
        else if (blocks)
            blocks = blocks->prev;
        else if (nfirst)
            (*first[--nfirst])();
        else
            break;
    }
    if (__exit_streams)
        (*__exit_streams)();
    for (;;)
        SYS1(SYS_EXIT_GROUP, status);
}
