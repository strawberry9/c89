# math_sincosl.s
# double __math_slow_sin(double x);
# double __math_slow_cos(double x);
#
# fsin and fcos are accurate to the last bit or so of extended precision for
# arguments up to pi/4; larger ones are reduced by __math_rem.

	.text
	.globl __math_slow_cos
	.type __math_slow_cos, @function
__math_slow_cos:
	movq %xmm0, %rax
	btrq $63, %rax
	movq $0x3fe921fb54442d18, %rdx	# pi/4, rounded down
	cmpq %rdx, %rax
	ja 1f
	movsd %xmm0, -8(%rsp)
	fldl -8(%rsp)
	fcos
	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
1:	movq $0x7ff0000000000000, %rdx
	cmpq %rdx, %rax
	jae __math_invalid
	call __math_rem
	incl %eax			# cos x = sin(x + pi/2)
	jmp quadrant
	.size __math_slow_cos, .-__math_slow_cos

	.globl __math_slow_sin
	.type __math_slow_sin, @function
__math_slow_sin:
	movq %xmm0, %rax
	btrq $63, %rax
	movq $0x3fe921fb54442d18, %rdx
	cmpq %rdx, %rax
	ja 1f
	movsd %xmm0, -8(%rsp)
	fldl -8(%rsp)
	fsin
	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
1:	movq $0x7ff0000000000000, %rdx
	cmpq %rdx, %rax
	jae __math_invalid
	call __math_rem

quadrant:				# sin(eax * pi/2 + st0)
	testb $1, %al
	jnz 2f
	fsin
	jmp 3f
2:	fcos
3:	testb $2, %al
	jz 4f
	fchs
4:	fstpl -8(%rsp)
	movsd -8(%rsp), %xmm0
	ret
	.size __math_slow_sin, .-__math_slow_sin

	.section .note.GNU-stack,"",@progbits
