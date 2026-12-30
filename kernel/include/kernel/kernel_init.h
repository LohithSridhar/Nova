#pragma once

#include <stdbool.h>
#include <kernel/boot_info.h>

/**
 * @brief Initializes many kernel features, namely the pager, scheduler, drivers, and heap.
 *
 * @note This can be considered bad code due to several jobs, and it is. But for now, it's the most compact option.
 *
 * @param boot_info The parsed booting information.
 */
void kernel_init(boot_info_t *boot_info);

/**
 * @brief Initialize the Random Number Generator (RNG).
 */
void random_init(void);

/**
 * @brief Halt all execution and call `int 0x3`, which starts the debugger (Neutrino).
 */
 void breakpoint(void);

/**
 * @brief Set the in-breakpoint value to true.
 *
 * @note I generally dislike this whole roundabout way, but if it works it works.
 */
 void set_in_breakpoint_true(void);

/**
 * @brief Checks if we're beginning or in a breakpoint.
 *
 * @return Whether we're beginning or in a breakpoint.
 */
bool in_a_breakpoint(void);

/**
 * @brief Checks if we're in a breakpoint.
 *
 * @note For some ungodly reason, we need two of these to differentiate Neutrino's initialization and Neutrino itself.
 *
 * @return Whether we're in a breakpoint.
 */
bool currently_in_a_breakpoint(void);

// kernel_init.h - A bit random in places, isn't it? That's because this handles a lot of general kernel features, mainly
// things that will eventually go somewhere else, like breakpoints, the timer, and starting up and shutting down.