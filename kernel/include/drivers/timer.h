#pragma once
#include <stdint.h>

void timer_initialize(int);

/**
 * @brief Handles the regular interrupt sent by the CPU's timer chip (e.g. the PIT).
 */
void timer_interrupt(void);

/**
 * @brief Retrieves the ticks since the last timer reset.
 * @return Ticks since the last timer reset.
 */
uint64_t get_ticks(void);

// timer.h - This header handles all the timer driver functions one could need (which is quite small).