/* Maximal munch, identifiers, operators without white space. */
#include <stdio.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
int _, __x1, aVeryLongIdentifierIndeedOne = 1, aVeryLongIdentifierIndeedTwo = 2;
struct s { int a; struct s *n; } v = { 5, &v };
int main(void)
{
    int a = 1, b = 2, *p = &a, E = 3, e1 = 4, L = 5, x = 0, u = 6;
    char c[3];
    I(a+++b); I(a);
    I(a---b); I(a);
    I(a- --b); I(b);
    I(a-+-b);
    I(b/ *p);
    I(a<<b>>a);
    I(a<b>a);
    I(a&&b); I(a& &b!=0);
    I(!!b); I(~~b); I(- -b);
    I(a?b:E); I(a ?b?e1:L:u);
    I(E+e1); I(1.e1); I(1.+E); I(x+0x1E); I(1.E1+1);
    I(v.n->n->a); I((&v)->a);
    I(sizeof c); I(sizeof(c)); I(sizeof c[0]); I(sizeof(char)*2);
    I(sizeof(a)+1); I(sizeof a+1);
    b=-1; I(b); b=*p; I(b); b=&*p==p; I(b);
    a^=3; I(a); a|=8; I(a); a%=7; I(a); a<<=2; I(a); a>>=1; I(a); a&=6; I(a);
    _ = 3; __x1 = _; I(__x1 * _);
    I(aVeryLongIdentifierIndeedOne + aVeryLongIdentifierIndeedTwo);
    {int If=1,For=2;if(If)For++;else For--;I(For);}
    return 0;
}
