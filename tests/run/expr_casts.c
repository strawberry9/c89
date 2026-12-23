/* Casts: chains, void casts, casts in conditions and as operands. */
#include <stdio.h>
#define I(e) printf("%s = %ld\n", #e, (long)(e))
static int calls; static int side(void) { return ++calls; }
int main(void)
{
    int i = 0x12345678; double d = 300.7; char buf[8] = "abcdefg"; void *v = buf; const char *cc = buf; unsigned char uc = 0x80;
    I((char)i); I((unsigned char)i); I((short)i); I((unsigned char)(char)-1); I((int)(char)(int)d);
    I((unsigned char)(signed char)uc); I((signed char)uc); I((unsigned)(signed char)uc); I((unsigned long)(int)-1); I((unsigned long)(unsigned)-1);
    I(*((char *)v + 2)); I(((char *)v)[3]); I(*(char *)cc); I(((const unsigned char *)v)[1]);
    I((char)i == 0x78); I(!(char)0x100); I((char)0x100 || 0); I((unsigned char)-1 == 255); I(-(char)5); I(~(unsigned char)0); I((char)65 + (char)1);
    I(sizeof((char)1) + 1); I((int)sizeof(char)); I((float)1 / 3 == (float)(1.0 / 3)); I((float)16777217 == 16777216.0f); I((int)(float)16777217);
    I((double)(float)0.1 == 0.1); I((int)'a'); I((char)1.9); I((int)-1.9); I((long)(void *)0);
    (void)side(); (void)(side(), side()); (void)0; (void)i; I(calls);
    if ((char)0x100) puts("bad"); else puts("truncated before the test"); while ((unsigned char)i) i = 0x100; I(i);
    { int (*fp)(void) = side; void (*vp)(void) = (void (*)(void))fp; I(((int (*)(void))vp)()); (*(int (*)(void))vp)(); I(calls); }
    { long l = (long)&buf[3]; I(*(char *)l); I((char *)l - buf); }
    return 0;
}
