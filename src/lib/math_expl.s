# math_expl.s - exponential functions in extended precision
#
# With n = x / ln 2 rounded to an integer and r = x - n ln 2,
#     e^x = 2^n 2^(r log2 e),
# and f2xm1 computes 2^f - 1 for |f| <= 1. For r to keep 64 good bits, ln 2 is
# split into a part of 53 bits, whose product with n is exact (n has at most
# 11 bits), and a remainder.

	.section .rodata
	.align 16
minus_ln2_lo:
	.quad 0xd5e4f1d9cc01f97b
	.word 0xbfc7
	.align 8
minus_ln2_hi:
	.quad 0xbfe62e42fefa39ef

	.text

# In:  st0 = x, st1 = t, which is small.
# Out: st0 = 2^f - 1, st1 = n, where x + t = (n + f) ln 2.
reduce:
	fldl2e
	fmul %st(1), %st
	frndint				# n x t
	fldl minus_ln2_hi(%rip)
	fmul %st(1), %st
	faddp %st, %st(2)		# n x-n*hi t
	fldt minus_ln2_lo(%rip)
	fmul %st(1), %st
	faddp %st, %st(3)		# n x-n*hi t-n*lo
	fxch %st(1)
	faddp %st, %st(2)		# n r
	fxch %st(1)
	fldl2e
	fmulp %st, %st(1)
	f2xm1
	ret

# long double __math_expl(long double x, long double t);
	.globl __math_expl
	.type __math_expl, @function
__math_expl:
	fldt 24(%rsp)
	fldt 8(%rsp)
	call reduce
	fld1
	faddp %st, %st(1)
	fscale
	fstp %st(1)
	ret
	.size __math_expl, .-__math_expl

# long double __math_expm1l(long double x);
# 2^n (2^f - 1) + (2^n - 1), which is accurate for small x too, where n = 0.
	.globl __math_expm1l
	.type __math_expm1l, @function
__math_expm1l:
	fldz
	fldt 8(%rsp)
	call reduce
	fscale				# 2^n(2^f-1) n
	fxch %st(1)
	fld1
	fscale
	fstp %st(1)			# 2^n 2^n(2^f-1)
	fld1
	fchs
	faddp %st, %st(1)
	faddp %st, %st(1)
	ret
	.size __math_expm1l, .-__math_expm1l

# long double __math_exp2l(long double x);
	.globl __math_exp2l
	.type __math_exp2l, @function
__math_exp2l:
	fldt 8(%rsp)
	fld %st(0)
	frndint
	fxch %st(1)
	fsub %st(1), %st		# x-n n
	f2xm1
	fld1
	faddp %st, %st(1)
	fscale
	fstp %st(1)
	ret
	.size __math_exp2l, .-__math_exp2l

	.section .note.GNU-stack,"",@progbits
