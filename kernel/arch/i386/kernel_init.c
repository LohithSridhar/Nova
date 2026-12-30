#include <stdlib.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/osname.h>
#include <drivers/console.h>
#include <drivers/keyboard.h>
#include <drivers/timer.h>
#include <arch/io.h>
#include <arch/interrupts.h>
#include <arch/multiboot.h>
#include <kernel/paging.h>
#include <kernel/scheduler.h>
#include <kernel/kernel_init.h>
#include <kernel/params.h>
#include <kernel/boot_info.h>

static bool in_breakpoint = false;
bool currently_in_breakpoint = false;

static inline void set_kernel_stack(void) {
	__asm__ volatile ("movl %0, %%esp" : : "r"(KERNEL_STACK_TOP) : );
}

// GDT structures
struct gdt_entry {
	uint16_t limit_low;
	uint16_t base_low;
	uint8_t  base_middle;
	uint8_t  access;
	uint8_t  granularity;
	uint8_t  base_high;
} __attribute__((packed));

struct gdt_ptr {
	uint16_t limit;
	uint32_t base;
} __attribute__((packed));

// TSS (for privilege stack switch, required for safe interrupt/trap handling)
struct tss_entry {
	uint32_t prev_tss;
	uint32_t esp0;
	uint32_t ss0;
	uint32_t unused1[23];
} __attribute__((packed, aligned(16)));

// Place GDT and TSS in their own sections (update your linker!)
// Example linker script lines:
// .gdt  : { *(.gdt)  }  /* address set with . = ALIGN(0x1000); before */
// .tss  : { *(.tss)  }
__attribute__((section(".gdt"), aligned(16)))
struct gdt_entry gdt[GDT_ENTRIES];

__attribute__((section(".tss"), aligned(16)))
struct tss_entry tss;

struct gdt_ptr gdtp;

// External assembly hooks
extern void gdt_flush(void *gdt_ptr);
extern void tss_flush(uint16_t tss_selector); // if not inline, otherwise see below

// GDT setup helpers
static void gdt_set_entry(int num, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran) {
	gdt[num].base_low     = base & 0xFFFF;
	gdt[num].base_middle  = (base >> 16) & 0xFF;
	gdt[num].base_high    = (base >> 24) & 0xFF;
	gdt[num].limit_low    = limit & 0xFFFF;
	gdt[num].granularity  = ((limit >> 16) & 0x0F) | (gran & 0xF0);
	gdt[num].access       = access;
}

// TSS GDT entry (NOTE: granularity must NOT include gran flags, only high nibble of limit)
static void gdt_set_tss(int num, uint32_t base, uint32_t limit) {
	gdt[num].base_low    = base & 0xFFFF;
	gdt[num].base_middle = (base >> 16) & 0xFF;
	gdt[num].base_high   = (base >> 24) & 0xFF;
	gdt[num].limit_low   = limit & 0xFFFF;
	gdt[num].granularity = (limit >> 16) & 0x0F;  // no flags (use 0x00 for TSS!)
	gdt[num].access      = 0x89;                  // Present, ring 0, 32-bit available TSS
}

static void gdt_init(void) {
	gdtp.limit = (sizeof(struct gdt_entry) * GDT_ENTRIES) - 1;
	gdtp.base  = (uint32_t)&gdt;

	gdt_set_entry(0, 0, 0, 0, 0);                           // Null descriptor
	gdt_set_entry(1, 0, 0xFFFFFFFF, 0x9A, 0xCF);            // Code segment
	gdt_set_entry(2, 0, 0xFFFFFFFF, 0x92, 0xCF);            // Data segment

	// Setup TSS struct and its descriptor
	memset(&tss, 0, sizeof(tss));
	tss.ss0  = 0x10;              // Data segment selector (GDT entry 2)
	tss.esp0 = 0x200000;          // Example kernel stack top (ensure this is mapped/valid)
	gdt_set_tss(3, (uint32_t)&tss, sizeof(tss)-1);

	gdt_flush(&gdtp);             // Assembly: lgdt, reload segments (and far jump for cs)
	// Inline or external: tss_flush(0x18); // 0x18 = GDT entry 3
	__asm__ volatile ("ltr %0" : : "r"((uint16_t)0x18)); // Load TSS selector (entry 3)
}

