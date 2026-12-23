/* In C89 two slashes do not start a comment (compare annex on quiet changes). */
#include <stdio.h>
#define SLASH(a, b) a //* x */ b
int main(void)
{
    int a = 20, b = 5, n;
    n = a //* divide */ b
        ;
    printf("%d\n", n);
    printf("%d\n", SLASH(12, 4));
    n = 20 //**/ 10
        + 1;
    printf("%d\n", n);
    printf("%s\n", "// not a comment /* neither */");
    n = a /* one // two */ - b;
    printf("%d\n", n);
    n = a/ /**/b;
    printf("%d\n", n);
    return 0;
}
