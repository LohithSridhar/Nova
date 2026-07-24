#pragma once
#include <stdint.h>

typedef enum {
	THREAD_RUNNING,
	THREAD_READY, // thready?
	THREAD_BLOCKED,
	THREAD_DEBUG_PAUSED,
	THREAD_DEBUG_AND_BLOCKED,
	THREAD_DEAD
} thread_state_t;

typedef struct context {
	uint32_t ebp;
	uint32_t ebx;
	uint32_t esi;
	uint32_t edi;
	uint32_t eflags;
	uint32_t eip;
} context_t;

typedef struct thread {
	context_t *context;
	uint8_t *stackbase;
	thread_state_t state;
	struct thread *next;
	int id;
} thread_t;

/* add_thread
 * PURPOSE - adds the thread input into itself to the scheduler's linked list.
 * INPUT - thread_t *thread (the thread to be added)
 * OUTPUT - NULL */
void add_thread(thread_t *);

/* create_thread
 * PURPOSE - creates and adds a thread from a function that's inputted.
 * INPUT - void (*_)(void) function (function to thread-ify)
 * OUTPUT - thread_t thread (the thread made by the function) */
thread_t *create_thread(void (*function)(void));

/* destroy_thread
 * PURPOSE - marks the thread inputted for destruction.
 * INPUT - thread_t *thread (thread to be marked)
 * OUTPUT - NULL */
void destroy_thread(thread_t *);

/* thread_exit
 * PURPOSE - marks the active thread for destruction and ticks the scheduler.
 * INPUT - NULL
 * OUTPUT - NULL */
void thread_exit(void);

/* thread_yield
 * PURPOSE - voluntarily lends control away from the active thread.
 * INPUT - NULL
 * OUTPUT - NULL */
void thread_yield(void);

/* thread_block
 * PURPOSE - voluntarily lends control away from the active thread and marks it as blocked & waiting for a resource.
 * INPUT - NULL
 * OUTPUT - NULL */
void thread_block(void);

/* enable_atomic
 * PURPOSE - a stopgap (for now) to disable the scheduler for atomic operations.
 * INPUT - NULL
 * OUTPUT - NULL
 * NOTES - THIS IS A STOPGAP. REPLACE IT IN 0.1.9.4. */
void enable_atomic(void);

/* disable_atomic
 * PURPOSE - a stopgap (for now) to enable the scheduler for atomic operations.
 * INPUT - NULL
 * OUTPUT - NULL
 * NOTES - THIS IS A STOPGAP. REPLACE IT IN 0.1.9.4. */
void disable_atomic(void);

/* scheduler_initialize
 * PURPOSE - initialises the scheduler.
 * INPUT - int ticks_per_thread (how many ticks the scheduler'll wait until switching),
 		   thread_t *initial_thread (the init thread that begins the system)
 * OUTPUT - NULL */
void scheduler_initialize(int, thread_t *);

/* scheduler_freeze
 * PURPOSE - stops all function of the threads (NOT THE SCHEDULER) and disables them.
 * INPUT - NULL
 * OUTPUT - NULL */
void scheduler_freeze(void);

/* scheduler_release
 * PURPOSE - release all the threads frozen by scheduler_freeze.
 * INPUT - NULL
 * OUTPUT - NULL */
void scheduler_release(void);

// scheduler.h - This is the header for the heart of the OS; it handles threads, makes them, quits them,
// freezes them, and allows for an OS to multitask.