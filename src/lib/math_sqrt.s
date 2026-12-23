# math_sqrt.s
# double sqrt(double x);
# double __math_root(double x);	the same, without a check for errors

	.text
	.globl sqrt
	.type sqrt, @function
sqrt:
	xorpd %xmm1, %xmm1
	ucomisd %xmm1, %xmm0
	jb __math_invalid		# x < 0 or NaN
	sqrtsd %xmm0, %xmm0
	ret
	.size sqrt, .-sqrt

	.globl __math_root
	.type __math_root, @function
__math_root:
	sqrtsd %xmm0, %xmm0
	ret
	.size __math_root, .-__math_root

	.section .note.GNU-stack,"",@progbits
