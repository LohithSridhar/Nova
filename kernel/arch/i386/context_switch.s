.global context_switch

context_switch:
	movl 4(%esp), %eax    # old context pointer
	movl 8(%esp), %edx    # new context pointer

	# Save callee-save registers
	pushfl
	pushl %edi
	pushl %esi
	pushl %ebx
	pushl %ebp

	# Save current stack pointer to old context
	movl %esp, (%eax)

	# Switch stacks
	movl %edx, %esp

	# Load new callee-save registers
	popl %ebp
	popl %ebx
	popl %esi
	popl %edi
	popfl

	ret # Returns to saved EIP from new context

