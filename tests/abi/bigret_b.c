#include "bigret.h"
int failures;
struct big make(int n, const char *s, double d) { struct big b; int i; strcpy(b.name, s); for (i = 0; i < 4; i++) b.v[i] = d * (i + 1); b.n = n; return b; }
struct big chain(struct big b, int k, struct big *seen) { *seen = b; seen->n = b.n; b.n += k; return b; }
struct small pair(short a, short b) { struct small s; s.a = a; s.b = b; return s; }
double total(struct big a, int n, struct big b, struct small s, double d) { double t = 0; int i; for (i = 0; i < 4; i++) t += a.v[i] + b.v[i]; return t + a.n + n + b.n + s.a + s.b + d; }
struct bf bits(struct bf a, struct bfd b, struct bf *q) { q->a = b.a == 300 && b.f == 1.5f && b.d == 2.5; a.a++; a.b = -a.b; a.c--; return a; }
struct bfd bfd(struct bf a, int k) { struct bfd r; r.a = a.a + k; r.f = a.b; r.d = a.c; return r; }
struct big via(maker m, int n) { struct big b = m(n, "via", 2.0); CHECK(strcmp(b.name, "via") == 0); return m(b.n == n ? n : n, b.name, b.v[3]); }
struct small svia(smaker const *t, int i) { return (*t[i])(5, 6); }
maker get_maker(void) { return make; }
