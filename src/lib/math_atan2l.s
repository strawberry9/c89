# math_atan2l.s
# double __math_slow_atan2(double y, double x);
#
# fpatan handles all quadrants, zeros, infinities and NaNs as required. Only
# underflow to zero, for a tiny y / x, needs to be reported.

	.text
	.globl __math_slow_atan2
	.type __math_slow_atan2, @function
__math_slow_atan2:
	movsd %xmm0, -8(%rsp)
	fldl -8(%rsp)
	movsd %xmm1, -8(%rsp)
	fldl -8(%rsp)
	fpatan
	movq %xmm0, %rcx		# y
	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	movq %xmm0, %rax
	addq %rax, %rax			# without the sign
	jnz 1f
	addq %rcx, %rcx
	jz 1f
	movq %xmm1, %rax		# the exact result is 0 for infinite x
	shrq $52, %rax
	notl %eax
	testl $0x7ff, %eax
	jnz __math_erange
1:	ret
	.size __math_slow_atan2, .-__math_slow_atan2

	.section .note.GNU-stack,"",@progbits
