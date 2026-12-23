# math_ceil.s
# double ceil(double x);
#
# Truncate, then add 1 if that went down.

	.section .rodata
	.align 8
one:	.double 1.0

	.text
	.globl ceil
	.type ceil, @function
ceil:
	movq %xmm0, %rax
	movq %rax, %rcx
	btrq $63, %rax
	movq $0x4330000000000000, %rdx
	cmpq %rdx, %rax
	jae 1f				# |x| >= 2^52 is integral; or NaN
	cvttsd2siq %xmm0, %rax
	xorpd %xmm1, %xmm1
	cvtsi2sdq %rax, %xmm1		# t
	cmpnlesd %xmm1, %xmm0		# x > t
	movsd one(%rip), %xmm2
	andpd %xmm2, %xmm0
	addsd %xmm0, %xmm1
	shrq $63, %rcx			# a zero gets the sign of x
	shlq $63, %rcx
	movq %rcx, %xmm0
	orpd %xmm1, %xmm0
1:	ret
	.size ceil, .-ceil

	.section .note.GNU-stack,"",@progbits
