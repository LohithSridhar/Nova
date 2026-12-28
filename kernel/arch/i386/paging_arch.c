#include <stdint.h>
#include <kernel/paging.h>

const uint32_t PAGE_PRESENT = 0x1;
const uint32_t PAGE_READWRITE = 0x2;
const uint32_t PAGE_USER = 0x4;

static inline uint32_t read_cr0(void) {
	uint32_t cr0;
	asm volatile("mov %%cr0, %0" : "=r"(cr0));
	return cr0;
}

static inline void write_cr0(uint32_t cr0) {
	asm volatile("mov %0, %%cr0" :: "r"(cr0) : "memory");
}

void arch_switch_page_directory(uintptr_t page_directory_address) {
	asm volatile("mov %0, %%cr3" :: "r"(page_directory_address) : "memory");
}

void arch_flush_tlb_page(uintptr_t virtual_address) {
	asm volatile("invlpg (%0)" :: "r"(virtual_address) : "memory");
}

// paging_arch.c - This little guy handles basic paging. It will be replaced once initrd and diskutil are worked on.