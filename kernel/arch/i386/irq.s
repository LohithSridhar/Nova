.section .text
.extern irq_handler

.altmacro
.macro IRQ_STUB num
.globl irq\num\()_handler
irq\num\()_handler:
	pusha               # Save all general-purpose registers
	push $\num          # Push the specific IRQ/Interrupt number as an argument
	call irq_handler    # Call your C function
	add $4, %esp        # Clean up the pushed argument from the stack

	popa                # Restore registers
	iret                # Return from interrupt
.endm

# This is stupid.
.macro GENERATE_STUB current_i
	IRQ_STUB %current_i
.endm

.set i, 0
.rept 48 
	GENERATE_STUB i
	.set i, i + 1
.endr

.noaltmacro

# 3. True Default/Fallback Handler (For unexpected exceptions or unhandled vectors)
.globl irq_default_handler
irq_default_handler:
	# If a completely unmapped interrupt fires, we might not know the vector
	# via the stack, so we halt safely.
	cli
.halt_forever:
	hlt
	jmp .halt_forever

# irq.s - This little macro-filled menace handles the assembly stub of interrupts.c's irq_handler.
