# memcpy, memmove, memset and strlen: the functions worth writing by hand.
	.text
	.globl	memcpy
	.type	memcpy, @function
memcpy:
	movq	%rdi, %rax
	cmpq	$16, %rdx
	jb	.Lsmall
	cmpq	$1024, %rdx
	jae	.Lrep
	movups	-16(%rsi,%rdx), %xmm1	# the tail, which may overlap
	leaq	-16(%rdi,%rdx), %r8
.Lloop:	movups	(%rsi), %xmm0
	movups	%xmm0, (%rdi)
	addq	$16, %rsi
	addq	$16, %rdi
	cmpq	%r8, %rdi
	jb	.Lloop
	movups	%xmm1, (%r8)
	ret
.Lrep:	movq	%rdx, %rcx
	rep movsb
	ret
.Lsmall:
	cmpq	$8, %rdx
	jb	.Lunder8
	movq	(%rsi), %rcx
	movq	-8(%rsi,%rdx), %r8
	movq	%rcx, (%rdi)
	movq	%r8, -8(%rdi,%rdx)
	ret
.Lunder8:
	cmpq	$4, %rdx
	jb	.Lunder4
	movl	(%rsi), %ecx
	movl	-4(%rsi,%rdx), %r8d
	movl	%ecx, (%rdi)
	movl	%r8d, -4(%rdi,%rdx)
	ret
.Lunder4:
	testq	%rdx, %rdx
	je	.Ldone
.Lbyte:	movb	(%rsi), %cl
	movb	%cl, (%rdi)
	incq	%rsi
	incq	%rdi
	decq	%rdx
	jne	.Lbyte
.Ldone:	ret
	.size	memcpy, .-memcpy

	.globl	memmove
	.type	memmove, @function
memmove:
	movq	%rdi, %rcx
	subq	%rsi, %rcx
	cmpq	%rdx, %rcx		# dst - src >= n, unsigned:
	jae	.Lforward		# going forward is safe
	movq	%rdi, %rax
.Lback:	cmpq	$8, %rdx
	jb	.Lback1
	movq	-8(%rsi,%rdx), %rcx
	movq	%rcx, -8(%rdi,%rdx)
	subq	$8, %rdx
	jmp	.Lback
.Lback1:
	testq	%rdx, %rdx
	je	.Ldone
	movb	-1(%rsi,%rdx), %cl
	movb	%cl, -1(%rdi,%rdx)
	decq	%rdx
	jmp	.Lback1
.Lforward:
	movq	%rdi, %rax
	movq	%rsi, %rcx
	subq	%rdi, %rcx
	cmpq	%rdx, %rcx		# disjoint: memcpy will do
	jae	memcpy
.Lfwd8:	cmpq	$8, %rdx
	jb	.Lunder4
	movq	(%rsi), %rcx
	movq	%rcx, (%rdi)
	addq	$8, %rsi
	addq	$8, %rdi
	subq	$8, %rdx
	jmp	.Lfwd8
	.size	memmove, .-memmove

	.globl	memset
	.type	memset, @function
memset:
	movq	%rdi, %r8
	movzbl	%sil, %eax
	movabsq	$0x0101010101010101, %rcx
	imulq	%rcx, %rax
	cmpq	$16, %rdx
	jb	.Lset8
	cmpq	$1024, %rdx
	jae	.Lsetrep
	movq	%rax, %xmm0
	punpcklqdq %xmm0, %xmm0
	leaq	-16(%rdi,%rdx), %rcx
.Lset16:
	movups	%xmm0, (%rdi)
	addq	$16, %rdi
	cmpq	%rcx, %rdi
	jb	.Lset16
	movups	%xmm0, (%rcx)		# the tail, which may overlap
	movq	%r8, %rax
	ret
.Lset8:	cmpq	$8, %rdx
	jb	.Lset1
	movq	%rax, (%rdi)
	addq	$8, %rdi
	subq	$8, %rdx
	jmp	.Lset8
.Lset1:	testq	%rdx, %rdx
	je	.Lsetend
	movb	%al, (%rdi)
	incq	%rdi
	decq	%rdx
	jmp	.Lset1
.Lsetrep:
	movq	%rdx, %rcx
	rep stosb
.Lsetend:
	movq	%r8, %rax
	ret
	.size	memset, .-memset

	.globl	strlen
	.type	strlen, @function
strlen:
	movq	%rdi, %rax
	pxor	%xmm0, %xmm0
	andq	$-16, %rax		# aligned loads never cross a page
	movdqa	(%rax), %xmm1
	pcmpeqb	%xmm0, %xmm1
	pmovmskb %xmm1, %edx
	movl	%edi, %ecx
	andl	$15, %ecx
	shrl	%cl, %edx
	testl	%edx, %edx
	je	.Lnext
	bsfl	%edx, %eax
	ret
.Lnext:	addq	$16, %rax
	movdqa	(%rax), %xmm1
	pcmpeqb	%xmm0, %xmm1
	pmovmskb %xmm1, %edx
	testl	%edx, %edx
	je	.Lnext
	bsfl	%edx, %edx
	addq	%rdx, %rax
	subq	%rdi, %rax
	ret
	.size	strlen, .-strlen
	.section .note.GNU-stack,"",@progbits
