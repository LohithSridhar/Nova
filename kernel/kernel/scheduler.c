#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "../arch/i386/interrupts.h"
#include <kernel/scheduler.h>
#include <kernel/kernel_init.h>
#include <stdio.h>

#include <ctype.h>

#define THREAD_STACK_SIZE 4096

static bool scheduler_initialized = false;
bool atomic = false; // FIXME: STOPGAP STOPGAP STOPGAP
static thread_t *current_thread = NULL;
static thread_t *thread_list_head = NULL;
static thread_t *thread_list_tail = NULL;
static thread_t *idle_thread = NULL;
static thread_t *reaper_thread = NULL;
int ticks_per_thread = 0; // If this is zero remember to initialise
static int thread_id_counter = 1;

__attribute__((no_stack_protector))
extern void context_switch(struct context **old, struct context *new);

__attribute__((no_stack_protector))
void scheduler_tick(void) {
	// Interrupts are already disabled by both the timer and the yielding thread (hopefully).
	// enabling of interrupts will also be handled by them.

	if (!thread_list_head || !current_thread || atomic) {
		return; // Scheduler is badly initialised; we need to hope that whatever's running fixes that
	}

	thread_t *prev = current_thread;
	if (prev->state == THREAD_RUNNING) {
		prev->state = THREAD_READY; // This should only happen if an interrupt triggered this; yields automatically edit the state.
	}

	thread_t *next = prev->next ? prev->next : thread_list_head;
	thread_t *start = next;
	while (next->state != THREAD_READY) {
		next = next->next ? next->next : thread_list_head; // Truly the greatest lines of code ever written
		if (next == start) break;
	}

	if (next->state != THREAD_READY) {
		if (prev->state != THREAD_READY) {
			next = idle_thread;
		} else {
			prev->state = THREAD_RUNNING;
			return;
		}
	}

	current_thread = next;
	current_thread->state = THREAD_RUNNING;
	if (current_thread != prev) context_switch(&prev->context, current_thread->context);
	
	return;
}

void destroy_thread(thread_t *thread) {
	disable_interrupts();
	if (!thread) {
		enable_interrupts();
		return;
	}

	thread->state = THREAD_DEAD;
	reaper_thread->state = THREAD_READY;
	enable_interrupts();
	return;
}

static void add_thread_skipqueue(thread_t *skipper_thread) {
	disable_interrupts();
	if (current_thread == thread_list_tail) {
		current_thread->next = skipper_thread;
		thread_list_tail = skipper_thread;
		skipper_thread->next = NULL;
	} else {
		skipper_thread->next = current_thread->next;
		current_thread->next = skipper_thread;
	}
	skipper_thread->state = THREAD_READY;
	enable_interrupts();
}

void add_thread(thread_t *thread) {
	thread->next = NULL;
	if (!thread_list_head) {
		thread_list_head = thread;
		thread_list_tail = thread;
	} else {
		thread_list_tail->next = thread;
		thread_list_tail = thread;
	}
	thread->state = THREAD_READY;
	return;
}

extern void thread_exit(void); // FIXME: i hate this i hate this i hate this i hate this
void thread_entry_point(void (*function)(void)) {
	enable_interrupts();
	function();
	thread_exit();
}

void enable_atomic(void) {
	atomic = true;
}

void disable_atomic(void) {
	atomic = false;
}

// We should NEVER see this guy. If we do, something's wrong (everything is inactive and reaper has run already).
__attribute__((__noreturn__))
static void idle_func(void) {
	while (1) {
		enable_interrupts(); // They should be enabled, as a hang HERE is the last thing we need
		__asm__ volatile("hlt");
	}

	__builtin_unreachable();
	// This is not designed to return.
}

__attribute__((__noreturn__))
static void reaper_func(void) {
	while (1) {
		disable_interrupts(); // atomicizes reaper with mind
		if (thread_list_head == NULL && thread_list_tail != NULL) abort("Headless Roach (tail exists)");

		if (thread_list_head != NULL && thread_list_tail == NULL) abort("Tailless Gecko (head exists)");
		if (!thread_list_head) {
			// By this point idle should be active; therefore this should never happen. If we somehow find ourselves here,
			abort("Thread Linked List structure corrupted");
		}
		thread_t *reaped_thread = thread_list_head;
		thread_t *prev = NULL;
		do {
			if (reaped_thread->state == THREAD_DEAD) {
				if (reaped_thread == reaper_thread) abort("Reaper repeatedly reaped reaper (Threads are corrupted)");
				if (reaped_thread == current_thread) abort("Wait, isn't the current thread the reaper?");
				free(reaped_thread->stackbase);
				if (reaped_thread == thread_list_head) {
					thread_list_head = reaped_thread->next;
					thread_t *to_free = reaped_thread;
					reaped_thread = reaped_thread->next;
					free(to_free);
					continue;
				}
				prev->next = reaped_thread->next;
				if (reaped_thread == thread_list_tail) thread_list_tail = prev;
				thread_t *to_free = reaped_thread;
				reaped_thread = reaped_thread->next;
				free(to_free);
			} else {
				prev = reaped_thread;
				reaped_thread = reaped_thread->next;
			}
		} while (reaped_thread != NULL);

		enable_interrupts();
		thread_block();
	}
	__builtin_unreachable();
	// This is also not designed to return.
}

