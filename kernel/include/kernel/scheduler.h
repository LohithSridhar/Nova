#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <kernel/params.h>

/** @brief Execution lifecycle statuses of a thread. */
typedef enum {
	THREAD_RUNNING, ///< Currently executing on the CPU.
	THREAD_READY, ///< Runnable and waiting in the scheduler's linked list queue (thready!).
	THREAD_BLOCKED, ///< Suspended and waiting for another object (see `thread_block_reason_t`).
	THREAD_DEAD ///< Finished execution and awaiting reaping.
} thread_state_t;

/** @brief The reason for a thread's `THREAD_BLOCKED` state (used for debug). */
typedef enum {
	BLOCK_NONE, ///< Not blocked or an improper block.
	BLOCK_SEMAPHORE, ///< Waiting on a semaphore (mutexes are binary semaphores).
	BLOCK_JOIN, ///< Waiting for another thread to exit via `thread_join()`.
	BLOCK_SLEEP, ///< Sleeping until `thread_t.wakeup_tick` is reached.
	BLOCK_IO ///< Waiting on an I/O operation's completion.
} thread_block_reason_t;

// FIXME: DO NOT EDIT THIS I SWEAR TO GOD THIS IS ONLY FOR IA32 MOVE THIS TO AN ARCH HEADER
// maybe sometime later :]

/** @brief Saved CPU register state for IA-32/x86 context switches. */
typedef struct context {
	uint32_t ebp; ///< Stack base pointer.
	uint32_t ebx; ///< Callee-saved general-purpose register.
	uint32_t esi; ///< Source index register. (that's what they mean???)
	uint32_t edi; ///< Destination index register. (that makes so much sense!)
	uint32_t eflags; ///< CPU Flags.
	uint32_t eip; ///< Instruction pointer and/or return address.
} context_t;

struct thread; // this is stupid.

/** @brief A doubly-linked FIFO queue of threads that are waiting for an object. */
typedef struct {
	struct thread *queue_head; ///< The first thread ('head') in the queue.
	struct thread *queue_tail; ///< The last thread ('tail') in the queue.
} waiting_queue_t;

/**
 * @brief A thread data block representing a schedulable execution unit.
 *
 * @note Priority ranges from `0` (highest) to `34` (lowest):
 * - `0`: Kernel threads
 * - `1-9`: Real-time blocks (e.g. drivers or daemons)
 * - `10-17`: System utilities (e.g. filesystem or window manager)
 * - `18-25`: Foreground applications
 * - `26-33`: Background services
 * - `34`: The idle thread
 */
typedef struct thread {
	// The stack & context
	context_t *context; ///< Pointer to the saved register context on the kernel stack.
	uint8_t *stackbase; ///< Base address of the allocated stack (used for freeing).

	// Identification & stability check
	uint32_t magic; ///< A magic canary value to detect corruption.
	uint32_t id; ///< A unique identifier for every thread.
	char name[THREAD_NAME_LEN]; ///< A human-readable name for the thread.
	struct thread *next; ///< The next thread in the linked list.
	
	// Thread status
	thread_state_t state; ///< The thread's current lifecycle state.
	thread_block_reason_t block_reason; ///< The blocking reason if the thread is blocked (ideally BLOCK_NONE) otherwise.
	uint64_t wakeup_tick; ///< The system tick when the thread should wake up.
	uint32_t priority; ///< The base priority (`0-33`; lower values are higher priority; see `thread_t`'s notes)
	uint32_t effective_priority; ///< The effective adjusted priority; not implemented yet.
	
	// Wait Queues
	struct thread *wait_queue_prev; ///< The previous thread in the current `waiting_queue_t`.
	struct thread *wait_queue_next; ///< The next thread in the current `waiting_queue_t`.
	waiting_queue_t join_queue; ///< The thread's own waiting queue for when it ends (used for `thread_join`).
	uint32_t join_queue_len; ///< The number of threads currently in `join_queue`.
	void *waiting_for; ///< The sync object currently blocking this thread (tout pour le débug!).

	// Paging
	uintptr_t pgdir_physical; ///< The physical address of this thread's page directory.
} thread_t;

/**
 * @brief Adds the given thread into the scheduler's linked list.
 *
 * @param thread A pointer to the thread added to the scheduler.
 */
void add_thread(thread_t *thread);

/**
 * @brief Creates a thread from the given function and page directory, then adds it to the scheduler's linked list.
 *
 * @param function The function that acts as the start & end of the thread. When it returns, the thread yields and dies.
 * @param name The name of the thread.
 * @param priority The priority of the thread, from 0-33 (see `thread_t.priority`)
 * @param pgdir_physical The page directory for the new thread; usually specified by one of the wrappers.
 * @return A pointer to the resulting thread, or NULL on failure.
 *
 * @note If priority exceeds 33 it's automatically set to 33.
 */
