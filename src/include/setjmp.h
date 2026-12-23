/* <setjmp.h> - non-local jumps (ISO 9899:1990 7.6) */
#ifndef __C89_SETJMP_H
#define __C89_SETJMP_H

/* glibc x86-64 layout: registers, mask-saved flag, 1024-bit signal mask. */
struct __jmp_buf_tag {
    long __jmpbuf[8];
    int __mask_was_saved;
    unsigned long __saved_mask[16];
};

typedef struct __jmp_buf_tag jmp_buf[1];

extern int _setjmp(struct __jmp_buf_tag *);
extern void longjmp(struct __jmp_buf_tag *, int);

#define setjmp(__env) _setjmp(__env)

#endif
