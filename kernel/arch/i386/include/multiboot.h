#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <kernel/boot_info.h>
#include <kernel/params.h>

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2BADB002 // GRUB puts this here to tell us 'multiboot wuz here'
#define MULTIBOOT_INFO_MEM_MAP (1 << 6)

typedef struct {
	uint32_t flags; // A bitmask of what fields are filled below
	uint32_t mem_lower; // A legacy KB addr of RAM below 1 MB, capping at 4 GB w/o holes
	uint32_t mem_upper; // A legacy KB addr of RAM above 1 MB, capping at 4 GB w/o holes
	uint32_t boot_device; // BIOS Drive nr. & GRUB booting partition ID
	uint32_t cmdline; // kernel command-line string we added in grub.cfg
	uint32_t mods_count; // length of loaded grub modules (e.g. initrd)
	uint32_t mods_address; // address of array of loaded grub module (e.g. initrd) links
	uint32_t syms[4]; // ELF symbol table section info (use in Neutrino?)
	uint32_t mmap_length; // The one we actually need - RAM Map array length
	uint32_t mmap_address; // The one we actually need - RAM Map array length
} __attribute__((packed)) multiboot_info_t;

typedef struct {
	uint32_t size; // of RAM map partition
	uint64_t address; // of RAM map partition (physical)
	uint64_t length; // of RAM map partition (physical)
	uint32_t type; // of RAM map partition (yes I did it for the bit)
} __attribute__((packed)) multiboot_mmap_entry_t;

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