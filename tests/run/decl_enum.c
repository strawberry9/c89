/* Enumerations. */
#include <stdio.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
enum a { A0, A1, A5 = 5, A6, ADUP = 5, ANEG = -3, AM2, AMAX = 2147483647, AMIN = -2147483647 - 1, ACHR = 'x', ASZ = sizeof(int) * 2, ACOND = A6 > 5 ? 100 : 200, ACAST = (int)3.9 };
enum { ANON1 = 1, ANON2 = ANON1 << 4 | 1 } anon = ANON2;
typedef enum { RED, GREEN, BLUE } color;
static const char *cname(color c) { switch (c) { case RED: return "red"; case GREEN: return "green"; case BLUE: return "blue"; } return "?"; }
static color next(color c) { return c == BLUE ? RED : c + 1; }
struct s { enum { IN1 = 41, IN2 } e; color c; enum a big; } s = { IN2, BLUE, AMIN };
static int arr[AMAX - 2147483640];
int main(void)
{
    enum a v = A1; enum a *p = &v; color c; int i;
    enum loc { L1 = ANON2 + 1, L2 }; enum loc l = L2; unsigned count[BLUE + 1] = { 0 };
    I(A0); I(A1); I(A5); I(A6); I(ADUP); I(ANEG); I(AM2); I(AMAX); I(AMIN); I(ACHR); I(ASZ); I(ACOND); I(ACAST);
    I(anon); I(sizeof(enum a)); I(sizeof A0); I(sizeof arr / sizeof arr[0]); I(s.e); I(s.c); I(s.big == AMIN); I(IN1); I(l);
    *p = A6; I(v); v++; I(v); v = 42; I(v); v = AMIN; I(v < 0); I(A0 - 1 < 0);
    for (i = 0, c = GREEN; i < 5; i++, c = next(c)) { printf("%s ", cname(c)); count[c]++; }
    printf("\n%u %u %u\n", count[RED], count[GREEN], count[BLUE]);
    I(c == GREEN || c == BLUE || c == RED); i = GREEN; I(i); I(BLUE * 2.5);
    return 0;
}
