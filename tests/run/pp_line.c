/* #line, __LINE__, __FILE__, __DATE__, __TIME__, __STDC__ */
#include <stdio.h>
#include <string.h>
#define LINE __LINE__
#define ID(x) x
#define STR(x) #x
#define XSTR(x) STR(x)
#define NUM 500
#define WHERE 600 "macro.c"
int main(void)
{
    const char *d = __DATE__, *t = __TIME__;
    printf("%d %d %d\n", __LINE__, LINE, ID(__LINE__));
    printf("%s\n", XSTR(__LINE__));
#line 100
    printf("%d\n", __LINE__);
#line 200 "other.c"
    printf("%d %s\n", __LINE__, __FILE__);
#line NUM
    printf("%d %s\n", __LINE__, __FILE__);
#line WHERE
    printf("%d %s\n", __LINE__, __FILE__);
#line 32767
    printf("%d\n", __LINE__);
#line 10
    /* a comment
       of three
       lines */ printf("%d\n", __LINE__);
    "a\
b"; printf("%d\n", __LINE__);
    printf("%d\n", (int)strlen(d));
    printf("%d %d %d\n", (int)strlen(t), t[2] == ':', t[5] == ':');
    printf("%d %d\n", d[3] == ' ', d[6] == ' ');
    printf("%d\n", __STDC__);
#if __STDC__ != 1 || __LINE__ != 19
    puts("bad");
#endif
#ifdef __STDC_VERSION__
#if __STDC_VERSION__ > 199409L
    puts("bad __STDC_VERSION__");
#endif
#endif
    return 0;
}
