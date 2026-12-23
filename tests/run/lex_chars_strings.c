/* Character constants, escapes, string concatenation. */
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#define I(e) printf("%s = %ld\n", #e, (long)(e))
static void dump(const char *p, int n)
{
    int i;
    for (i = 0; i < n; i++) printf("%d ", p[i]);
    putchar('\n');
}
static char big[] = "one" " " "two"
    " three";
static wchar_t wide[] = L"ab" L"\x1234" L"\377";
int main(void)
{
    char split[] = "\x41" "1" "\1012" "\08";
    I('\a'); I('\b'); I('\f'); I('\n'); I('\r'); I('\t'); I('\v');
    I('\\'); I('\''); I('\"'); I('"'); I('\?'); I('?');
    I('\0'); I('\7'); I('\101'); I('\x41'); I('\x4a'); I('\x4A');
    I('\377'); I('\xff'); I('\200'); I('\x7f');
    I('\1' + '\12' + '\123');
    dump(split, sizeof split);
    dump("a\0b", sizeof "a\0b");
    dump("\1234", sizeof "\1234");
    dump("", sizeof "");
    puts(big);
    I(sizeof big);
    I(sizeof("abc" "def"));
    I(sizeof L"abc" / sizeof(wchar_t));
    I(sizeof wide / sizeof wide[0]);
    I(wide[0]); I(wide[2]); I(wide[3]); I(wide[4]);
    I(L'a'); I(L'\0'); I(L'\xffff'); I(L'\377');
    I("hello"[1]); I(1["hello"]); I(*"hello"); I(*("hello" + 4));
    I(strlen("a" "" "b"));
    I("abc" == 0);
    printf("%s", "tab\there\\ \"quoted\" \x25 done\n");
    return 0;
}
