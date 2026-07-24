#include <stdint.h>
#include <drivers/timer.h>
#include "../../io.h"

#define PIT_FREQUENCY 1193182

static void pit_set_frequency(uint32_t hz) {
	if (hz == 0) return;
	uint16_t divisor = PIT_FREQUENCY / hz;
	outb(0x43, 0x34);           // Channel 0, mode 2
	outb(0x40, divisor & 0xFF); // Low byte
	outb(0x40, divisor >> 8);   // High byte
}

static volatile uint64_t tick_count = 0;

extern void scheduler_tick(void);
extern volatile int ticks_per_thread;

void timer_interrupt(void) {
	tick_count++;
	if (ticks_per_thread == 0) ticks_per_thread = 1; // Not taking any chances
	if ((tick_count + 1) % ticks_per_thread == 0) {
		scheduler_tick();
	}
	return;
}

void timer_initialize(int frequency) {
	pit_set_frequency(frequency);
}

uint64_t get_ticks(void) {
	return tick_count;
}

// pit_timer.c - This driver handles setting up the PIT and timer interrupts. Right now, the only thing that the timer interrupt
// does is to increase a counter and to call the scheduler every now-and-then.