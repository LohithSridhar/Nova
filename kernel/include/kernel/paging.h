#pragma once
#include <stdint.h>
#include <kernel/boot_info.h>

void pmm_initialize(const boot_info_t *);
uintptr_t pmm_allocate_frame();
void pmm_free_frame(uint32_t);
void arch_switch_page_directory(uintptr_t);
void arch_flush_tlb_page(uintptr_t);
void vmm_map_page(uintptr_t, uint32_t, uint8_t);
void vmm_unmap_page(uintptr_t);
void vmm_initialize();

/* setup_page_directory
 * PURPOSE - sets up the page directory.
 * INPUT - NULL
 * OUTPUT - NULL */
void setup_page_directory(void);

/* get_page_directory
 * PURPOSE - retrieves the page directory.
 * INPUT - NULL
 * OUTPUT - uint32_t page_directory (the page directory) */
uint32_t *get_page_directory(void);

/* enable_paging
 * PURPOSE - ...enables paging. (using cr0 and cr3)
 * INPUT - NULL
 * OUTPUT - NULL */
void enable_paging(void);

/* paging_initialize
 * PURPOSE - sets up and enables 10 page tables.
 * INPUT - NULL
 * OUTPUT - NULL */
void paging_initialize(void);

extern const uint32_t PAGE_PRESENT;
extern const uint32_t PAGE_READWRITE;
extern const uint32_t PAGE_USER;

// paging.h - This header file is a temporary header until when diskutil and initrd are properly formed.
// Otherwise, it handles a simple memory paging service.