.section .text
.extern irq_handler
.extern irq_handler
.extern isr_handler

# CPU Exceptions without an error code (we push a dummy one)
.macro ISR_NOERR num
.globl isr\num\()_handler
isr\num\()_handler:
	push $0
	push $\num
	jmp isr_common_stub
.endm

# CPU Exceptions with an error code
.macro ISR_ERR num
.globl isr\num\()_handler
isr\num\()_handler:
	push $\num
	jmp isr_common_stub
.endm

# Hardware IRQs (remapped by the PIC to IDT 32...47)
.macro IRQ_STUB num
.globl irq\num\()_handler
irq\num\()_handler:
	push $\num          # Push the specific IRQ/Interrupt number as an argument
	jmp irq_common_stub
.endm

ISR_NOERR 3
ISR_ERR 14

IRQ_STUB 0
IRQ_STUB 1

irq_common_stub:
	pusha # Save all general purpose registers
	mov 32(%esp), %eax # Grab the pushed IRQ number
	push %eax # cdecl first argument
	call irq_handler
	add $4, %esp
	popa # restore registers
	add $4, %esp
	iret

isr_common_stub:
	pusha # Save all general purpose registers
	mov 36(%esp), %eax # Grab the pushed error code
	push %eax # cdecl second argument
	mov 36(%esp), %eax # Grab the interrupt number
	push %eax # cdecl first argument
	call isr_handler
	add $8, %esp
	popa # restore registers
	add $8, %esp
	iret

# True Default/Fallback Handler (For unexpected exceptions or unhandled vectors)
.globl irq_default_handler
irq_default_handler:
	# If a completely unmapped interrupt fires, we might not know the vector
	# via the stack, so we halt safely.
	cli
.halt_forever:
	hlt
	jmp .halt_forever

# irq.s - This little macro-filled menace handles the assembly stub of interrupts.c's irq_handler.
