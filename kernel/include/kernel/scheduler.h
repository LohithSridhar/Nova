#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <kernel/params.h>

typedef enum {
	THREAD_RUNNING,
	THREAD_READY, // thready?
	THREAD_BLOCKED,
	THREAD_DEAD
} thread_state_t;

typedef enum {
	BLOCK_NONE, // not blocked
	BLOCK_SEMAPHORE, // waiting on a semaphore (mutexes are binary semaphores)
	BLOCK_JOIN, // thread_join
	BLOCK_SLEEP, // thread_sleep
	BLOCK_IO // waiting for IO
} thread_block_reason_t; // for debug!

// FIXME: DO NOT EDIT THIS I SWEAR TO GOD THIS IS ONLY FOR IA32 MOVE THIS TO AN ARCH HEADER
typedef struct context {
	uint32_t ebp;
	uint32_t ebx;
	uint32_t esi;
	uint32_t edi;
	uint32_t eflags;
	uint32_t eip;
} context_t;

struct thread; // this is stupid.

typedef struct {
	struct thread *queue_head;
	struct thread *queue_tail;
} waiting_queue_t;

typedef struct thread {
	// Thread's stack
	context_t *context;
	uint8_t *stackbase;

	// Identification & stability check
	uint32_t magic;
	uint32_t id;
	char name[THREAD_NAME_LEN];
	struct thread *next;
	
	// Thread status
	thread_state_t state;
	thread_block_reason_t block_reason;
	uint64_t wakeup_tick;	// Priority & Effective Priority differ due to priority decay & priority donations.
	uint32_t priority;			// priority goes from 0 - 33, with lower priority meaning higher importance. 0 - kernel, 1-9 - real time (e.g. drivers/daemons),
	uint32_t effective_priority;	// 10-17 - system utilities (e.g. filesystem), 18-25 - foreground (e.g. Apps), 26-33 - background (e.g. services), 34 - idle.
	
	// Block Queues
	struct thread *wait_queue_prev;
	struct thread *wait_queue_next;
	waiting_queue_t join_queue;
	uint32_t join_queue_len;
	void *waiting_for; // tout pour le débug!
} thread_t;

/* add_thread
 * PURPOSE - adds the thread input into itself to the scheduler's linked list.
 * INPUT - thread_t *thread (the thread to be added)
 * OUTPUT - NULL */
void add_thread(thread_t *);

/* create_thread
 * PURPOSE - creates and adds a thread from a function that's inputted.
 * INPUT - void (*_)(void) function (function to thread-ify), const char *name (name), uint32_t priority (priority of thread)
 * OUTPUT - thread_t thread (the thread made by the function) 
 * NOTES - if priority > 34 the priority is autoset to 33. */
thread_t *create_thread(void (*function)(void), const char *, uint32_t priority);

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
 * INPUT - thread_block_reason_t reason (if blocking without reason set to BLOCK_NONE)
 * OUTPUT - NULL */
void thread_block(thread_block_reason_t);

void thread_sleep(uint64_t);

void thread_join(thread_t *);

bool check_if_current_thread(thread_t *);

thread_t *get_current_thread(void);

void wait_queue_push(waiting_queue_t *);

void wait_queue_pop(waiting_queue_t *);

void wait_queue_free(waiting_queue_t *);

/* scheduler_initialize
 * PURPOSE - initialises the scheduler.
 * INPUT - int ticks_per_thread (how many ticks the scheduler'll wait until switching),
 		   thread_t *initial_thread (the init thread that begins the system)
 * OUTPUT - NULL */
void scheduler_initialize(int, thread_t *);

/* scheduler_freeze
 * PURPOSE - stops all function of the threads (NOT THE SCHEDULER) and disables them for atomicity and for debugging.
 * INPUT - NULL
 * OUTPUT - NULL */
void scheduler_freeze(void);

/* scheduler_release
 * PURPOSE - release all the threads frozen by scheduler_freeze for atomicicty and for debugging.
 * INPUT - NULL
 * OUTPUT - NULL */
void scheduler_release(void);

void scheduler_print(void);

bool thread_check(void);

// scheduler.h - This is the header for the heart of the OS; it handles threads, makes them, quits them,
// freezes them, and allows for an OS to multitask.