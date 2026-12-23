/* Heavier macro use: type-generic containers, token tables, nested expansion of arguments. */
#include <stdio.h>
#include <stdlib.h>
#define CONCAT_(a, b) a##_##b
#define CONCAT(a, b) CONCAT_(a, b)
#define VECTOR(T, NAME) typedef struct { T *data; int len, cap; } NAME; \
    static void CONCAT(NAME, push)(NAME *v, T x) { if (v->len == v->cap) v->data = realloc(v->data, (v->cap = v->cap ? 2 * v->cap : 2) * sizeof(T)); v->data[v->len++] = x; } \
    static T CONCAT(NAME, pop)(NAME *v) { return v->data[--v->len]; } static void CONCAT(NAME, free)(NAME *v) { free(v->data); v->data = 0; v->len = v->cap = 0; } \
    static T CONCAT(NAME, fold)(const NAME *v, T acc, T (*f)(T, T)) { int i; for (i = 0; i < v->len; i++) acc = f(acc, v->data[i]); return acc; }
#define foreach(T, x, v) for (x = (v).data; x != (v).data + (v).len; x++)
#define EVAL1(x) x
#define EVAL(x) EVAL1(EVAL1(EVAL1(x)))
#define DEC(n) DEC_##n
#define DEC_3 2
#define DEC_2 1
#define DEC_1 0
#define IF(c) IF_##c
#define IF_0(t, e) e
#define IF_1(t, e) t
#define XIF(c) IF(c)
#define NOT(x) NOT_##x
#define NOT_0 1
#define NOT_1 0
#define SQ(x) CUBE_HELP(x, x)
#define CUBE_HELP(a, b) ((a) * (b))
#define COMMA ,
#define ARGS 3 COMMA 4
#define SUB(a, b) ((a) - (b))
#define APPLY(m, args) m args
#define XAPPLY(m, args) APPLY(m, (args))
#define HEAD(a, b) a
#define UNPAREN(a, b) a b
#define STR(x) #x
#define XSTR(x) STR(x)
#define ERRORS(X) X(E_OK, "fine") X(E_NOMEM, "out of memory, sorry") X(E_IO, "i/o")
#define AS_ENUM(id, text) id,
#define AS_CASE(id, text) case id: return #id ": " text;
typedef struct { short x, y; } Pt;
VECTOR(int, IntVec) VECTOR(double, DblVec) VECTOR(Pt, PtVec)
enum err { ERRORS(AS_ENUM) E_MAX };
static const char *errstr(enum err e) { switch (e) { ERRORS(AS_CASE) default: return "?"; } }
static int addi(int a, int b) { return a + b; } static double muld(double a, double b) { return a * b; } static Pt addp(Pt a, Pt b) { a.x += b.x; a.y += b.y; return a; }
int main(void)
{
    IntVec v = { 0 }; DblVec d = { 0 }; PtVec p = { 0 }; int i, *ip; Pt q = { 1, -1 }, *pp;
    for (i = 0; i < 10; i++) { IntVec_push(&v, i * i); DblVec_push(&d, 1 + i / 4.0); q.x++; PtVec_push(&p, q); }
    printf("%d %g ", IntVec_fold(&v, 0, addi), DblVec_fold(&d, 1, muld)); printf("%d ", PtVec_fold(&p, q, addp).x); printf("%d\n", PtVec_pop(&p).x); foreach(int, ip, v) printf("%d ", *ip); foreach(Pt, pp, p) printf("%d,%d ", pp->x, pp->y); putchar('\n'); printf("%d %g\n", IntVec_pop(&v), DblVec_pop(&d));
    IntVec_free(&v); DblVec_free(&d); PtVec_free(&p); for (i = 0; i <= E_MAX; i++) puts(errstr((enum err)i));
    printf("%d %d %d\n", EVAL(DEC(3)), XIF(NOT(0))(10, 20), XIF(NOT(1))(10, 20)); printf("%d %d\n", SQ(SQ(2) + 1), XAPPLY(SUB, ARGS)); printf("%d\n", HEAD((7, 8), 9)); puts(XSTR(UNPAREN(a, HEAD(STR(x y), 0)))); puts(XSTR(CONCAT(CONCAT(a, b), CONCAT(c, d)))); puts(XSTR(XIF(1)(STR(COMMA), 2)));
    return 0;
}
