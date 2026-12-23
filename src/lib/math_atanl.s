# math_atanl.s
# double __math_slow_atan(double x);

	.text
	.globl __math_slow_atan
	.type __math_slow_atan, @function
__math_slow_atan:
	movsd %xmm0, -8(%rsp)
	fldl -8(%rsp)
	fld1
	fpatan
	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
	.size __math_slow_atan, .-__math_slow_atan

	.section .note.GNU-stack,"",@progbits
