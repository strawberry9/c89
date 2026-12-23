# Signal handlers return here.
	.text
	.globl	__sigreturn
	.type	__sigreturn, @function
__sigreturn:
	movl	$15, %eax
	syscall
	hlt
	.size	__sigreturn, .-__sigreturn
	.section .note.GNU-stack,"",@progbits
