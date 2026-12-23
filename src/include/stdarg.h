/* <stdarg.h> - variable arguments (ISO 9899:1990 7.8) */
#ifndef __C89_STDARG_H
#define __C89_STDARG_H

typedef __builtin_va_list va_list;

#define va_start(__ap, __last) __builtin_va_start(__ap, __last)
#define va_arg(__ap, __type) __builtin_va_arg(__ap, __type)
#define va_end(__ap) __builtin_va_end(__ap)

#endif
