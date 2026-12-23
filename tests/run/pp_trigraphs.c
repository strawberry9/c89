/* Trigraphs and line splicing. */
??=include <stdio.h>
#define STR(x) ??=x
#define CAT(a,b) a??=??=b
int main(void)
??<
    int a??(3??) = ??< 1, 2, 3 ??>;
    int x = 6;
    char s[] = "??(??)??<??>??=??/??/??'??!??-";
    char t[] = "?? ??? ??a ??" "( ????( ?\?/";
    int long??/
name = 5;
    puts(s);
    puts(t);
    printf("%d\n", a??(1??) ??' 7);
    printf("%d\n", x ??! 1);
    printf("%d\n", (x ??!??! 0) + ??-0);
    x ??'= 3;
    x ??!= 8;
    printf("%d\n", x);
    printf("%s %d\n", STR(a ??( b), CAT(1,2));
    printf("%d\n", '??/n' == 10);
    printf("%d\n", '??'' == '^');
    printf("%d\n", longname);
    pri\
ntf("spl\
iced %d\n", 1\
2\
3);
    x +\
= 1; /\
* a comment with a spliced opener *\
/ printf("%d\n", x);
#def\
ine M(a) a + \
    a
    printf("%d\n", M(\
4));
    return 0;
??>
