#include <stdint.h>
#include <stdbool.h>
#include <kernel/params.h>
#include <kernel/paging.h>
#include <kernel/boot_info.h>
#include <arch/interrupts.h>
#include <string.h>

#define PAGE_SIZE 4096 // 1 KiB per page frame
#define MAX_PHYSICAL_FRAMES (1024 * 1024) // 4 GiB / 4 KiB
#define BITMAP_WORDS (MAX_PHYSICAL_FRAMES / 32) // The size of our Physical PMM Bitmap in sizeof(uint32_t)s

uint32_t *pgdir = (uint32_t *)0xFFFFF000;
uintptr_t kernel_pgdir_physical;

// A bitmap is the most efficient way of compressing data without using stacking or parity.
// The issue is that data can only ever be 0 or 1. In our case, 0 is free and 1 is used.
// Each bit corresponds to a page frame, and can be read to see the availability of such.
static uint32_t pmm_bitmap[BITMAP_WORDS]; // BITMAP_WORDS is "only" 32768 words
static uint32_t pmm_free_frames = 0;
static uint32_t pmm_last_alloc_word = 0; // Note that this is a word and not a bit

static inline void pmm_set_bit(uint32_t frame) {
	pmm_bitmap[frame / 32] |= (1U << (frame % 32));
}

static inline void pmm_clear_bit(uint32_t frame) {
	pmm_bitmap[frame / 32] &= ~(1U << (frame % 32));
}

static inline bool pmm_test_bit(uint32_t frame) {
	return (pmm_bitmap[frame / 32] & (1U << (frame % 32))) != 0;
}

void pmm_initialize(const boot_info_t *boot_info) {
	uint32_t interrupt_flags = read_flags();
	disable_interrupts();
	memset(pmm_bitmap, 0xFF, sizeof(pmm_bitmap));

	for (size_t i = 0; i < boot_info->region_count; i++) {
		const mem_region_t *region = &boot_info->regions[i];
		if (region->type != MEMORY_REGION_USABLE || region->base >= 0x100000000ULL) continue; // Used or Virtual
		uint64_t end = region->base + region->length;
		if (end > 0x100000000ULL) end = 0x100000000ULL;
		uint32_t start_frames = (uint32_t)((region->base + PAGE_SIZE - 1) / PAGE_SIZE); // Float to int uses truncation
		uint32_t end_frames = (uint32_t)(end / PAGE_SIZE); // So this automatically removes frames at the edge
		for (uint32_t f = start_frames; f < end_frames; f++) {
			pmm_clear_bit(f);
			pmm_free_frames++;
		}
	}

	// Set 0x00000000, kernel frames, and .boot.bss to used and decrement free_frames
	if (!pmm_test_bit(0x00000000)) {
		pmm_set_bit(0x00000000);
		pmm_free_frames--;
	}

	extern char __kernel_physical_end; // see link.ld
	uint32_t kernel_start_frame = 0x0010000 / PAGE_SIZE; // the old page tables are here in .boot.bss, for now
	uint32_t kernel_end_frame = (uint32_t)((uintptr_t)&__kernel_physical_end + PAGE_SIZE - 1) / PAGE_SIZE; // truncate
	for (uint32_t f = kernel_start_frame; f < kernel_end_frame; f++) if (!pmm_test_bit(f)) {
		pmm_set_bit(f);
		pmm_free_frames--; // I hate this but otherwise we risk double-counting.
	}

	// Actually... If we ever for some reason decide to go back to real or unreal mode, we need to protect <=0x100000.
	for (uint32_t f = 0; f < 0x100000 / PAGE_SIZE; f++) if (!pmm_test_bit(f)) {
		pmm_set_bit(f);
		pmm_free_frames--;
	}

	write_flags(interrupt_flags);
	return;
}

uintptr_t pmm_allocate_frame(void) {
	uint32_t interrupt_flags = read_flags();
	disable_interrupts();
	for (uint32_t word = pmm_last_alloc_word; word < BITMAP_WORDS; word++) {
		if (pmm_bitmap[word] != 0xFFFFFFFF) {
			uint8_t first_zero = __builtin_ctz(~pmm_bitmap[word]); // e.g. ctz(12) = ctz(0b...001100) = 2 zeros to end
			uint32_t frame = word * 32 + first_zero;
			pmm_set_bit(frame);
			pmm_free_frames--;
			pmm_last_alloc_word = word;
			write_flags(interrupt_flags);
			return (uintptr_t)(frame * PAGE_SIZE);
		}
	}

	for (uint32_t word = 0; word < pmm_last_alloc_word; word++) {
		if (pmm_bitmap[word] != 0xFFFFFFFF) {
			uint8_t first_zero = __builtin_ctz(~pmm_bitmap[word]);
			uint32_t frame = word * 32 + first_zero;
			pmm_set_bit(frame);
			pmm_free_frames--;
			pmm_last_alloc_word = word;
			write_flags(interrupt_flags);
			return (uintptr_t)(frame * PAGE_SIZE);
		}
	}

	write_flags(interrupt_flags);
	return (uintptr_t)0x00000000;
}

