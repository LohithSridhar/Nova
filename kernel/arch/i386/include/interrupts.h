#pragma once
#include <stdint.h>
#include <stdbool.h>

/** @brief Enable maskable hardware interrupts. */
static inline void enable_interrupts() {
	__asm__ volatile ("sti");
}

/** @brief Disable maskable hardware interrupts. */
static inline void disable_interrupts() {
	__asm__ volatile ("cli");
}

/** 
 * @brief Read the current `EFLAGS` register.
 * @note Useful for saving interrupt state before disabling interrupts.
 * @return Current 32-bit `EFLAGS` value.
 */
static inline uint32_t read_flags() {
	uint32_t flags;
	__asm__ volatile ("pushfl\n\tpop %0\n\t":"=r" (flags)::"memory");
	return flags;
}

/** 
 * @brief Restore a saved `EFLAGS` register value.
 * @note Useful for saving interrupt state before disabling interrupts.
 * @param flags Saved 32-bit `EFLAGS` value to restore.
 */
static inline void write_flags(uint32_t flags) {
	__asm__ volatile ("push %0\n\tpopfl\n\t"::"r" (flags):"memory");
}

/**
 * @brief Halt the CPU until the next interrupt.
 * @note Never returns, but can be woken up by an interrupt.
 */
__attribute__((noreturn))
inline void halt(void) {
	__asm__ volatile ("hlt");
	__builtin_unreachable();
}

// TODO: Figure out if we're gonna remove this from the headers

/**
 * @brief Remap the master and slave PIC IRQs to new IDT vector offsets.
 * @param offset1 IDT vector offset for the master PIC (IRQs 0-7).
 * @param offset2 IDT vector offset for the slave PIC (IRQs 8-15).
 */
void pic_remap(int offset1, int offset2);

/** @brief Initialize and load the Interrupt Descriptor Table (IDT). */
void idt_init(void);

// interrupts.h - The (also arch-specific) header file for interrupts.c made to abstract the PIC away.