#pragma once
#include <stdbool.h>
#include <stdatomic.h>
#include <kernel/scheduler.h>

typedef struct mutex {
	atomic_int flag; // 0 = unlocked, and 1 = locked
	thread_t *current_owner;
	waiting_queue_t queue;
#ifdef __is_debug
	struct mutex *debug_next;
#endif
} mutex_t;

/* mutex_init
 * PURPOSE - initialize a given mutex & reset its values
 * INPUT - mutex_t *mutex
 * OUTPUT - NULL
 * NOTES - The mutex is also added to a linked list if __is_debug is enabled */
void mutex_init(mutex_t *);

/* mutex_lock
 * PURPOSE - tests a given mutex to see if it's free, then locks it.
 * INPUT - mutex_t *mutex
 * OUTPUT - NULL */
void mutex_lock(mutex_t *);

/* mutex_unlock
 * PURPOSE - unlocks a locked mutex (assuming the thread owns it)
 * INPUT - mutex_t *mutex
 * OUTPUT - NULL
 * EXCEPTIONS - If the current thread doesn't own the mutex, it shuts down (SIGKILL, as of now) */
void mutex_unlock(mutex_t *);

#ifdef __is_debug

/* mutex_check
 * PURPOSE - checks the stability of all mutexes in a linked-list that's only available when debugging
 * INPUT - NULL
 * OUTPUT - bool mutexes_stable */
bool mutex_check(void);

/* print_mutex
 * PURPOSE - prints all the mutexes in the debug-only linked list
 * INPUT - NULL
 * OUTPUT - NULL (mutexes printed to screen) */
void print_mutex(void);
#endif

// sync.h - The header file responsible for managing all sync primitives in the OS, including mutexes, spinlocks, and semaphores.