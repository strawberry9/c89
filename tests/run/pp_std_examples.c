/* The examples of 6.8.3.5. */
#include <stdio.h>
#include <string.h>

/* the examples expand to calls of these */
static int y = 7, z[1] = { 3 };
static int f(int a) { return a + 100; }
static int t(int a) { return a * 1000; }
static int m(int a, int b) { return a * 16 + b * 4; }

#define x 3
#define f(a) f(x * (a))
#undef x
#define x 2
#define g f
#define z z[0]
#define h g(~
#define m(a) a(w)
#define w 0,1
#define t(a) a

static void ex3(void)
{
    int r;
    r =
f(y+1) + f(f(z)) % t(t(g)(0) + t)(1);
    /* f(2 * (y+1)) + f(2 * (f(2 * (z[0])))) % f(2 * (0)) + t(1); */
    printf("%d\n", r);
    r =
g(x+(3,4)-w) | h 5) & m
        (f)^m(m);
    /* f(2 * (2+(3,4)-0,1)) | f(2 * (~ 5)) & f(2 * (0,1))^m(0,1); */
    printf("%d\n", r);
}
#undef x
#undef f
#undef g
#undef z
#undef h
#undef m
#undef w
#undef t

#define str(s) # s
#define xstr(s) str(s)
#define debug(s, t) printf("x" # s "= %d, x" # t "= %s", \
               x ## s, x ## t)
#define INCFILE(n) vers ## n
#define glue(a, b) a ## b
#define xglue(a, b) glue(a, b)
#define HIGHLOW "hello"
#define LOW LOW ", world"

#include xstr(INCFILE(2).h)

static void ex4(void)
{
    int x1 = 11;
    const char *x2 = "two";
    debug(1, 2);
    putchar('\n');
    fputs(str(strncmp("abc\0d", "abc", '\4') /* this goes away */
        == 0) str(: @\n), stdout);
    puts(glue(HIGH, LOW));
    puts(xglue(HIGH, LOW) "!");
    printf("%d\n", VERS2_SEEN);
}

/* valid redefinitions */
#define OBJ_LIKE (1-1)
#define OBJ_LIKE /* white space */ (1-1) /* other */
#define FTN_LIKE(a) ( a )
#define FTN_LIKE( a )( /* note the white space */ \
                       a /* other stuff on this line
                       */ )

#define TABSIZE 100
int table[TABSIZE];
#define max(a, b) ((a) > (b) ? (a) : (b))

int main(void)
{
    ex3();
    ex4();
    printf("%d %d\n", OBJ_LIKE, FTN_LIKE(5));
    printf("%d %d\n", (int)(sizeof table / sizeof table[0]), max(3, 7));
    return 0;
}
