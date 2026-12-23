/* assert.c - the failure half of assert() */
#include <stdio.h>
#include <stdlib.h>

void __assert_fail(const char *expr, const char *file, unsigned int line,
                   const char *func)
{
    fprintf(stderr, "%s:%u: %s%sAssertion `%s' failed.\n", file, line,
            func ? func : "", func ? ": " : "", expr);
    abort();
}
