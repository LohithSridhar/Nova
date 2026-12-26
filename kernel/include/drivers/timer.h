#pragma once
#include <stdint.h>

void timer_initialize(int);

/* timer_interrupt
 * PURPOSE - handles the regular interrupts that a computer's timer chip sends.
 * INPUT - NULL
 * OUTPUT - NULL (ticks are updated and regular actions are taken) */
void timer_interrupt(void);

/* get_ticks
 * PURPOSE - retrieves the ticks since the last tick reset.
 * INPUT - NULL
 * OUTPUT - uint64_t ticks (ticks since last reset) */
uint64_t get_ticks(void);

// timer.h - This header handles all the timer driver functions one could need.