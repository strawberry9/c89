#include "data.h"
int failures; char gc = 'c'; short gs = -2; int gi = 3; long gl = -4000000000L; float gf = 1.5; double gd = 0.1; long double gld = 0.1L; char gstr[] = "str"; const char *const gptr = "ptr"; int g2d[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } }; int *gip = &g2d[1][2];
struct bits gb = { 5, -33, 0x2aaaaa, -9, 1, -12345, 'g', 300, -2, 99999 }; struct pack gp = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, "xyz", &gi }; struct arr ga = { { "ab", { 'x' } }, { { 1 }, { 1, 2, 3, 4, 5, 7 } }, 't' };
int twice(int x) { return x * 2; } struct flags gfl = { E1, E7, twice, { "m", "n" } }; int (*gfp)(int) = &twice; extern int only_a;
int check_b(void) { return common++ != 77 || only_a != 3; }
size_t layout(int i)
{
    switch (i) { case 0: return sizeof(struct bits); case 1: return sizeof(struct pack); case 2: return sizeof(union un); case 3: return sizeof(struct arr); case 4: return offsetof(struct pack, h); case 5: return offsetof(struct pack, j); case 6: return offsetof(struct pack, m); case 7: return offsetof(struct pack, n); case 8: return offsetof(struct bits, i); case 9: return offsetof(struct bits, g); case 10: return offsetof(struct arr, tail); case 11: return offsetof(struct arr, b); case 12: return sizeof(struct flags); }
    return 0;
}
struct bits bits_id(struct bits b) { struct bits r; r = b; return r; }
void fill(struct bits *b, struct pack *p) { b->a = 1; b->b = -2; b->c = 3; b->d = -4; b->e = 0; b->f = -6; b->g = 7; b->h = 8; b->i = 9; b->j = 10; p->a = 1; p->f = 6; p->k = 11; p->l = 12.5; }
