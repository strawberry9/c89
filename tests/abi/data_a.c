/* Shared objects: initialized data, common symbols, structure and bit-field layout. */
#include "data.h"
int common; int only_a = 3; static struct bits lb = { 5, -33, 0x2aaaaa, -9, 1, -12345, 'g', 300, -2, 99999 };
#define SAME(x) (x.a == 5 && x.b == -33 && x.c == 0x2aaaaa && x.d == -9 && x.e == 1 && x.f == -12345 && x.g == 'g' && x.h == 300 && x.i == -2 && x.j == 99999)
int main(void)
{
    struct bits b; struct pack p; int i = 0;
    CHECK(gc == 'c'); CHECK(gs == -2); CHECK(gi == 3); CHECK(gl == -4000000000L); CHECK(gf == 1.5f); CHECK(gd == 0.1); CHECK(gld == 0.1L); CHECK(gstr[2] == 'r'); CHECK(gptr[1] == 't'); CHECK(g2d[1][0] == 4); CHECK(*gip == 6); CHECK(SAME(gb)); CHECK(gp.b == 2 && gp.h == 8 && gp.j == 10 && gp.m[2] == 'z' && gp.n == &gi); CHECK(ga.u[1].c[0] == 'x' && ga.b[1].f == 7 && ga.tail == 't'); CHECK(gfl.b == E7 && gfl.fn(4) == 8 && gfl.names[1][0] == 'n'); CHECK(gfp(5) == 10); CHECK((*gfl.fn)(1) == 2);
    CHECK(layout(i++) == sizeof(struct bits)); CHECK(layout(i++) == sizeof(struct pack)); CHECK(layout(i++) == sizeof(union un)); CHECK(layout(i++) == sizeof(struct arr)); CHECK(layout(i++) == offsetof(struct pack, h)); CHECK(layout(i++) == offsetof(struct pack, j)); CHECK(layout(i++) == offsetof(struct pack, m)); CHECK(layout(i++) == offsetof(struct pack, n)); CHECK(layout(i++) == offsetof(struct bits, i)); CHECK(layout(i++) == offsetof(struct bits, g)); CHECK(layout(i++) == offsetof(struct arr, tail)); CHECK(layout(i++) == offsetof(struct arr, b)); CHECK(layout(i++) == sizeof(struct flags));
    b = bits_id(lb); CHECK(SAME(b)); fill(&b, &p); CHECK(b.a == 1 && b.b == -2 && b.c == 3 && b.d == -4 && b.e == 0 && b.f == -6 && b.g == 7 && b.h == 8 && b.i == 9 && b.j == 10); CHECK(p.a == 1 && p.f == 6 && p.l == 12.5f && p.k == 11);
    common = 77; CHECK(check_b() == 0); CHECK(common == 78); CHECK(gfp == twice);
    return failures;
}
