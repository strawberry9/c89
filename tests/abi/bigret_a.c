/* Hidden result pointer, results used in place, aliasing, bit-field structures, callbacks. */
#include "bigret.h"
static struct big mine(int n, const char *s, double d) { struct big b; memset(&b, 0, sizeof b); strcpy(b.name, s); b.v[3] = d; b.n = n * 100; return b; }
static struct small minus(short a, short b) { struct small s; s.a = -a; s.b = -b; return s; }
int main(void)
{
    struct big b, c, arr[2]; struct small s; struct bf f = { 17, -1000, 0x2fffffff }, g; struct bfd h = { 300, 1.5f, 2.5 }; smaker t[2]; static struct big sb;
    b = make(3, "first", 0.5); CHECK(strcmp(b.name, "first") == 0 && b.v[0] == 0.5 && b.v[3] == 2.0 && b.n == 3); CHECK(make(4, "x", 1).n == 4);
    c = b; b = chain(b, 5, &b); CHECK(b.n == 8 && b.v[1] == 1.0); CHECK(c.n == 3); b = chain(chain(c, 1, &arr[0]), 1, &arr[1]); CHECK(b.n == 5 && arr[0].n == 3 && arr[1].n == 4);
    s = pair(-1, 2); CHECK(s.a == -1 && s.b == 2); CHECK(pair(3, 4).b == 4); sb = c; CHECK(total(c, 2, sb, s, 0.25) == 3 + 2 + 3 - 1 + 2 + 0.25 + 10.0);
    g = bits(f, h, &f); CHECK(g.a == 18 && g.b == 1000 && g.c == 0x2ffffffe); CHECK(f.a == 1); h = bfd(g, 2); CHECK(h.a == 20 && h.f == 1000 && h.d == 0x2ffffffe);
    CHECK(via(mine, 7).n == 700); CHECK(via(make, 7).n == 7); t[0] = pair; t[1] = minus; CHECK(svia(t, 0).a == 5); CHECK(svia(t, 1).b == -6); CHECK(get_maker()(9, "q", 0).n == 9); CHECK(get_maker() == make); make(1, "ignored", 1); chain(c, 1, &c);
    return failures;
}
