/* Forms of #include. */
#include <stdio.h>
#include <string.h>
#include "guard.h"
#include "guard.h"
#include <sub/outer.h>
#define ANGLE <vers2.h>
#include ANGLE
#define QUOTED "inc/xlist.h"

enum {
#define X(name, val) e_##name = val,
#include QUOTED
    e_last
};
static const char *names[] = {
#define X(name, val) #name,
#include "xlist.h"
    0
};
int sum = 0
#define X(name, val) + val
#include "xlist.h"
;
#include <stdio.h>  /* standard headers may be included again */
#include <string.h>
#include <assert.h>
#define NDEBUG
#include <assert.h>
static int nd(void) { assert(0); return 3; }
#undef NDEBUG
#include <assert.h>
int main(void)
{
    const char *p;
    int i;
#ifdef GUARD_TWICE
    puts("guard worked");
#endif
    printf("%d %s\n", guard_count, INNER_WHERE);
    printf("%d\n", OUTER_LINE);
    p = strrchr(outer_file, '/');
    printf("%s\n", p ? p + 1 : outer_file);
    printf("%d %d %d %d\n", e_alpha, e_beta, e_gamma, e_last);
    for (i = 0; names[i]; i++)
        puts(names[i]);
    printf("%d %d\n", sum, VERS2_SEEN);
    assert(sum == 321);
    printf("%d\n", nd());
    return 0;
}