thread_t *create_thread(void (*function)(void), const char *name, uint32_t priority, uintptr_t pgdir_physical);

/**
 * @brief Creates the kernel thread using the kernel page directory; is a wrapper around create_thread.
 *
 * @param function The function that acts as the start & end of the thread. When it returns, the thread yields and dies.
 * @param name The name of the thread.
 * @param priority The priority of the thread, from 0-33 (see `thread_t.priority`)
 * @return A pointer to the resulting thread, or NULL on failure.
 *
 * See `create_thread()`
 */
thread_t *create_kernel_thread(void (*function)(void), const char *name, uint32_t priority);

/**
 * @brief Creates an isolated thread with its own page directory; is a wrapper around create_thread.
 *
 * @param function The function that acts as the start & end of the thread. When it returns, the thread yields and dies.
 * @param name The name of the thread.
 * @param priority The priority of the thread, from 0-33 (see `thread_t.priority`)
 * @return A pointer to the resulting thread, or NULL on failure.
 *
 * See `create_thread()`
 */
thread_t *create_isolated_thread(void (*function)(void), const char *name, uint32_t priority);

/**
 * @brief Marks the given thread for destruction.
 *
 * @param thread A pointer to the thread to be marked.
 */
void destroy_thread(thread_t *thread);

/**
 * @brief A function automatically added to the return stack of a thread that destroys the thread should it return.
 */
void thread_exit(void);

/**
 * @brief A function called by threads to voluntarily lend control away for a cycle.
 */
void thread_yield(void);

/**
 * @brief A function called by threads to lend control away and mark themselves as blocked with a reason.
 *
 * @param reason The reason the thread is blocked (used for debugging).
 */
void thread_block(thread_block_reason_t reason);

/**
 * @brief A function called by threads to block themselves for a set period of PIT ticks.
 *
 * @param sleep_ticks The amount of ticks the thread will sleep for.
 *
 * @note If sleep_ticks + ticks_passed exceed the 64-bit limit somehow, the thread wakes up at the limit.
 */
void thread_sleep(uint64_t sleep_ticks);

/**
 * @brief A function called by threads to block themselves until another thread completes.
 *
 * @param join_target A pointer to the thread the active thread will wait for.
 */
void thread_join(thread_t *join_target);

/**
 * @brief Checks if the given thread pointer points to the current thread.
 *
 * @param thread A pointer to the thread to be checked.
 */
bool check_if_current_thread(thread_t *thread);

/**
 * @brief Retrieves a pointer to the current thread.
 *
 * @return A pointer to the currently running thread.
 */
thread_t *get_current_thread(void);

/**
 * @brief Pushes the current thread onto a `waiting_queue_t` for another object.
 *
 * @param queue The queue to push the current thread onto.
 *
 * @warning This function doesn't block the thread! This must be done manually with a blocking
 * reason (e.g. `BLOCK_JOIN` or `BLOCK_IO`).
 */
void wait_queue_push(waiting_queue_t *queue);

/**
 * @brief Pops the thread at the head of the given `waiting_queue_t` and resumes its execution.
 *
 * @param queue The queue to pop a thread from.
 */
void wait_queue_pop(waiting_queue_t *queue);

/**
 * @brief Frees every thread in the given `wait_queue_t`, resumes them, and reinitializes the queue.
 *
 * @param queue The queue to be reset.
 */
void wait_queue_free(waiting_queue_t *queue);

/**
 * @brief Initializes the scheduler and creates the idle and reaper threads.
 *
 * @param ticks_per_thread How many ticks the scheduler will wait for before switching threads.
 * @param initial_thread The initial thread that starts the scheduler and kicks off the OS.
 *
 * @warning This shouldn't be run twice, as that leads to undefined behaviour.
 */
void scheduler_initialize(int ticks_per_thread, thread_t *initial_thread);

/**
 * @brief Stops the scheduler from switching contexts and halts all non-running threads until `scheduler_release()`.
 *
 * @note This is quite useful for debugging, although `disable_interrupts()` is often more versatile.
 */
void scheduler_freeze(void);

/**
 * @brief Lets the scheduler switch context and continue running other threads, reversing `scheduler_freeze()`.
 *
 * @note This is quite useful for debugging, although `enable_interrupts()` is often more versatile.
 */
void scheduler_release(void);

/**
 * @brief A Neutrino helper; prints the scheduler's threads and stability status.
 */
void scheduler_print(void);

/**
 * @brief A Neutrino helper; checks the stability of the scheduler using several linked list traversal techniques.
 *
 * @return The stability of the scheduler (true if stable, false if not).
 */
bool thread_check(void);

// scheduler.h - This is the header for the heart of the OS; it handles threads, makes them, quits them,
// freezes them, and allows for an OS to multitask.