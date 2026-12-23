# math_floor.s
# double floor(double x);
#
# Truncate, then subtract 1 if that went up.

	.section .rodata
	.align 8
one:	.double 1.0

	.text
	.globl floor
	.type floor, @function
floor:
	movq %xmm0, %rax
	movq %rax, %rcx
	btrq $63, %rax
	movq $0x4330000000000000, %rdx
	cmpq %rdx, %rax
	jae 1f				# |x| >= 2^52 is integral; or NaN
	cvttsd2siq %xmm0, %rax
	xorpd %xmm1, %xmm1
	cvtsi2sdq %rax, %xmm1		# t
	cmpltsd %xmm1, %xmm0		# x < t
	movsd one(%rip), %xmm2
	andpd %xmm2, %xmm0
	subsd %xmm0, %xmm1
	shrq $63, %rcx			# a zero gets the sign of x
	shlq $63, %rcx
	movq %rcx, %xmm0
	orpd %xmm1, %xmm0
1:	ret
	.size floor, .-floor

	.section .note.GNU-stack,"",@progbits