void set_in_breakpoint_true() {
	in_breakpoint = true;
}

bool in_a_breakpoint() {
	return in_breakpoint;
}

bool currently_in_a_breakpoint() { // Why??????????
	return currently_in_breakpoint;
}

inline void breakpoint(void) {
	in_breakpoint = true;
	__asm__ volatile ("int $0x3");
	in_breakpoint = false;
}

void random_init(void) { // lmao this is so simple
	srand(0);
}

bool in_atomic(void) {
	// 1. Are interrupts disabled on this CPU? (e.g. inside an IRQ or panic)
	uint32_t eflags;
	asm volatile("pushfl; popl %0" : "=r"(eflags));
	bool irqs_disabled = !(eflags & (1 << 9));

	// 2. Or is the IKD / panic handler currently active?
	return irqs_disabled || currently_in_a_breakpoint();
}

boot_info_t kernel_boot_info;

boot_info_t *arch_parse_boot_info(uint32_t magic, void *multiboot_info_ptr) {
	if (!multiboot_parse(magic, multiboot_info_ptr, &kernel_boot_info)) return (boot_info_t *)0x0;
	return &kernel_boot_info;
}

thread_t kernel_thread;

void init_kernel_thread(void) {
    uint32_t *stackptr;

    // Capture current stack pointer and base pointer in assembly
    asm volatile ("mov %%esp, %0" : "=r"(stackptr));

    // Set up kernel thread
    kernel_thread.context = NULL; // This will be done on context_switch :D
    kernel_thread.stackbase = (uint8_t *)stackptr;

	kernel_thread.magic = 0xCAFEBABE;
    kernel_thread.id = 0x0; // kernel thread id 0 or reserved number
	strcpy(kernel_thread.name, "kernel");
    kernel_thread.next = NULL;

    kernel_thread.state = THREAD_RUNNING;
	kernel_thread.block_reason = BLOCK_NONE;
	kernel_thread.wakeup_tick = 0;
	kernel_thread.priority = 0;
	kernel_thread.effective_priority = 0;

	kernel_thread.wait_queue_prev = NULL;
	kernel_thread.wait_queue_next = NULL;
	kernel_thread.join_queue.queue_head = NULL;
	kernel_thread.join_queue.queue_tail = NULL;
	kernel_thread.join_queue_len = 0;
	kernel_thread.waiting_for = NULL;

	kernel_thread.pgdir_physical = vmm_get_kernel_pgdir();
	return;
}

void kernel_init(boot_info_t *boot_info) {
	disable_interrupts();

	set_kernel_stack();                          // Set esp to point to proper kernel stack
	__ssp_init(0xDEADBEEF);

	gdt_init();
	idt_init();
	pic_remap(0x20, 0x28);                       // Remap PIC

	// Only unmask desired IRQs (timer, keyboard)
	outb(0x21, 0xFC);                            // Master PIC: 11111100b = enable IRQ0, IRQ1
	outb(0xA1, 0xFF);                            // Slave PIC: mask all

	console_initialize();
	if (boot_info == (boot_info_t *)0x0) abort("Boot Info unavailable.");
	pmm_initialize(boot_info);
	vmm_initialize();
	if (heap_initialize(8192) != 0) abort("Heap Init Failure");
	timer_initialize(1000);
	keyboard_initialize();
	init_kernel_thread();
	scheduler_initialize(1, &kernel_thread);
	enable_interrupts();
	return;
}

extern void _fini(void);

void kernel_exit(void) {
	_fini(); // Call Global Destructors
	// This is where shutdown or sleep processes will occur. For now, this is empty.
	return;
}

// kernel_init.c - While it's called kernel_init, it (currently) covers everything from random numbers to
// starting the scheduler to initializing the kernel.