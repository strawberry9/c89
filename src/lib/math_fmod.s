# math_fmod.s
# double fmod(double x, double y);
#
# fprem subtracts multiples of y from x without error, reducing the exponent
# by up to 63 at a time; the flag C2 says that there is more to do. The result
# is exact also as a double.

	.text
	.globl fmod
	.type fmod, @function
fmod:
	xorpd %xmm2, %xmm2
	ucomisd %xmm2, %xmm1
	jp 3f				# y is NaN
	je __math_invalid		# y == 0
	movq %xmm0, %rax
	shrq $52, %rax
	notl %eax
	testl $0x7ff, %eax
	jz __math_invalid		# x is infinite or NaN
	movsd %xmm1, -8(%rsp)
	fldl -8(%rsp)
	movsd %xmm0, -8(%rsp)
	fldl -8(%rsp)
2:	fprem
	fnstsw %ax
	testb $4, %ah
	jnz 2b
	fstp %st(1)
	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
3:	addsd %xmm1, %xmm0
	ret
	.size fmod, .-fmod

	.section .note.GNU-stack,"",@progbits
