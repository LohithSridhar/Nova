#pragma once

#include <stdint.h>
#include <stddef.h>

#define MAX_MEM_REGIONS 64 /**< The maximum memory regions in our `boot_info_t` struct. */

/** @brief Different possible memory region states in our `boot_info_t` struct. */
typedef enum {
	MEMORY_REGION_USABLE = 1, /**< The memory region is usable by the OS. */
	MEMORY_REGION_RESERVED, /**< The memory region is reserved by firmware (e.g. the BIOS or VGA). */
	MEMORY_REGION_ACPI_RECLAIMABLE, /**< The memory region is usable once ACPI tables have been read. */
	MEMORY_REGION_ACPI_NVS, /**< The memory region is reserved by ACPI and must be saved across hibernation. */
	MEMORY_REGION_BAD = 5 /**< The memory region is unsafe and shouldn't be handled lest a hardware crash occur. */
} mem_region_type_t;

/** @brief A memory region's information struct. */
typedef struct {
	uint64_t base; /**< The physical pointer to the base of the memory region. */
	uint64_t length; /**< The physical length of the memory region. */
	mem_region_type_t type; /**< The state the memory region is currently in. */
} mem_region_t;

/**
 * @brief An arch-agnostic booting information struct.
 *
 * @note This currently only contains memory for paging, but will expand later on.
 */
typedef struct {
	mem_region_t regions[MAX_MEM_REGIONS];
	size_t region_count;
	uint64_t total_usable_ram;
} boot_info_t;

// boot_info.h - The file responsible for arch-agnosticizing booting RAM information for our OS!