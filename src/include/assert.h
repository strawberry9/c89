/* <assert.h> - diagnostics (ISO 9899:1990 7.2) */
/* No include guard: each inclusion redefines assert according to NDEBUG. */

#ifndef __ASSERT_FAIL_DECLARED
#define __ASSERT_FAIL_DECLARED
extern void __assert_fail(const char *, const char *, unsigned int,
                          const char *);
#endif

#undef assert
#ifdef NDEBUG
#define assert(__e) ((void)0)
#else
/* A null function name makes glibc leave the function out of the message. */
#define assert(__e) \
    ((__e) ? (void)0 \
           : __assert_fail(#__e, __FILE__, __LINE__, (const char *)0))
#endif
