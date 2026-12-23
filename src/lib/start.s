# Program entry: the kernel leaves argc, argv and the environment on the
# stack.
	.text
	.globl	_start
	.type	_start, @function
_start:
	xorl	%ebp, %ebp
	movq	(%rsp), %rdi
	leaq	8(%rsp), %rsi
	leaq	8(%rsi,%rdi,8), %rdx
	movq	%rdx, __environ(%rip)
	andq	$-16, %rsp
	call	main
	movl	%eax, %edi
	call	exit
	hlt
	.size	_start, .-_start
	.section .note.GNU-stack,"",@progbits
