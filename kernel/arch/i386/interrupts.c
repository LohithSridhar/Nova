#include <arch/interrupts.h>
#include <arch/io.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdio.h>
#include <drivers/timer.h>
#include <drivers/keyboard.h>
#include <kernel/kernel_init.h>
#include <kernel/neutrino.h>
#include <kernel/scheduler.h>

#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1

#define IDT_ENTRIES 256
#define ICW1_INIT    0x10
#define ICW1_ICW4    0x01
#define ICW4_8086    0x01

void pic_remap(int offset1, int offset2) {
	uint8_t a1 = inb(PIC1_DATA);
	uint8_t a2 = inb(PIC2_DATA);

	outb(PIC1_COMMAND, ICW1_INIT | ICW1_ICW4);
	outb(PIC2_COMMAND, ICW1_INIT | ICW1_ICW4);

	outb(PIC1_DATA, offset1);
	outb(PIC2_DATA, offset2);

	outb(PIC1_DATA, 4);  // Tell Master PIC about slave at IRQ2
	outb(PIC2_DATA, 2);  // Tell Slave PIC its cascade identity

	outb(PIC1_DATA, ICW4_8086);
	outb(PIC2_DATA, ICW4_8086);

	outb(PIC1_DATA, a1); // restore saved masks
	outb(PIC2_DATA, a2);
}

// IDT structures
struct idt_entry {
	uint16_t offset_low;
	uint16_t selector;
	uint8_t  zero;
	uint8_t  flags;
	uint16_t offset_high;
} __attribute__((packed));

struct idt_ptr {
	uint16_t limit;
	uint32_t base;
} __attribute__((packed));

__attribute__((section(".idt"), aligned(16)))
struct idt_entry idt[IDT_ENTRIES];

struct idt_ptr idt_ptr;

extern void irq0_handler(void);
extern void irq1_handler(void);
extern void isr3_handler(void);
extern void isr14_handler(void);
extern void irq_default_handler(void);
extern void keyboard_interrupt(void);

static inline void idt_load(void* idt_ptr) {
    __asm__ volatile ("lidt (%0)" : : "r"(idt_ptr) : "memory");
}

void irq_handler(int irq_num) {
	if (irq_num >= 8) outb(0xA0, 0x20);
	if (irq_num == 0 || irq_num == 1) outb(0x20, 0x20); // This needs to be here, as a thread switch before this would lead to interupts being disabled
	switch (irq_num) {
		case 0:
			timer_interrupt();
			break;
		case 1:
			keyboard_interrupt();
			break;
		default:
			printf("UNKNOWN INTERRUPT (NUMBER 0x%X)", irq_num);
			__stack_chk_fail();
	}
}

void isr_handler(int irq_num, uint32_t error_code) {
	// Software exceptions don't need PIC switches.
	switch (irq_num) {
		case 3:
			if (in_a_breakpoint() && !currently_in_a_breakpoint()) {
				create_kernel_thread(enter_neutrino, "neutrino", 0); // This will automatically put it as
				// next-in-line for our scheduler due to a little hack in the scheduler
			} else {
				printf("UNHANDLED EXCEPTION/INTERRUPT: 0x%X\n", irq_num);
				__stack_chk_fail(); // SSP Calls the Debugger for some reason?
			}
			break;
		case 14: {
			uint32_t cr2;
			asm volatile("mov %%cr2, %0" : "=r"(cr2));
			printf("\e[91m\nPAGE FAULT at 0x%08X (err=0x%X: %s, %s, %s)", cr2, error_code, (error_code & 0x1) ?
			"protection" : "not-present", (error_code & 0x2) ? "write" : "read", (error_code & 0x4) ? "user" :
			"kernel");
			abort("Page Fault");
		}
		default:
			printf("UNKNOWN INTERRUPT (NUMBER 0x%X)", irq_num);
			__stack_chk_fail();
	}
}

// IDT setup
static void idt_set_gate(int num, uint32_t base, uint16_t sel, uint8_t flags) {
	idt[num].offset_low  = base & 0xFFFF;
	idt[num].selector    = sel;
	idt[num].zero        = 0;
	idt[num].flags       = flags;
	idt[num].offset_high = (base >> 16) & 0xFFFF;
}

void idt_init(void) {
	idt_ptr.limit = sizeof(struct idt_entry) * IDT_ENTRIES - 1;
	idt_ptr.base  = (uint32_t)&idt;

	// Set all entries to default handler
	for (int i = 0; i < IDT_ENTRIES; i++)
		idt_set_gate(i, (uint32_t)irq_default_handler, 0x08, 0x8E);

	// Set IRQ0 (timer) and IRQ1 (keyboard) to their handlers
	idt_set_gate(32, (uint32_t)irq0_handler, 0x08, 0x8E);
	idt_set_gate(33, (uint32_t)irq1_handler, 0x08, 0x8E);
	idt_set_gate(3, (uint32_t)isr3_handler, 0x08, 0x8E);
	idt_set_gate(14, (uint32_t)isr14_handler, 0x08, 0x8E);

	idt_load(&idt_ptr); // Assembly: lidt [idt_ptr]
}

// interrupts.c - The file responsible for handling interrupts on the x86 system (32-bit). It utilises the Master and Slave
// PIC (Currently only the Master) to handle the timer and keyboard, and a special software interrupt handler for the IKD.