void pmm_free_frame(uintptr_t physical_address) {
	uint32_t interrupt_flags = read_flags();
	disable_interrupts();
	uint32_t frame = (uint32_t)(physical_address / PAGE_SIZE);
	if (pmm_test_bit(frame)) {
		pmm_clear_bit(frame);
		pmm_free_frames++;
	}

	write_flags(interrupt_flags);
	return;
}

void vmm_map_page(void *virtual_address, uint32_t physical_address, uint8_t flags) {
	uint32_t interrupt_flags = read_flags();
	disable_interrupts();
	uint32_t pgdir_index = (uintptr_t)virtual_address >> 22;
	uint32_t pgtbl_index = ((uintptr_t)virtual_address >> 12) & 0x3FF;

	// assume page directory is initialized
	if (pgdir[pgdir_index] & PAGE_PRESENT) { // There is a working page table
		pgdir[pgdir_index] |= (flags & PAGE_USER);
	} else {
		uintptr_t new_table_physical_address = pmm_allocate_frame();
		pgdir[pgdir_index] = new_table_physical_address | PAGE_PRESENT
											| PAGE_READWRITE | (flags & PAGE_USER);
		void *pgtbl_virtual = (void *)(0xFFC00000 + (pgdir_index * PAGE_SIZE));
		flush_tlb_page(pgtbl_virtual);
		memset((void *)pgtbl_virtual, 0, PAGE_SIZE);
	}

	uint32_t *pgtbl = (uint32_t *)(0xFFC00000 + (pgdir_index * PAGE_SIZE));
	pgtbl[pgtbl_index] = (physical_address & ~0xFFF) | flags | PAGE_PRESENT;
	flush_tlb_page(virtual_address);

	write_flags(interrupt_flags);
	return;
}

void vmm_unmap_page(void *virtual_address) {
	uint32_t interrupt_flags = read_flags();
	disable_interrupts();
	uint32_t pgdir_index = (uintptr_t)virtual_address >> 22;
	uint32_t pgtbl_index = ((uintptr_t)virtual_address >> 12) & 0x3FF;

	if (!(pgdir[pgdir_index] & PAGE_PRESENT)) {
		write_flags(interrupt_flags);
		return; // No table to unmap
	}
	uint32_t *pgtbl = (uint32_t *)(0xFFC00000 + (pgdir_index * PAGE_SIZE));
	pgtbl[pgtbl_index] = 0;
	flush_tlb_page(virtual_address);

	// Yes bit packing is like 200 ns faster but do I want to save 200 ns
	// of computing time or do I want to save 200 minutes of my life
	bool table_empty = true;
	for (int i = 0; i < 1024; i++) if (pgtbl[i] != 0) {
		table_empty = false;
		break;
	}

	if (pgdir_index < 768 && table_empty) { // If in the lower half and empty, destroy the table
		uintptr_t pgtbl_physical_address = pgdir[pgdir_index] & ~0xFFF;
		pgdir[pgdir_index] = 0;
		flush_tlb_page(pgtbl);
		pmm_free_frame(pgtbl_physical_address);
	}

	write_flags(interrupt_flags);
	return;
}

