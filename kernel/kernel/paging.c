#include <stdint.h>
#include <stdbool.h>
#include <kernel/params.h>
#include <kernel/paging.h>
#include <kernel/boot_info.h>
#include <string.h>

#define PAGE_SIZE 4096 // 1 KiB per page frame
#define MAX_PHYSICAL_FRAMES (1024 * 1024) // 4 GiB / 4 KiB
#define BITMAP_WORDS (MAX_PHYSICAL_FRAMES / 32) // The size of our Physical PMM Bitmap in sizeof(uint32_t)s

uint32_t *page_directory = (uint32_t *)0xFFFFF000;

// A bitmap is the most efficient way of compressing data without using stacking or parity.
// The issue is that data can only ever be 0 or 1. In our case, 0 is free and 1 is used.
// Each bit corresponds to a page frame, and can be read to see the availability of such.
static uint32_t pmm_bitmap[BITMAP_WORDS]; // BITMAP_WORDS is "only" 32768 words
static uint32_t pmm_free_frames = 0;
static uint32_t pmm_last_allocated_word = 0; // Note that this is a word and not a bit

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

	return;
}

uintptr_t pmm_allocate_frame() {
	for (uint32_t word = pmm_last_allocated_word; word < BITMAP_WORDS; word++) {
		if (pmm_bitmap[word] != 0xFFFFFFFF) {
			uint8_t first_zero = __builtin_ctz(~pmm_bitmap[word]); // e.g. ctz(12) = ctz(0b...00001100) = 2 zeros to end
			uint32_t frame = word * 32 + first_zero;
			pmm_set_bit(frame);
			pmm_free_frames--;
			pmm_last_allocated_word = word;
			return (uintptr_t)(frame * PAGE_SIZE);
		}
	}

	for (uint32_t word = 0; word < pmm_last_allocated_word; word++) {
		if (pmm_bitmap[word] != 0xFFFFFFFF) {
			uint8_t first_zero = __builtin_ctz(~pmm_bitmap[word]);
			uint32_t frame = word * 32 + first_zero;
			pmm_set_bit(frame);
			pmm_free_frames--;
			pmm_last_allocated_word = word;
			return (uintptr_t)(frame * PAGE_SIZE);
		}
	}

	return (uintptr_t)0x00000000;
}

void pmm_free_frame(uintptr_t physical_address) {
	uint32_t frame = (uint32_t)(physical_address / PAGE_SIZE);
	if (pmm_test_bit(frame)) {
		pmm_clear_bit(frame);
		pmm_free_frames++;
	}

	return;
}

void vmm_map_page(uintptr_t virtual, uint32_t physical, uint8_t flags) {
	uint32_t page_directory_index = virtual >> 22;
	uint32_t page_table_index = (virtual >> 12) & 0x3FF;

	// assume page directory is initialized
	if (page_directory[page_directory_index] & PAGE_PRESENT) { // There is a working page table
		page_directory[page_directory_index] |= (flags & PAGE_USER);
	} else {
		uintptr_t new_table_physical_address = pmm_allocate_frame();
		page_directory[page_directory_index] = new_table_physical_address | PAGE_PRESENT
											| PAGE_READWRITE | (flags & PAGE_USER);
		uintptr_t page_table_virtual = 0xFFC00000 + (page_directory_index * PAGE_SIZE);
		arch_flush_tlb_page(page_table_virtual);
		memset((void *)page_table_virtual, 0, PAGE_SIZE);
	}

	uint32_t *page_table = (uint32_t *)(0xFFC00000 + (page_directory_index * PAGE_SIZE));
	page_table[page_table_index] = (physical & ~0xFFF) | flags | PAGE_PRESENT;
	arch_flush_tlb_page(virtual);

	return;
}

void vmm_unmap_page(uintptr_t virtual) {
	uint32_t page_directory_index = virtual >> 22;
	uint32_t page_table_index = (virtual >> 12) & 0x3FF;

	if (!(page_directory[page_directory_index] & PAGE_PRESENT)) return; // No table to unmap
	uint32_t *page_table = (uint32_t *)(0xFFC00000 + (page_directory_index * PAGE_SIZE));
	page_table[page_table_index] = 0;
	arch_flush_tlb_page(virtual);

	// Yes bit packing is like 200 ns faster but do I want to save 200 ns
	// of computing time or do I want to save 200 minutes of my life
	bool table_empty = true;
	for (int i = 0; i < 1024; i++) if (page_table[i] != 0) {
		table_empty = false;
		break;
	}

	if (page_directory_index < 768 && table_empty) { // If in the lower half and empty, destroy the table
		uintptr_t page_table_physical_address = page_directory[page_directory_index] & ~0xFFF;
		page_directory[page_directory_index] = 0;
		arch_flush_tlb_page((uintptr_t) page_table);
		pmm_free_frame(page_table_physical_address);
	}

	return;
}

