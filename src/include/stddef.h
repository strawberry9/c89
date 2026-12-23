/* <stddef.h> - common definitions (ISO 9899:1990 7.1.6) */
#ifndef __C89_STDDEF_H
#define __C89_STDDEF_H

typedef long ptrdiff_t;

#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
typedef unsigned long size_t;
#endif

#ifndef __WCHAR_T_DEFINED
#define __WCHAR_T_DEFINED
typedef int wchar_t;
#endif

#ifndef NULL
#define NULL ((void *)0)
#endif

#define offsetof(__type, __member) \
    ((size_t)&(((__type *)0)->__member))

#endif
