/* malloc.c - a boundary-tag allocator with segregated free lists.
 *
 * A chunk starts with a head word: its size (a multiple of 16) plus flags.
 * The pointer given out is just past the head.  A free chunk also holds
 * list links and, in its last word, its size, so that the chunk after it
 * can find its start; PREV_FREE in the next head says that word is valid.
 * Every region ends with a zero-sized chunk that is never free. */
#include <stdlib.h>
#include <string.h>
#include "internal.h"

enum { PREV_FREE = 1, FREE = 2, MAPPED = 4, FLAGS = 15 };
enum { MIN_CHUNK = 32, NBINS = 256 };
#define BIG (256UL * 1024)            /* gets its own mapping */
#define GROW (256UL * 1024)

typedef struct Chunk {
    size_t head;
    struct Chunk *next, *prev;
} Chunk;

static Chunk *bins[NBINS];
static Ulong nonempty[NBINS / 64];
static char *heap_end;                /* where contiguous memory continues */

#define SIZE(c) ((c)->head & ~(size_t)FLAGS)
#define AFTER(c, n) ((Chunk *)((char *)(c) + (n)))
#define PAYLOAD(c) ((void *)((char *)(c) + sizeof(size_t)))
#define CHUNK(p) ((Chunk *)((char *)(p) - sizeof(size_t)))
#define LAST_WORD(c, n) (*(size_t *)((char *)(c) + (n) - sizeof(size_t)))

/* Sizes below 1024 have a bin each; larger ones four per power of two. */
static int bin_of(size_t n)
{
    int k;
    size_t m;

    if (n < 1024)
        return (int)(n / 16);
    k = 0;
    for (m = n; m >= 2048; m >>= 1)
        k++;
    k = 64 + k * 4 + (int)(m >> 8 & 3);
    return k < NBINS ? k : NBINS - 1;
}

static void insert(Chunk *c, size_t n)
{
    int b;

    b = bin_of(n);
    c->head = n | FREE | (c->head & PREV_FREE);
    LAST_WORD(c, n) = n;
    AFTER(c, n)->head |= PREV_FREE;
    c->prev = NULL;
    c->next = bins[b];
    if (c->next)
        c->next->prev = c;
    bins[b] = c;
    nonempty[b / 64] |= 1UL << (b % 64);
}

static void unlink_chunk(Chunk *c)
{
    int b;

    if (c->next)
        c->next->prev = c->prev;
    if (c->prev) {
        c->prev->next = c->next;
        return;
    }
    b = bin_of(SIZE(c));
    bins[b] = c->next;
    if (!c->next)
        nonempty[b / 64] &= ~(1UL << (b % 64));
}

/* Free the n bytes at c, joining free neighbors. */
static void release(Chunk *c, size_t n)
{
    Chunk *d;
    size_t k;

    d = AFTER(c, n);
    if (d->head & FREE) {
        unlink_chunk(d);
        n += SIZE(d);
    }
    if (c->head & PREV_FREE) {
        k = *((size_t *)c - 1);
        c = (Chunk *)((char *)c - k);
        unlink_chunk(c);
        n += k;
    }
    insert(c, n);
}

/* Shrink the in-use chunk c to n bytes, freeing a useful remainder. */
static void trim(Chunk *c, size_t n)
{
    size_t old;
    Chunk *rest;

    old = SIZE(c);
    if (old - n < MIN_CHUNK)
        return;
    c->head = n | (c->head & FLAGS);
    rest = AFTER(c, n);
    rest->head = 0;
    release(rest, old - n);
}

static int more_memory(size_t need)
{
    size_t n;
    char *p;
    Chunk *c;
    long r;

    n = (need + 64 + GROW - 1) / GROW * GROW;
    if (!heap_end) {
        r = SYS1(SYS_BRK, 0);
        heap_end = (char *)((r + 4095) & -4096L);
        r = SYS1(SYS_BRK, heap_end + n);
        p = r == (long)(heap_end + n) ? heap_end : NULL;
    } else if (SYS1(SYS_BRK, 0) == (long)heap_end
               && SYS1(SYS_BRK, heap_end + n) == (long)(heap_end + n)) {
        /* contiguous: the old end marker becomes the new chunk's head */
        c = (Chunk *)(heap_end - sizeof(size_t));
        heap_end += n;
        AFTER(c, n)->head = 0;
        c->head &= PREV_FREE;
        release(c, n);
        return 1;
    } else {
        p = NULL;
    }
    if (p) {
        heap_end += n;
    } else {
        if (!heap_end || SYS1(SYS_BRK, 0) != (long)heap_end)
            heap_end = (char *)1;     /* brk is not ours; never matches */
        p = __pages(n);
        if (!p)
            return 0;
    }
    /* payloads are 16-byte aligned, so heads are 8 past a multiple of 16 */
    c = (Chunk *)(p + 8);
    c->head = 0;
    AFTER(c, n - 16)->head = 0;
    release(c, n - 16);
    return 1;
}

