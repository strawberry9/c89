/* Old-style definitions called without prototypes, and through unprototyped pointers. */
#include "kr.h"
static int cb(c, f, s) char c; float f; short s; { return c + (int)(f * 2) + s; }
int main()
{
    char c = -5; short s = -6; float f = 1.25; unsigned char uc = 250; struct s x, y; struct b b; int i; int (*fp)() = narrow; long double l = 2.5L;
    x.a = 'q'; x.b = 0.75; for (i = 0; i < 9; i++) b.v[i] = i;
    CHECK(narrow(c, s, uc, 60000) == -5 - 60 + 25000 + 60000000); CHECK((*fp)(1, 2, 3, 4) == 4321); CHECK(flt(f, 2.0) == 3.25f); CHECK(sum(1.0, f, 3.0, f, 5.0, f, 7.0, f, 9.0, f) == 25 + 6.25);
    y = swap(x, 'z', f); CHECK(y.a == 'z' && y.b == 1.25f); b = bigs(1, b, 2L); CHECK(b.v[0] == 3 && b.v[8] == 11); CHECK(*pick(1, "ab", "cd") == 'c'); CHECK(ld(1, l, f) == 4.75L); CHECK(callback(cb) == 'a' + 5 + 7); nothing(); CHECK(with_proto(1, 2, "3") == 1 + 2 + '3'); CHECK(implicit_decl(s, f) == -5);
    return failures;
}
