#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <kernel/boot_info.h>
#include <kernel/params.h>

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2BADB002 /**< GRUB puts this in `%eax` to tell us 'multiboot wuz here'. */
#define MULTIBOOT_INFO_MEM_MAP (1 << 6) /**< The flag bit that indicates `mmap_length` and `mmap_address` are valid. */

/** @brief Multiboot information structure passed by GRUB at boot. */
typedef struct {
	uint32_t flags; /**< Bitmask indicating what fields below are valid. */
	uint32_t mem_lower; /**< Legacy KB of lower memory (below 1 MB). */
	uint32_t mem_upper; /**< Legacy KB of upper memory (above 1 MB, capped at 4 GB). */
	uint32_t boot_device; /**< BIOS drive number & GRUB boot partition ID. */
	uint32_t cmdline; /**< Physical address of the kernel command-line string from `grub.cfg` */
	uint32_t mods_count; /**< Number of loaded GRUB modules (e.g. `initrd`). */
	uint32_t mods_address; /**< Physical address of the loaded GRUB module array. */
	uint32_t syms[4]; /**< ELF symbol table section info (use in Neutrino?). */
	uint32_t mmap_length; /**< Total byte length of the BIOS/GRUB memory map buffer. */
	uint32_t mmap_address; /**< Physical base address of the memory map entry array. */
} __attribute__((packed)) multiboot_info_t;

/** @brief Single memory region entry inside the Multiboot memory map. */
typedef struct {
	uint32_t size; /**< Size of the entry (excluding this 4-byte `size` field itself) in bytes */
	uint64_t address; /**< Physical base address of the RAM map partition. */
	uint64_t length; /**< Byte length of the RAM map partition. */
	uint32_t type; /**< Type of the RAM map partition (`1` = usable, which is the most important part). */
} __attribute__((packed)) multiboot_mmap_entry_t;

/**
 * @brief Parse the Multiboot memory map from GRUB into a kernel `boot_info_t` struct.
 *
 * @param magic Bootloader magic value passed in `%eax` (must match the `MULTIBOOT_BOOTLOADER_MAGIC` value)
 * @param multiboot_info_ptr Pointer to the `multiboot_info_t` struct passed by GRUB.
 * @param output Pointer to the destination `boot_info_t` struct to populate with this memory.
 * @return `true` if the magic value and memory map were valid and parsed; `false` otherwise.
 */
static inline bool multiboot_parse(uint32_t magic, void *multiboot_info_ptr, boot_info_t *output) {
	if (magic != MULTIBOOT_BOOTLOADER_MAGIC || !multiboot_info_ptr || !output) return false;

	multiboot_info_t *multiboot_info = (multiboot_info_t *)multiboot_info_ptr;
	if (!(multiboot_info->flags & MULTIBOOT_INFO_MEM_MAP)) return false; // Bad memory map

	output->region_count = 0;
	output->total_usable_ram = 0;

	uintptr_t current = (uintptr_t)multiboot_info->mmap_address + KERNEL_VIRTUAL_BASE;
	uintptr_t end = current + multiboot_info->mmap_length;

	while (current < end && output->region_count < MAX_MEM_REGIONS) {
		multiboot_mmap_entry_t *entry = (multiboot_mmap_entry_t *)current;
		mem_region_t *region = &output->regions[output->region_count++];
		region->base = entry->address;
		region->length = entry->length;
		region->type = (entry->type == 1) ? MEMORY_REGION_USABLE : (mem_region_type_t)entry->type;

		if (region->type == MEMORY_REGION_USABLE) output->total_usable_ram += region->length;
		current += entry->size + sizeof(entry->size);
	}

	return true;
}

// multiboot.h - The header whose job it is to figure out how to read GRUB's post-multiboot response.