void vmm_initialize(void) {
	uint32_t interrupt_flags = read_flags();
	disable_interrupts();
	kernel_pgdir_physical = pmm_allocate_frame();
	uint32_t *kernel_pgdir_virtual = (uint32_t *)(kernel_pgdir_physical + KERNEL_VIRTUAL_BASE);
	memset(kernel_pgdir_virtual, 0, PAGE_SIZE);

	// This one's tricky; we need to map the last entry to the directory so that when we switch we can quickly
	// access it without any physical/virtual issues! Note that PAGE_USER is disabled here; this is kernel-only!
	kernel_pgdir_virtual[1023] = kernel_pgdir_physical | PAGE_PRESENT | PAGE_READWRITE;
	
	extern char __kernel_virtual_end;
	uintptr_t end_virtual = ((uintptr_t)&__kernel_virtual_end + PAGE_SIZE - 1) & ~0xFFF;
	for (uintptr_t virtual = KERNEL_VIRTUAL_BASE; virtual < end_virtual; virtual += PAGE_SIZE) {
		uint32_t physical = virtual - KERNEL_VIRTUAL_BASE;
		uint32_t pgdir_index = virtual >> 22;
		uint32_t pgtbl_index = (virtual >> 12) & 0x3FF;

		if (!(kernel_pgdir_virtual[pgdir_index] & PAGE_PRESENT)) {
			uintptr_t pgtbl_physical = pmm_allocate_frame();
			memset((void *)(pgtbl_physical + KERNEL_VIRTUAL_BASE), 0, PAGE_SIZE);
			kernel_pgdir_virtual[pgdir_index] = pgtbl_physical | PAGE_PRESENT
																| PAGE_READWRITE;
		}

		uint32_t *pgtbl_virtual = (uint32_t *)((kernel_pgdir_virtual[pgdir_index]
										& ~0xFFF) + KERNEL_VIRTUAL_BASE);
		pgtbl_virtual[pgtbl_index] = physical | PAGE_PRESENT | PAGE_READWRITE;
	}

	switch_pgdir(kernel_pgdir_physical);

	// After this, kernel_pgdir_virtual is now mapped to 0xFFFFF000, and NOT to our old 0xCXXXXXXX address.
	uint32_t *pgdir = (uint32_t *)0xFFFFF000;
	for (uint32_t pgdir_index = 768; pgdir_index < 1023; pgdir_index++) {
		if (pgdir[pgdir_index]) continue;
		uintptr_t pgtbl_physical = pmm_allocate_frame();
		pgdir[pgdir_index] = pgtbl_physical | PAGE_PRESENT | PAGE_READWRITE;
		void *pgtbl_virtual = (void *)(0xFFC00000 + (pgdir_index * PAGE_SIZE));
		flush_tlb_page(pgtbl_virtual);
		memset(pgtbl_virtual, 0, PAGE_SIZE);
	}

	write_flags(interrupt_flags);
	return;
}

uintptr_t vmm_get_kernel_pgdir(void) {
	return kernel_pgdir_physical;
}

uintptr_t vmm_create_address_space(void) {
	uint32_t interrupt_flags = read_flags();
	disable_interrupts();
	uintptr_t new_pgdir_physical = pmm_allocate_frame();
	if (!new_pgdir_physical) {
		write_flags(interrupt_flags);
		return (uintptr_t)0x00000000;
	}
	vmm_map_page((void *)0xFFBFF000, new_pgdir_physical, PAGE_PRESENT | PAGE_READWRITE);
	uint32_t *new_pgdir = (uint32_t *)0xFFBFF000; // 0xFFBFF00 is a scratch page
	uint32_t *current_pgdir = (uint32_t *)0xFFFFF000;
	for (uint32_t pgdir_index = 0; pgdir_index < 768; pgdir_index++) {
		new_pgdir[pgdir_index] = 0;
	}
	for (uint32_t pgdir_index = 768; pgdir_index < 1023; pgdir_index++) {
		new_pgdir[pgdir_index] = current_pgdir[pgdir_index];
	}
	new_pgdir[1023] = new_pgdir_physical | PAGE_PRESENT | PAGE_READWRITE;

	vmm_unmap_page((void *)0xFFBFF000);
	write_flags(interrupt_flags);
	return new_pgdir_physical;
}

void vmm_destroy_address_space(uintptr_t pgdir_physical) {
	uint32_t interrupt_flags = read_flags();
	disable_interrupts();
	if (!pgdir_physical || pgdir_physical  == kernel_pgdir_physical) {
		write_flags(interrupt_flags);
		return;
	}

	vmm_map_page((void *)0xFFBFF000, pgdir_physical, PAGE_PRESENT | PAGE_READWRITE);
	uint32_t *pgdir = (uint32_t *)0xFFBFF000; // Again, scratch-paging!

	for (uint32_t pgdir_index = 0; pgdir_index < 768; pgdir_index++) {
		if (!(pgdir[pgdir_index] & PAGE_PRESENT)) continue;
		uintptr_t pgtbl_physical = pgdir[pgdir_index] & ~0xFFF;
		vmm_map_page((void *)0xFFBFE000, pgtbl_physical, PAGE_PRESENT | PAGE_READWRITE);
		uint32_t *pgtbl = (uint32_t *)0xFFBFE000;
		for (uint32_t pgtbl_index = 0; pgtbl_index < 1024; pgtbl_index++) {
			if (pgtbl[pgtbl_index] & PAGE_PRESENT) pmm_free_frame(pgtbl[pgtbl_index] & ~0xFFF);
		}

		vmm_unmap_page(pgtbl);
		pmm_free_frame(pgtbl_physical);
	}

	vmm_unmap_page(pgdir);
	pmm_free_frame(pgdir_physical);

	write_flags(interrupt_flags);
	return;
}

// paging.c - This is a RAM-only version of the paging system until initrd and diskutil are properly formed.
// It separates the physical and virtual memory managers and initializes a higher-half page directory (pgdir),
// exposing helpers that allow allocation of virtual memory.