static int lowest_bit(Ulong w)
{
    int n;

    n = 0;
    if (!(w & 0xffffffffUL)) { n += 32; w >>= 32; }
    if (!(w & 0xffff)) { n += 16; w >>= 16; }
    if (!(w & 0xff)) { n += 8; w >>= 8; }
    if (!(w & 0xf)) { n += 4; w >>= 4; }
    if (!(w & 3)) { n += 2; w >>= 2; }
    return n + !(w & 1);
}

static Chunk *find(size_t n)
{
    int b, i;
    Chunk *c;
    Ulong w;

    b = bin_of(n);
    for (c = bins[b]; c; c = c->next)
        if (SIZE(c) >= n)
            return c;
    if (++b >= NBINS)
        return NULL;
    /* anything in a higher bin is large enough */
    w = nonempty[b / 64] & ~0UL << (b % 64);
    for (i = b / 64;;) {
        if (w)
            return bins[i * 64 + lowest_bit(w)];
        if (++i == NBINS / 64)
            return NULL;
        w = nonempty[i];
    }
}

/* Chunk size for a request, 0 if absurd. */
static size_t chunk_size(size_t n)
{
    if (n > ~0UL >> 2)
        return 0;
    n = (n + sizeof(size_t) + 15) & ~(size_t)15;
    return n < MIN_CHUNK ? MIN_CHUNK : n;
}

static void *map_big(size_t n)
{
    char *p;
    Chunk *c;

    n = (n + 16 + 4095) & ~4095UL;
    p = __pages(n);
    if (!p)
        return NULL;
    c = (Chunk *)(p + 8);
    c->head = n | MAPPED;             /* the size of the whole mapping */
    return PAYLOAD(c);
}

void *malloc(size_t want)
{
    size_t n;
    Chunk *c;

    n = chunk_size(want);
    if (n == 0) {
        errno = E_NOMEM;
        return NULL;
    }
    if (n >= BIG)
        return map_big(n);
    c = find(n);
    if (!c) {
        if (!more_memory(n)) {
            errno = E_NOMEM;
            return NULL;
        }
        c = find(n);
    }
    unlink_chunk(c);
    c->head = SIZE(c) | (c->head & PREV_FREE);
    AFTER(c, SIZE(c))->head &= ~(size_t)PREV_FREE;
    trim(c, n);
    return PAYLOAD(c);
}

void free(void *p)
{
    Chunk *c;

    if (!p)
        return;
    c = CHUNK(p);
    if (c->head & MAPPED)
        SYS2(SYS_MUNMAP, (char *)c - 8, SIZE(c));
    else
        release(c, SIZE(c));
}

void *calloc(size_t n, size_t size)
{
    void *p;

    if (size && n > ~0UL / size) {
        errno = E_NOMEM;
        return NULL;
    }
    p = malloc(n * size);
    if (p && !(CHUNK(p)->head & MAPPED))
        memset(p, 0, n * size);
    return p;
}

void *realloc(void *p, size_t want)
{
    Chunk *c, *d;
    size_t n, old;
    void *q;
    long r;

    if (!p)
        return malloc(want);
    if (want == 0) {
        free(p);
        return NULL;
    }
    n = chunk_size(want);
    if (n == 0) {
        errno = E_NOMEM;
        return NULL;
    }
    c = CHUNK(p);
    if (c->head & MAPPED) {
        old = SIZE(c);
        if (n >= BIG) {
            n = (n + 16 + 4095) & ~4095UL;
            if (n == old)
                return p;
            /* MREMAP_MAYMOVE */
            r = SYS4(SYS_MREMAP, (char *)c - 8, old, n, 1);
            if (__sysret(r) == -1)
                return NULL;
            c = (Chunk *)((char *)r + 8);
            c->head = n | MAPPED;
            return PAYLOAD(c);
        }
        old -= 16;
    } else {
        old = SIZE(c);
        d = AFTER(c, old);
        if (old < n && (d->head & FREE) && old + SIZE(d) >= n) {
            unlink_chunk(d);
            old += SIZE(d);
            c->head = old | (c->head & PREV_FREE);
            AFTER(c, old)->head &= ~(size_t)PREV_FREE;
        }
        if (old >= n) {
            trim(c, n);
            return p;
        }
        old -= sizeof(size_t);
    }
    q = malloc(want);
    if (!q)
        return NULL;
    memcpy(q, p, old < want ? old : want);
    free(p);
    return q;
}
