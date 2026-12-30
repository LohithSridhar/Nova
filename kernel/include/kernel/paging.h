#pragma once
#include <stdint.h>
#include <kernel/boot_info.h>

/**
 * @brief Initializes the Physical Memory Manager (PMM) using the given `boot_info_t` pointer.
 *
 * @note All physical pointers should use `uintptr_t` in order to prevent rash dereferencings and page faults.
 *
 * @param boot_info The `boot_info_t` pointer containing the usable/unusable RAM partitions for the PMM.
 */
void pmm_initialize(const boot_info_t *boot_info);

/**
 * @brief Allocates a frame of physical memory for user/kernel use.
 *
 * @return The physical address of the start of the frame.
 */
uintptr_t pmm_allocate_frame(void);

/**
 * @brief Frees a given frame of physical memory from user/kernel use.
 *
 * @param physical_address The physical address of the start of the frame.
 */
void pmm_free_frame(uintptr_t physical_address);


/**
 * @brief Sets the active page directory (`pgdir`) to the given page directory's physical pointer.
 *
 * @param pgdir_address The physical address of the new page directory.
 */
void switch_pgdir(uintptr_t pgdir_address);


/**
 * @brief Invalidates a Translation Lookaside Buffer (TLB) entry for a specific virtual address
 *
 * @param virtual_address The physical pointer to the start of the frame.
 */
void flush_tlb_page(void *virtual_address);

/**
 * @brief Maps a page of virtual memory to an available page of physical memory, based on the respective flags.
 *
 * @param virtual_address The start of the page in virtual memory.
 * @param physical_address The start of the available page in physical memory.
 * @param flags The flags of the page to be mapped.
 */
void vmm_map_page(void *virtual_address, uint32_t physical_address, uint8_t flags);

/**
 * @brief Unmaps a page of virtual memory from a page of physical memory.
 *
 * @param virtual_address The start of the page in virtual memory.
 */
void vmm_unmap_page(void *virtual_address);

/**
 * @brief Initializes the Virtual Memory Manager (VMM) and reserves the higher half for the kernel.
 *
 * @note All virtual pointers should use `void/int *` in order to distinguish them from physical pointers.
 */
void vmm_initialize(void);

/**
 * @brief Retrieves the physical pointer for the shared page directory of all kernel threads.
 *
 * @return The physical pointer to the kernel page directory.
 */
uintptr_t vmm_get_kernel_pgdir(void);

/**
 * @brief Creates a separate page directory and clears it out for use.
 *
 * @return The physical pointer to the new page directory.
 */
uintptr_t vmm_create_address_space(void);

/**
 * @brief Destroys a given page directory and frees up the sapce it takes.
 *
 * @note This has a safeguard to prevent destroying the kernal page directory. Nice try.
 *
 * @param pgdir_physical The physical pointer to the page directory.
 */
void vmm_destroy_address_space(uintptr_t pgdir_physical);

// Later on, we must define something like the below in order to let user threads create pages. not for now, though!
// void vmm_map_page_in_space(uintptr_t pgdir_physical, uintptr_t virtual, uintptr_t physical, uint8_t flags)

extern const uint32_t PAGE_PRESENT; /**< Meaning the page is loaded in RAM if set (On disk otherwise) */
extern const uint32_t PAGE_READWRITE; /**< Meaning the page is Writeable if set (Read-only otherwise) */
extern const uint32_t PAGE_USER; /**< Meaning the page is User-accessible if set (Kernel-only otherwise) */

// paging.h - This header file is a temporary header until when diskutil and initrd are properly formed.
// Otherwise, it handles a simple memory paging service.