void vmm_initialize() {
	uintptr_t kernel_page_directory_physical = pmm_allocate_frame();
	uint32_t *kernel_page_directory_virtual = (uint32_t *)(kernel_page_directory_physical + KERNEL_VIRTUAL_BASE);
	memset(kernel_page_directory_virtual, 0, PAGE_SIZE);

	// This one's tricky; we need to map the last entry to the directory so that when we switch we can quickly
	// access it without any physical/virtual issues! Note that PAGE_USER is disabled here; this is kernel-only!
	kernel_page_directory_virtual[1023] = kernel_page_directory_physical | PAGE_PRESENT | PAGE_READWRITE;
	
	extern char __kernel_virtual_end;
	uintptr_t end_virtual = ((uintptr_t)&__kernel_virtual_end + PAGE_SIZE - 1) & ~0xFFF;
	for (uintptr_t virtual = KERNEL_VIRTUAL_BASE; virtual < end_virtual; virtual += PAGE_SIZE) {
		uint32_t physical = virtual - KERNEL_VIRTUAL_BASE;
		uint32_t page_directory_index = virtual >> 22;
		uint32_t page_table_index = (virtual >> 12) & 0x3FF;

		if (!(kernel_page_directory_virtual[page_directory_index] & PAGE_PRESENT)) {
			uintptr_t page_table_physical = pmm_allocate_frame();
			memset((void *)(page_table_physical + KERNEL_VIRTUAL_BASE), 0, PAGE_SIZE);
			kernel_page_directory_virtual[page_directory_index] = page_table_physical | PAGE_PRESENT
																| PAGE_READWRITE;
		}

		uint32_t *page_table_virtual = (uint32_t *)((kernel_page_directory_virtual[page_directory_index]
										& ~0xFFF) + KERNEL_VIRTUAL_BASE);
		page_table_virtual[page_table_index] = physical | PAGE_PRESENT | PAGE_READWRITE;
	}

	arch_switch_page_directory(kernel_page_directory_physical);
}

/* ----------------------------------------------- DEAD CODE HERE -----------------------------------------------

#define ENTRIES_PER_TABLE 1024  // 4MB per page table (1024 * 4KB)

static uint32_t page_directory[1024] __attribute__((aligned(4096)));
static uint32_t page_tables_array[16][1024] __attribute__((aligned(4096))); // Support up to 16 tables

extern const uint32_t PAGE_PRESENT;
extern const uint32_t PAGE_READWRITE;
extern const uint32_t PAGE_USER;

void setup_page_tables(uint32_t num_page_tables) {
	if (num_page_tables > 16) {
		// limit number of page tables to avoid overflow
		num_page_tables = 16;
	}

	for (uint32_t table_index = 0; table_index < num_page_tables; table_index++) {
		for (uint32_t i = 0; i < ENTRIES_PER_TABLE; i++) {
			uint32_t phys_addr = (table_index * ENTRIES_PER_TABLE + i) * PAGE_SIZE;
			page_tables_array[table_index][i] = phys_addr | PAGE_PRESENT | PAGE_READWRITE;
		}

		// Point page directory entries to each page table base address
		page_directory[table_index] = ((uint32_t)(&page_tables_array[table_index])) | PAGE_PRESENT | PAGE_READWRITE;
	}

	// Zero out remaining page directory entries
	for (uint32_t i = num_page_tables; i < 1024; i++) {
		page_directory[i] = 0;
	}
}

uint32_t *get_page_directory(void) {
	return page_directory;
} */
/**/
// void paging_initialize(void) {
// 	setup_page_tables(10);
// 	enable_paging();
// }

// paging.c - This is a temporary version of the paging system until initrd and diskutil are properly formed.
// It makes a primitive version of the paging tables and sets up basic access work.