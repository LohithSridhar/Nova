#pragma once
#include <stddef.h>

/**
 * @brief Prints all registers found in the CPU (irrespective of architecture).
 */
void print_registers(void);

/**
 * @brief Print the 'stack', as in the currently used memory region.
 */
void print_stack(void);

/**
 * @brief Print a memory region as specified by the parameters.
 *
 * @param address The memory address to begin printing at.
 * @param length The length of memory to print through.
 */
void print_memory(void *address, size_t length);

/**
 * @brief Enter Neutrino, the IKD.
 */
void enter_neutrino(void);

// neutrino.h - The interface for Neutrino. More accurately, the interface between arch-specific and
// arch-agnostic Neutrino, to be used as an abstraction in-between.