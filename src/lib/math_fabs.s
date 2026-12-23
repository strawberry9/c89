# math_fabs.s
# double fabs(double x);

	.text
	.globl fabs
	.type fabs, @function
fabs:
	movq %xmm0, %rax
	btrq $63, %rax
	movq %rax, %xmm0
	ret
	.size fabs, .-fabs

	.section .note.GNU-stack,"",@progbits
