# math_logl.s
# double __math_slow_log(double x);
# double __math_slow_log10(double x);
#
# log_b(x) = log_b(2) log2(x). fyl2x would do for all x, but fyl2xp1 is made
# for arguments near 1, and x - 1 is exact there.

	.section .rodata
	.align 8
one:	.double 1.0
minus_infinity:
	.quad 0xfff0000000000000

	.text
	.globl __math_slow_log10
	.type __math_slow_log10, @function
__math_slow_log10:
	fldlg2
	jmp 1f
	.size __math_slow_log10, .-__math_slow_log10

	.globl __math_slow_log
	.type __math_slow_log, @function
__math_slow_log:
	fldln2
1:	xorpd %xmm1, %xmm1
	ucomisd %xmm1, %xmm0
	jbe 3f				# x <= 0 or NaN
	movq %xmm0, %rax
	movq $0x3fe8000000000000, %rdx	# is 0.75 <= x < 1.25?
	subq %rdx, %rax
	movq $0x000c000000000000, %rdx
	cmpq %rdx, %rax
	jb 2f
	movsd %xmm0, -8(%rsp)
	fldl -8(%rsp)
	fyl2x
	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
2:	subsd one(%rip), %xmm0
	movsd %xmm0, -8(%rsp)
	fldl -8(%rsp)
	fyl2xp1
	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
3:	fstp %st(0)
	jne __math_invalid		# x < 0
	jp __math_invalid		# NaN
	movsd minus_infinity(%rip), %xmm0
	jmp __math_erange
	.size __math_slow_log, .-__math_slow_log

	.section .note.GNU-stack,"",@progbits
