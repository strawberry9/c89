# math_rem.s - argument reduction for sin, cos and tan
#
# __math_rem: in   xmm0 = x, finite, |x| >= 1/2
#             out  st0 = r, |r| <= pi/4, and eax = n, with x = n pi/2 + r;
#                  n is right modulo 4
# It is called from assembly only and uses only caller-saved registers.
#
# Payne and Hanek's method: write |x| = m 2^e with a 53-bit integer m. In the
# product of m 2^e and 2/pi, those bits of 2/pi that only contribute multiples
# of 4 do not matter, so the product modulo 4 is computed in integers from the
# 192 bits that follow them. It has 2 integer and 190 fraction bits, with an
# error below 2^53 units in the last place, 2^-137. No double is closer to a
# multiple of pi/2 than 2^-61.5 (in units of pi/2; found with continued
# fractions), so at least 75 significant bits remain.

	.section .rodata
	.align 16
pio2:
	.quad 0xc90fdaa22168c235	# pi/2
	.word 0x3fff
	.align 8
two_over_pi:				# integer part, then 1216 fraction bits
	.quad 0
	.quad 0xa2f9836e4e441529, 0xfc2757d1f534ddc0, 0xdb6295993c439041
	.quad 0xfe5163abdebbc561, 0xb7246e3a424dd2e0, 0x06492eea09d1921c
	.quad 0xfe1deb1cb129a73e, 0xe88235f52ebb4484, 0xe99c7026b45f7e41
	.quad 0x3991d639835339f4, 0x9c845f8bbdf9283b, 0x1ff897ffde05980f
	.quad 0xef2f118b5a0a6d1f, 0x6d367ecf27cb09b7, 0x4f463f669e5fea2d
	.quad 0x7527bac7ebe5f17b, 0x3d0739f78a5292ea, 0x6bfb5fb11f8d5d08
	.quad 0x56033046fc7b6bab

	.text
	.globl __math_rem
	.type __math_rem, @function
__math_rem:
	movq %xmm0, %r10
	movq %r10, %rcx
	shrq $52, %rcx
	andl $0x7ff, %ecx		# biased exponent, e + 1075
	movq %r10, %rsi
	shlq $12, %rsi
	shrq $12, %rsi
	btsq $52, %rsi			# m

	# The window starts at the bit of weight 2^(1-e), which is bit
	# 63 + (e - 1) of the table, counting from the top.
	subl $1013, %ecx
	movl %ecx, %eax
	shrl $6, %eax
	leaq two_over_pi(%rip), %rdx
	leaq (%rdx,%rax,8), %rdx
	movq (%rdx), %r8
	movq 8(%rdx), %r9
	movq 16(%rdx), %rdi
	movq 24(%rdx), %rax
	shldq %cl, %r9, %r8
	shldq %cl, %rdi, %r9
	shldq %cl, %rax, %rdi		# r8:r9:rdi = window

	# r8:r9:rdi = m * window, modulo 2^192
	movq %rdi, %rax
	mulq %rsi
	movq %rax, %rdi
	movq %rdx, %rcx
	movq %r9, %rax
	mulq %rsi
	addq %rcx, %rax
	adcq $0, %rdx
	movq %rax, %r9
	imulq %rsi, %r8
	addq %rdx, %r8

	# Split it into n and a fraction, taking n for negative x too.
	movq %r8, %rax
	shrq $62, %rax
	shldq $2, %r9, %r8
	shldq $2, %rdi, %r9
	shlq $2, %rdi
	movq %r10, %r11			# r11: sign of r
	testq %r8, %r8
	jns 1f
	incl %eax			# from 1/2 up, round n up and
	notq %r8			# negate the fraction
	notq %r9
	negq %rdi
	cmc
	adcq $0, %r9
	adcq $0, %r8
	notq %r11
1:	testq %r10, %r10
	jns 2f
	negl %eax

	# Normalize the fraction and round it to 64 bits. As noted above, r8
	# is not zero.
2:	bsrq %r8, %rcx
	xorl $63, %ecx
	shldq %cl, %r9, %r8
	shldq %cl, %rdi, %r9
	negl %ecx
	addl $16382, %ecx		# exponent
	addq %r9, %r9
	adcq $0, %r8
	jnc 3f
	btsq $63, %r8
	incl %ecx
3:	shrq $63, %r11
	shll $15, %r11d
	orl %r11d, %ecx
	movq %r8, -16(%rsp)
	movw %cx, -8(%rsp)
	fldt -16(%rsp)
	fldt pio2(%rip)
	fmulp %st, %st(1)
	ret
	.size __math_rem, .-__math_rem

	.section .note.GNU-stack,"",@progbits
