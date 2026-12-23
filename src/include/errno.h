/* <errno.h> - errors (ISO 9899:1990 7.1.4) */
#ifndef __C89_ERRNO_H
#define __C89_ERRNO_H

extern int *__errno_location(void);

#define errno (*__errno_location())

#define EDOM 33
#define ERANGE 34

#endif
