#pragma once
#include <stdbool.h>
#include <stdatomic.h>
#include <kernel/scheduler.h>

/** @brief A binary semaphore designed to lock and unlock resources to make threads access them one-by-one. */
typedef struct mutex {
	atomic_int flag; ///< The state of the mutex; 0 is unlocked and 1 is locked.
	thread_t *current_owner; ///< The current thread owning the mutex.
	waiting_queue_t queue; ///< The `waiting_queue_t` for the mutex.
#ifdef __is_debug
	struct mutex *debug_next; ///< The debug-only linked list of all mutexes.
#endif
} mutex_t;

/**
 * @brief Initializes the given mutex and resets its values.
 *
 * @param mutex The mutex to be initialized.
 */
void mutex_init(mutex_t *mutex);

/**
 * @brief Tests the given mutex and locks it if it's free (if it isn't, we block with reason BLOCK_SEMAPHORE).
 *
 * @param mutex The mutex to be tested.
 */
void mutex_lock(mutex_t *mutex);

/**
 * @brief Unlocks the given mutex and lets the next thread in the `waiting_queue_t` lock it.
 *
 * @param mutex The mutex to be unlocked.
 *
 * @warning If the thread unlocking isn't the one that locked the mutex, it aborts (using SIGKILL).
 */
void mutex_unlock(mutex_t *mutex);

#ifdef __is_debug

/* mutex_check
 * PURPOSE - checks the stability of all mutexes in a linked-list that's only available when debugging
 * INPUT - NULL
 * OUTPUT - bool mutexes_stable */

/**
 * @brief Checks the stability of all mutexes in the debug-only linked list.
 *
 * @return The stability of the mutexes; if they're stable it's true, else false.
 */
bool mutex_check(void);

/**
 * @brief Prints all the mutexes in the linked list.
 */
void print_mutex(void);
#endif

// sync.h - The header file responsible for managing all sync primitives in the OS, including mutexes, spinlocks, and semaphores.