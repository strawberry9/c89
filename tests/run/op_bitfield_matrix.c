/* Bit-fields of every width at varying offsets: store, load, sign, neighbours untouched. */
#include <stdio.h>
#include <string.h>
#define DEF(P, W) struct sig##P##_##W { unsigned p : P; int v : W; unsigned q : 5; }; struct uns##P##_##W { unsigned p : P; unsigned v : W; int q : 7; }; \
static unsigned long run##P##_##W(void) { struct sig##P##_##W s; struct uns##P##_##W u; unsigned long h = 17; unsigned k; int i; const unsigned char *b = (const unsigned char *)&s; \
    memset(&s, 0, sizeof s); memset(&u, 0, sizeof u); s.p = ~0u; s.q = 21; u.p = 0; u.q = -33; \
    for (k = 1; k; k <<= 1) { s.v = (int)(k * 3); u.v = k * 5 + 1; h = h * 31 + s.v; h = h * 31 + u.v; s.v ^= 1; u.v += k; h = h * 31 + (s.v < 0) + u.v; s.v = s.v / 2; u.v--; h = h * 31 + s.v + u.v % 7; u.v >>= 1; u.v |= 1; h += u.v++; h += --u.v; h += (s.v = (int)k); if (s.q != 21 || u.q != -33 || s.p != (~0u >> (32 - P)) || u.p) h = h * 7 + 1000001; } \
    for (i = 0; i < (int)sizeof s; i++) h = h * 131 + b[i]; return h * 100 + sizeof s * 10 + sizeof u; }
#define WS(X, P) X(P, 1) X(P, 2) X(P, 5) X(P, 7) X(P, 8) X(P, 9) X(P, 13) X(P, 16) X(P, 17) X(P, 24) X(P, 27) X(P, 31) X(P, 32)
WS(DEF, 1) WS(DEF, 3) WS(DEF, 8) WS(DEF, 12) WS(DEF, 19) WS(DEF, 32)
#define SHOW(P, W) printf(" %lx", run##P##_##W());
int main(void)
{
    WS(SHOW, 1) putchar('\n'); WS(SHOW, 3) putchar('\n'); WS(SHOW, 8) putchar('\n'); WS(SHOW, 12) putchar('\n'); WS(SHOW, 19) putchar('\n'); WS(SHOW, 32) putchar('\n');
    return 0;
}
