/* The ## operator. */
#include <stdio.h>
#define P(a,b) a ## b
#define XP(a,b) P(a,b)
#define P3(a,b,c) a ## b ## c
#define STR(a) #a
#define XSTR(a) STR(a)
#define ONE 1
#define DECL(type, name, n) type name ## _ ## n = n
#define hash_hash # ## #
#define mkstr(a) # a
#define in_between(a) mkstr(a)
#define join(c, d) in_between(c hash_hash d)
#define FIELD(p, f) p ## f
#define OP(a, o1, o2, b) a o1 ## o2 b
#define ARG(x) x ## 1 + x
#define N 5
#define N1 50
#define LIT(x) L ## x
#define NAME printf
int main(void)
{
    int xy = 3, var12 = 9, x1 = 4;
    DECL(int, v, 7);
    char s[] = join(x, y);
    printf("%d %d %d\n", P(x,y), P(var,12), v_7);
    printf("%d %d\n", P(1,2) + 0, P3(1,1,2) - 100);
    printf("%d\n", XP(ONE,2));
    printf("%d %d\n", P(0,x1F), P3(1,2,3));
    printf("%g %g\n", P(1.5,e2), P3(1e,1,0));
    printf("%s\n", s);
    printf("%d %d %d\n", OP(1,<,<,4), OP(5,=,=,5), OP(1,&,&,0));
    OP(x1,+,=,2);
    printf("%d\n", x1);
    printf("%d\n", ARG(N));   /* N1 + 5 */
    printf("%d %d\n", (int)sizeof LIT('a'), (int)(sizeof LIT("ab") / sizeof LIT("a")[0]));
    P(pri,ntf)("%s\n", XSTR(P(N,1)));
    P(NA,ME)("macro name formed by pasting is replaced\n");
    return 0;
}