extern void enter_neutrino(void);

thread_t *create_thread(void (*function)(void)) {
	if (scheduler_initialized) disable_interrupts();
	thread_t *thread = malloc(sizeof(thread_t));
	if (!thread) return NULL;

	uint8_t *stack = malloc(THREAD_STACK_SIZE);
	if (!stack) { free(thread); return NULL; }
	memset(stack, 0, THREAD_STACK_SIZE);

	uint32_t *stack_top = (uint32_t *)(stack + THREAD_STACK_SIZE);
	stack_top = (uint32_t *)(((uintptr_t)stack_top) & ~15); // Align stack to 16-byte boundary
	*(--stack_top) = (uint32_t)function;
	*(--stack_top) = 0; // Dummy return address
	*(--stack_top) = (uint32_t)thread_entry_point;

	// Initialize context with default values
	*(--stack_top) = 0x202; // EFLAGS (sti preset, so new threads have interrupts enabled)
	*(--stack_top) = 0xDDDDDDDD; // EDI
	*(--stack_top) = 0x55555555; // ESI
	*(--stack_top) = 0xBBBBBBBB; // EBX
	*(--stack_top) = 0x88888888; // EBP

	thread->context = (context_t *)stack_top;
	thread->stackbase = stack;
	thread->next = NULL;
	thread->state = THREAD_READY;
	thread->id = thread_id_counter++;

	if (function == enter_neutrino) {
		add_thread_skipqueue(thread);
		disable_atomic();
	}
	else if (function != idle_func) add_thread(thread);
	if (scheduler_initialized) enable_interrupts();
	return thread;
}

void scheduler_initialize(int _ticks_per_thread, thread_t *initial_thread) {
	disable_interrupts();
	ticks_per_thread = _ticks_per_thread;
	thread_list_head = initial_thread;
	if (initial_thread) {
		initial_thread->state = THREAD_RUNNING;
		current_thread = initial_thread;
		initial_thread->next = NULL;
		thread_list_tail = initial_thread;
	}

	idle_thread = create_thread(idle_func);
	reaper_thread = create_thread(reaper_func);

	if (!idle_thread) abort("Idle thread initialization failed");
	if (!reaper_thread) abort("Reaper thread initialization failed");

	scheduler_initialized = true;
	enable_interrupts();
	return;
}

// We should only ever reach the abort if something actually explodes irl
__attribute__((__noreturn__))
void thread_exit(void) {
	disable_interrupts(); // You can never be too atomic
	destroy_thread(current_thread);
	scheduler_tick();
	abort("No threads left to to run."); // You shouldn't be here.
	// If this is the last thread, we need to abort.
	__builtin_unreachable();
}

// This one's cooperative!
void thread_yield(void) {
	uint32_t flags;
	__asm__ volatile ("pushfl\n\tpop %0\n\t":"=r" (flags)::"memory");
	disable_interrupts();
	current_thread->state = THREAD_READY;
	scheduler_tick();
	if (flags & 1 << 9) enable_interrupts();
	// scheduler_tick() usually handles restoring a thread's EFLAGS for us, but a manual call like this forces us to take it into our hands.
}

void thread_block(void) {
	uint32_t flags;
	__asm__ volatile ("pushfl\n\tpop %0\n\t":"=r" (flags)::"memory");
	disable_interrupts();
	current_thread->state = THREAD_BLOCKED;
	scheduler_tick();
	if (flags & 1 << 9) enable_interrupts();
	// scheduler_tick() usually handles restoring a thread's EFLAGS for us, but a manual call like this forces us to take it into our hands.
}

// NOTE: THESE ARE EXTREMELY DANGEROUS; ONLY LET NEUTRINO USE THEM
void scheduler_freeze() {
	disable_interrupts();
	for (thread_t *curr = thread_list_head; curr != NULL; curr = curr->next) { // I genuinely forgot for loops could do this
		if (curr != current_thread && curr != idle_thread && curr->state != THREAD_DEAD) {
			curr->state = (curr->state == THREAD_BLOCKED) ? THREAD_DEBUG_AND_BLOCKED : THREAD_DEBUG_PAUSED;
		}
	}
	enable_interrupts();
}

void scheduler_release() {
	disable_interrupts();
	for (thread_t *curr = thread_list_head; curr != NULL; curr = curr->next) { // I genuinely forgot for loops could do this
		if (curr != current_thread && curr != idle_thread && curr->state != THREAD_DEAD) {
			curr->state = (curr->state == THREAD_DEBUG_AND_BLOCKED) ? THREAD_BLOCKED : THREAD_READY;
		}
	}
	enable_interrupts();
}

// scheduler.c - This is the beating heart of the OS. It handles the creation, destruction, managing, prioritisation,
// swapping, and segregation of threads, which allows for the OS to perform functions it couldn't do otherwise (such as
// a GUI or simultaneous drivers).