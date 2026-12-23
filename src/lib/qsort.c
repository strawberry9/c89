/* qsort.c - quicksort, falling back to heapsort when it goes badly, so the
 * worst case stays O(n log n) and no memory is allocated */
#include <stdlib.h>
#include <string.h>

typedef int Compare(const void *, const void *);

static void swap(char *a, char *b, size_t size)
{
    long t;
    char c;

    if (a == b)
        return;
    for (; size >= sizeof t; size -= sizeof t) {
        memcpy(&t, a, sizeof t);
        memcpy(a, b, sizeof t);
        memcpy(b, &t, sizeof t);
        a += sizeof t;
        b += sizeof t;
    }
    for (; size > 0; size--) {
        c = *a;
        *a++ = *b;
        *b++ = c;
    }
}

static void sift(char *a, size_t i, size_t n, size_t size, Compare *cmp)
{
    size_t c;

    while ((c = 2 * i + 1) < n) {
        if (c + 1 < n && (*cmp)(a + c * size, a + (c + 1) * size) < 0)
            c++;
        if ((*cmp)(a + i * size, a + c * size) >= 0)
            return;
        swap(a + i * size, a + c * size, size);
        i = c;
    }
}

static void heapsort(char *a, size_t n, size_t size, Compare *cmp)
{
    size_t i;

    for (i = n / 2; i > 0; i--)
        sift(a, i - 1, n, size, cmp);
    for (i = n - 1; i > 0; i--) {
        swap(a, a + i * size, size);
        sift(a, 0, i, size, cmp);
    }
}

static void sort(char *a, size_t n, size_t size, Compare *cmp, int depth)
{
    size_t i, j, mid;

    while (n > 12) {
        if (depth-- == 0) {
            heapsort(a, n, size, cmp);
            return;
        }
        /* median of three to the front as the pivot */
        mid = n / 2;
        if ((*cmp)(a + mid * size, a + (n - 1) * size) > 0)
            swap(a + mid * size, a + (n - 1) * size, size);
        if ((*cmp)(a, a + mid * size) < 0)
            swap(a, a + mid * size, size);
        if ((*cmp)(a, a + (n - 1) * size) > 0)
            swap(a, a + (n - 1) * size, size);
        i = 0;
        j = n;
        for (;;) {
            do
                i++;
            while (i < n && (*cmp)(a + i * size, a) < 0);
            do
                j--;
            while ((*cmp)(a + j * size, a) > 0);
            if (i >= j)
                break;
            swap(a + i * size, a + j * size, size);
        }
        swap(a, a + j * size, size);
        /* recurse into the smaller part, loop on the larger */
        if (j < n - j - 1) {
            sort(a, j, size, cmp, depth);
            a += (j + 1) * size;
            n -= j + 1;
        } else {
            sort(a + (j + 1) * size, n - j - 1, size, cmp, depth);
            n = j;
        }
    }
    for (i = 1; i < n; i++)
        for (j = i; j > 0
             && (*cmp)(a + (j - 1) * size, a + j * size) > 0; j--)
            swap(a + (j - 1) * size, a + j * size, size);
}

void qsort(void *base, size_t n, size_t size, Compare *cmp)
{
    int depth;
    size_t k;

    depth = 0;
    for (k = n; k > 1; k /= 2)
        depth += 2;
    if (size > 0)
        sort(base, n, size, cmp, depth);
}
