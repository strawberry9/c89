# math_asinl.s
# double __math_slow_asin(double x);	atan2(x, sqrt((1 - x)(1 + x)))
# double __math_slow_acos(double x);	atan2(sqrt((1 - x)(1 + x)), x)
#
# Near |x| = 1 the sums are exact, so the root has a small relative error.

	.text
	.globl __math_slow_asin
	.type __math_slow_asin, @function
__math_slow_asin:
	movq %xmm0, %rax
	btrq $63, %rax
	movq $0x3ff0000000000000, %rdx
	cmpq %rdx, %rax
	ja __math_invalid		# |x| > 1 or NaN
	call cofunction
	fpatan
	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
	.size __math_slow_asin, .-__math_slow_asin

	.globl __math_slow_acos
	.type __math_slow_acos, @function
__math_slow_acos:
	movq %xmm0, %rax
	btrq $63, %rax
	movq $0x3ff0000000000000, %rdx
	cmpq %rdx, %rax
	ja __math_invalid
	call cofunction
	fxch %st(1)
	fpatan
	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
	.size __math_slow_acos, .-__math_slow_acos

# st0 = sqrt((1 - x)(1 + x)), st1 = x
cofunction:
	movsd %xmm0, -8(%rsp)
	fldl -8(%rsp)
	fld1
	fsub %st(1), %st
	fld1
	fadd %st(2), %st
	fmulp %st, %st(1)
	fsqrt
	ret

	.section .note.GNU-stack,"",@progbits
