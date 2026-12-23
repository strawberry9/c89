/* sizeof on all operand forms; the operand is not evaluated. */
#include <stdio.h>
#define I(e) printf("%s = %lu\n", #e, (unsigned long)(e))
struct s { char a[10]; short b; struct { int x[3]; } in; } s, *ps; typedef char T[6]; extern int ext[]; int ext[7]; static int f(void) { puts("bad"); return 0; } static char *g(char (*a)[4], int b[2][3]) { I(sizeof a); I(sizeof *a); I(sizeof b); I(sizeof *b); I(sizeof **b); return 0; }
int main(void)
{
    int i = 1, a[5], m[2][3]; T t; char c = 'x', q[2][4]; double d; float fl;
    I(sizeof i++); I(sizeof f()); I(sizeof(i = 5)); I(i); I(sizeof a); I(sizeof(a)); I(sizeof a[0]); I(sizeof &a); I(sizeof &a[0]); I(sizeof(a + 0)); I(sizeof *a); I(sizeof m); I(sizeof m[0]); I(sizeof *m); I(sizeof **m); I(sizeof(m + 1)); I(sizeof *(m + 1));
    I(sizeof s); I(sizeof s.a); I(sizeof ps->a); I(sizeof ps->in); I(sizeof ps->in.x); I(sizeof ps->in.x[0]); I(sizeof *ps); I(sizeof ps); I(sizeof(T)); I(sizeof t);
    I(sizeof c); I(sizeof +c); I(sizeof(c + c)); I(sizeof -c); I(sizeof(char)); I(sizeof 'c'); I(sizeof "hello"); I(sizeof(d = 1)); I(sizeof(fl + 1)); I(sizeof(fl + 1.0)); I(sizeof (i ? c : c)); I(sizeof(c, d)); I(sizeof !d); I(sizeof ext); I(sizeof ext / sizeof ext[0]); I(sizeof sizeof i); I(sizeof(int) * 3); I(sizeof(int) - 5 > 0);
    I(sizeof(int[4])); I(sizeof(int (*)[4])); I(sizeof(struct s *[2])); I(sizeof(struct { char x; int y; })); I(sizeof (a)[1]); I(sizeof(T *)); I(sizeof(T[2])); g(q, m);
    return 0;
}
