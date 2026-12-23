# math_tanl.s
# double __math_slow_tan(double x);

	.text
	.globl __math_slow_tan
	.type __math_slow_tan, @function
__math_slow_tan:
	movq %xmm0, %rax
	btrq $63, %rax
	movq $0x3fe921fb54442d18, %rdx	# pi/4, rounded down
	cmpq %rdx, %rax
	ja 1f
	movsd %xmm0, -8(%rsp)
	fldl -8(%rsp)
	xorl %eax, %eax
	jmp 2f
1:	movq $0x7ff0000000000000, %rdx
	cmpq %rdx, %rax
	jae __math_invalid
	call __math_rem
2:	fptan				# 1 tan(r)
	testb $1, %al
	jnz 3f
	fstp %st(0)
	jmp 4f
3:	fdiv %st(1), %st		# tan(r + pi/2) = -1 / tan r
	fstp %st(1)
	fchs
4:	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
	.size __math_slow_tan, .-__math_slow_tan

	.section .note.GNU-stack,"",@progbits
