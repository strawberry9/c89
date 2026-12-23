/* The # operator: spacing, quotes and escapes. */
#include <stdio.h>
#define S(x) #x
#define XS(x) S(x)
#define S2(a,b) #a "|" #b
#define EMPTYSTR(x) "[" #x "]"
#define VAL 10
int main(void)
{
    puts(S(a+b));
    puts(S(  a  +   b  ));
    puts(S(a /* comment */ + /* another
        one */ b));
    puts(S("quoted \n string"));
    puts(S('"' '\'' '\\' "\\"));
    puts(S("a" 'b' \n));
    puts(S(VAL));
    puts(XS(VAL));
    puts(S((a,b))
         "");
    puts(S2(x y,z));
    puts(S2( 1.5e+3 , .5.. ));
    puts(S(new
line));
    puts(S(L"wide" L'c'));
    puts(S(@ `));
    puts(EMPTYSTR( spaced   out ));
    printf("%s %d\n", S(100%), (int)sizeof S(abc));
    puts(S(+ + ++ +++ - -> ->* << <<= ... ##));
    puts(S(#define));
    return 0;
}
