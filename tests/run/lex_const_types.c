/* Types of integer, floating, character and enumeration constants.
   The type is observed through sizeof and signedness. */
#include <stdio.h>
#define SGN(e) (((e) * 0 - 1) < 0 ? "signed" : "unsigned")
#define T(e) printf("%s: %d %s\n", #e, (int)sizeof(e), SGN(e))
enum e { E0, E1 = -1 };
int main(void)
{
    T(0); T(1); T(1u); T(1U); T(1l); T(1L); T(1ul); T(1LU); T(1Lu); T(1uL);
    T(2147483647);
    T(2147483648);              /* long */
    T(4294967295);              /* long: decimal never becomes unsigned int */
    T(4294967296);
    T(9223372036854775807);
    T(9223372036854775808);     /* unsigned long in C89 only */
    T(18446744073709551615);
    T(0x7fffffff);
    T(0x80000000);              /* unsigned int */
    T(0xFFFFFFFF);
    T(0x100000000);
    T(0x7fffffffffffffff);
    T(0x8000000000000000);      /* unsigned long */
    T(0xffffffffffffffff);
    T(017777777777);
    T(020000000000);
    T(037777777777);
    T(040000000000);
    T(01777777777777777777777);
    T(4294967295u);
    T(4294967296u);
    T(0x80000000L);
    T(0x8000000000000000L);
    T(-2147483648);
    T('a'); T('\0'); T(E0); T(E1);
    T((enum e)0 + 0);
    T(sizeof(int));
    printf("%d %d %d\n", (int)sizeof(1.0), (int)sizeof(1.0f), (int)sizeof(1.0L));
    printf("%d %d %d\n", (int)sizeof(1e1), (int)sizeof(.5F), (int)sizeof(5.l));
    printf("%d\n", 2147483648 > -1);
    printf("%d\n", 0x80000000 > -1);
    printf("%lu %lu\n", 0xffffffffffffffff, 01777777777777777777777);
    printf("%d %d %d\n", 0777, 0xAbC, 00);
    printf("%d\n", -1 < 1u);
    return 0;
}
