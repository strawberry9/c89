/* Non-constant initializers of automatic objects, re-initialization, jumps past initializers. */
#include <stdio.h>
#include <string.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
struct s { int a; char b[6]; double c; } gs = { 4, "glob", 1.5 }; static struct s mk(int a) { struct s r; r.a = a; strcpy(r.b, "made"); r.c = a / 2.0; return r; }
union u { int i; float f; };
static int fact(int n) { int m = n; int r = n < 2 ? 1 : m * fact(n - 1); return r; }
int main(void)
{
    int i, a = 5, b = a * 2, *p = &b, c = { 3 }; struct s s1 = gs, s2 = mk(9), *ps = &s1, s3 = *ps, s4 = a > 3 ? s2 : gs, s5 = (a++, s2); union u u1, u2; char *q = "str" + 1, ch = q[0]; unsigned char uc = b * 30; float f = a; int t = f / 4;
    u1.i = 3; u2 = u1; (void)u2;
    I(a); I(b); I(*p); I(c); I(s1.a); I(s2.a); I(s3.c * 2); I(s4.a); I(s5.c * 2); puts(s4.b); puts(s3.b); I(ch); I(uc); I(t);
    for (i = 0; i < 3; i++) { int arr[4] = { 1, 2 }; char str[8] = "ab"; int plain = i * 2; struct s z = { 7 }; arr[3] += i; arr[0]++; str[2] = 'c'; str[i + 3] = 'd'; plain++; z.a += arr[3]; z.b[i] = 'x'; printf("%d %d %d %s %d %d %d\n", arr[0], arr[2], arr[3], str, plain, z.a, z.b[1] == 'x'); }
    goto in; { int skipped = 5; in: skipped = 6; I(skipped); }
    switch (3) { int hidden; case 3: hidden = 4; I(hidden); }
    I(fact(6)); { int x = sizeof x, y = x + 1; I(y); }
    return 0;
}
