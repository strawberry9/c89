/* Arithmetic and bitwise operators for every integral type, on variables. */
#include <stdio.h>
#define BIN(T, a, b, F) do { T x = a, y = b; \
    printf(#T " %s %s: ", #a, #b); \
    printf(F " " F " " F " " F " " F " ", x + y, x - y, x * y, x / y, x % y); \
    printf(F " " F " " F " ", x & y, x | y, x ^ y); \
    printf(F " " F " " F " %d\n", -x, ~x, +y, !x); \
    printf("  %d %d %d %d %d %d %d %d\n", x < y, x <= y, x > y, x >= y, x == y, x != y, x && y, x || y); } while (0)
#define SH(T, a, n, F) do { T x = a; int k = n; \
    printf(#T " %s sh %s: " F " " F " " F " " F "\n", #a, #n, x << k, x >> k, x << n, x >> n); } while (0)
static int divs[][2] = { {7,2}, {-7,2}, {7,-2}, {-7,-2}, {100,10}, {-1,3}, {1,-3}, {2147483647,-1} };
static int di(int a, int b) { return a / b * 1000 + a % b; }
int main(void)
{
    int i;
    BIN(signed char, 100, 27, "%d"); BIN(signed char, -128, 127, "%d");
    BIN(char, -5, 3, "%d");
    BIN(unsigned char, 200, 100, "%d"); BIN(unsigned char, 255, 255, "%d");
    BIN(short, -32768, 7, "%d"); BIN(unsigned short, 65535, 2, "%d");
    BIN(int, 12345, -678, "%d"); BIN(int, -2147483647, 1, "%d");
    BIN(unsigned, 4000000000u, 3u, "%u"); BIN(unsigned, 1u, 4294967295u, "%u");
    BIN(long, 1234567890123L, -4567L, "%ld"); BIN(long, -9000000000L, 1000000007L, "%ld");
    BIN(unsigned long, 18000000000000000000ul, 7ul, "%lu"); BIN(unsigned long, 3ul, 18446744073709551615ul, "%lu");
    SH(int, 5, 3, "%d"); SH(int, -1000, 4, "%d"); SH(unsigned, 0x80000001u, 1, "%u"); SH(unsigned, 0xffffffffu, 31, "%u");
    SH(long, 5L, 40, "%ld"); SH(long, -123456789012L, 10, "%ld"); SH(unsigned long, 0x8000000000000001ul, 63, "%lu");
    SH(signed char, -128, 2, "%d"); SH(unsigned char, 255, 7, "%d"); SH(short, -3, 1, "%d"); SH(unsigned short, 65535, 8, "%d");
    for (i = 0; i < (int)(sizeof divs / sizeof divs[0] - 1); i++)
        printf("%d ", di(divs[i][0], divs[i][1]));
    printf("%d\n", divs[7][0] / divs[7][1]);
    { /* division by constants, including powers of two */
        int v; long w; unsigned u; unsigned long ul;
        for (v = -9; v <= 9; v += 3)
            printf("%d %d %d %d %d %d|", v / 1, v / 2, v % 2, v / -4, v % 8, v / 7);
        putchar('\n');
        for (w = -5000000000L; w <= 5000000000L; w += 2500000000L)
            printf("%ld %ld %ld %ld %ld|", w / 2, w / 3, w % 1000, w / 65536, w % -16);
        putchar('\n');
        u = 4294967290u; ul = 18446744073709551610ul;
        printf("%u %u %u %u %lu %lu %lu\n", u / 10, u % 10, u / 8, u % 16, ul / 10, ul % 10, ul >> 3);
        printf("%d %d %d\n", v * 8, v * 7, v * -1);
    }
    { /* unsigned wraparound */
        unsigned u = 0; unsigned long ul = 0; unsigned char uc = 0; unsigned short us = 0;
        u--; ul--; uc--; us--;
        printf("%u %lu %d %d\n", u, ul, uc, us);
        u++; ul++; uc++; us++;
        printf("%u %lu %d %d\n", u, ul, uc, us);
        printf("%u %lu\n", 65536u * 65537u, 4294967296ul * 4294967297ul);
    }
    { /* shift count of another type; the result has the type of the left operand */
        int a = 1; long k = 3; unsigned char kc = 4; unsigned long big = 1;
        printf("%d %d %lu %d\n", a << k, a << kc, big << 40 >> kc, (int)sizeof(a << k));
        printf("%d\n", (unsigned char)200 << 1);
    }
    return 0;
}
