/* Comments, tokens gluing, macros named like library functions and keywords. */
#include <stdio.h>
#include <ctype.h>
#include <string.h>
#define NEG(x) -x
#define PLUS +
#define EMPTY
#define BEGIN {
#define END }
#define forever for (;;)
#define square(x) ((x) * (x))
#define putit(x) (putit_count++, x)
#define COMMA ,
#define LPAREN (
#define PAIR(a, b) a - b
#define ID(x) x
#define PP PAIR LPAREN 9 COMMA 4 )
#define unless(c) if (!(c))
#define STMT(x) do { x; } while (0)
#define const
static int putit_count;
static const int not_const = 1;
#undef const
#undef toupper
static int k(int EMPTY a EMPTY) BEGIN return a; END
int main(void)
{
    int a = 5, n = 0;
    /* tokens from replacement never glue to their neighbours */
    printf("%d\n", -NEG(a));
    printf("%d\n", PLUS PLUS a);
    printf("%d\n", +PLUS a);
    printf("%d\n", a);
    printf("%d\n", 1 -EMPTY- 1);
    printf("%d\n", a+++1);
    printf("%d\n", a--- 1);
    forever { if (++n == 4) break; }
    printf("%d %d\n", n, square(n + 1));
    n += putit(3); n += putit(4); n -= 7; printf("%d %d\n", putit(5), n); printf("%d\n", putit_count);
    printf("%d\n", ID(PP));
    unless (n == 3) puts("unless");
    if (n) STMT(n = 0; n++); else STMT(n = 9);
    printf("%d\n", n);
    not_const = 8;
    printf("%d %d\n", not_const, k(6));
    printf("%d %c\n", toupper('a') == 'A', (toupper)('q'));
    printf("%d\n", (int)(strlen)("four"));
    printf("a/*b*/c\n"); /* " */ printf("%c\n", '"'); /* ' */
    printf("%d\n", 3/* no space */-/**/1);
    /* / * / ** /* an opener inside is ignored */
    printf("%d\n", 0xe +1);
    return 0;
}
