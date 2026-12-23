/* Rescanning, nested replacement and hide sets. */
#include <stdio.h>
#define STR(a) #a
#define XSTR(a) STR(a)
#define SHOW(a) show(#a, XSTR(a))
static void show(const char *src, const char *s)
{
    printf("%s => ", src);
    for (; *s; s++) if (*s != ' ') putchar(*s);
    putchar('\n');
}
#define self self + 1
#define pinga pingb
#define pingb pinga
#define fa(x) fb(x)
#define fb(x) fa(x)
#define F(x) x F
#define LP (
#define RP )
#define ID(x) x
#define CALL ID LP 7 RP
#define EMPTY
#define NIL(xxx) xxx
#define CAT(a,b) a ## b
#define XCAT(a,b) CAT(a,b)
#define ab 12
#define ADD(a,b) ((a)+(b))
#define TWICE(m,x) m(m(x))
#define INC(x) (x+1)
#define NOARGS() 42
#define obj() notcalled
#define SWAP(a,b) b a
#define a1 a2
#define a2 a3
#define a3 a1 a2 a3
#define foo foo_replaced
#define DEFER ID EMPTY (5)

static int obj = 5;
static int fn(int x) { return x * 10; }
#define fn(x) (fn(x) + 1)

int main(void)
{
    int total;
    SHOW(self);
    SHOW(pinga pingb);
    SHOW(fa(1));
    SHOW(F(1)(2)(3));
    SHOW(CALL);
    SHOW(ID(CALL));
    SHOW(NIL(NIL(42)));
    SHOW(CAT(a,b));
    SHOW(XCAT(a,b));
    SHOW(XCAT(1,XCAT(2,3)));
    SHOW(TWICE(INC,5));
    SHOW(NOARGS());
    SHOW(ID(ID)(3));
    SHOW(ID(ID(ID(3))));
    SHOW(SWAP((1,2),[3]));
    SHOW(a1);
    SHOW(foo);
    SHOW(CAT(f,oo));
    SHOW(DEFER);
    SHOW(ID(NOARGS)());
    SHOW(ADD(ADD(1,2),ADD(3,4)));
    SHOW(ID(self) self);
    /* function-like name without a parenthesis is not a call */
    printf("%d\n", obj);
    /* the inner name is not replaced again */
    printf("%d %d\n", fn(2), (fn)(2));
    /* an invocation spread over lines */
    total = ADD (
        1,
        /* comment, with comma */
        2
    )
    ;
    printf("%d\n", total);
#undef obj
    printf("%d\n", obj);
    return 0;
}
