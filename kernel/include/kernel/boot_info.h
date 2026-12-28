#pragma once

#include <stdint.h>
#include <stddef.h>

#define MAX_MEM_REGIONS 64	

typedef enum {
	MEMORY_REGION_USABLE = 1, // Self-explanatory.
	MEMORY_REGION_RESERVED, // In use by the motherboard and can't be allocated
	MEMORY_REGION_ACPI_RECLAIMABLE, // Usable once ACPI Tables are read
	MEMORY_REGION_ACPI_NVS, // Must stay during hibernation, nor normal RAM
	MEMORY_REGION_BAD = 5 // Defective module AVOID AT ALL COSTS
} mem_region_type_t;

typedef struct {
	uint64_t base;
	uint64_t length;
	mem_region_type_t type;
} mem_region_t;

typedef struct {
	mem_region_t regions[MAX_MEM_REGIONS];
	size_t region_count;
	uint64_t total_usable_ram;
} boot_info_t;

// boot_info.h - ...