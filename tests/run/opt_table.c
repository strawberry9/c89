/* Accesses to one element of a static table share its address. */
#include <stdio.h>

struct Row {
    double a;
    int b;
    short c[3];
    char d;
};

static struct Row table[5] = {
    {1.5, 2, {3, 4, 5}, 6}, {2.5, 3, {4, 5, 6}, 7}, {3.5, 4, {5, 6, 7}, 8},
    {4.5, 5, {6, 7, 8}, 9}, {5.5, 6, {7, 8, 9}, 10}
};
static int words[8] = {1, 2, 3, 4, 5, 6, 7, 8};
static char bytes[8] = "abcdefg";

static double sum(int i)
{
    return table[i].a + table[i].b + table[i].c[0] * table[i].c[2]
        + table[i].d;
}

static void change(int i, int j)
{
    table[i].b += table[i].c[j];
    table[i].c[j] = (short)(table[i].b - table[i].d);
    if (table[i].b > 8)
        table[i].a *= 2.0;
    else
        table[i + 1].a -= table[i].b;
}

static int *step(int i)
{
    words[i]++;
    words[i] *= words[i + 1];
    words[i + 1] ^= words[i];
    return &words[i];
}

static int text(long i)
{
    int n = 0;

    while (bytes[i]) {
        bytes[i] = (char)(bytes[i] == 'c' ? 'x' : bytes[i] + 1);
        n += bytes[i++];
    }
    return n;
}

int main(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        change(i, i % 3);
        printf("%g %d\n", sum(i), *step(i + 2));
    }
    for (i = 0; i < 8; i++)
        printf("%d ", words[i]);
    printf("\n%d %s %g\n", text(1L), bytes, sum(4));
    printf("%d\n", (int)(&table[i - 5].c[1] - &table[i - 5].c[0]));
    return 0;
}
