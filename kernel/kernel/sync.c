#include <kernel/sync.h>
#include <arch/interrupts.h>
#include <stdlib.h>

#ifdef __is_debug
#include <stdio.h>

mutex_t *mutex_list_head = NULL;
mutex_t *mutex_list_tail = NULL;
#endif

void mutex_init(mutex_t *mutex) {
	atomic_init(&(mutex->flag), 0);
	mutex->current_owner = NULL;
	mutex->queue.queue_head = NULL;
	mutex->queue.queue_tail = NULL;

#ifdef __is_debug
	if (mutex_list_head == NULL) {
		mutex_list_head = mutex;
		mutex_list_tail = mutex;
	} else {
		mutex_list_tail->debug_next = mutex;
		mutex_list_tail = mutex;
	}
	mutex->debug_next = NULL;
#endif

	return;
}

void mutex_lock(mutex_t *mutex) {
	// Continuously try to flip the flag from 0 (unlocked) to 1 (locked) atomically.
	// atomic_compare_exchange_weak updates 'expected' to the current value if it fails.
	uint32_t flags = read_flags();
	disable_interrupts();
	while (1) {
		int expected = 0;
		if (atomic_compare_exchange_strong_explicit(&(mutex->flag), &expected, 1,
			memory_order_acquire, memory_order_relaxed)) break;
		get_current_thread()->waiting_for = mutex;
		wait_queue_push(&mutex->queue);
		thread_block(BLOCK_SEMAPHORE);
	}

	mutex->current_owner = get_current_thread();
	write_flags(flags);

	return;
}

void mutex_unlock(mutex_t *mutex) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (mutex->current_owner != get_current_thread()) {
		abort("Identity theft is a crime?!"); // Uhhh what do threads do when they try to unlock other threads' stuff?
		// Do they SIGABRT, SIGKILL, or just exit without a successful unlock?
	}
	mutex->current_owner = NULL;
	atomic_store(&mutex->flag, 0);
	wait_queue_pop(&mutex->queue);
	write_flags(flags);
	return;
}

#ifdef __is_debug
bool mutex_check(void) {
	uint32_t flags = read_flags();
	disable_interrupts();
	mutex_t *slow = mutex_list_head;
	mutex_t *fast = mutex_list_head;
	while (slow != NULL && fast != NULL && fast->debug_next != NULL) {
		slow = slow->debug_next;
		fast = fast->debug_next->debug_next;
		if (slow == fast) {
			write_flags(flags);
			return false;
		}
	}

	for (mutex_t *m = mutex_list_head; m != NULL; m = m->debug_next) {
		if (m->flag == 0) {
			if (m->current_owner != NULL || m->queue.queue_head != NULL || m->queue.queue_tail != NULL) {
				write_flags(flags);
				return false;
			}
		} else if (m->flag == 1) {
			if (m->current_owner == NULL) {
				write_flags(flags);
				return false;
			}
		} else {
			// HOW???
			write_flags(flags);
			return false;
		}
	}

	write_flags(flags);
	return true;
}

void print_mutex(void) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (!mutex_check()) {
		printf("Mutex linked list too unstable to print.\n");
		write_flags(flags);
		return;
	}

	for (mutex_t *m = mutex_list_head; m != NULL; m = m->debug_next) {
		printf("state %d owner %s next_up %s\n", m->flag, m->current_owner ? m->current_owner->name : "(none)", m->queue.queue_head ? m->queue.queue_head->name : "(none)");
	}

	write_flags(flags);
	return;
}
#endif

// sync.h - The file responsible for managing all sync primitives in the OS, including mutexes, spinlocks, and semaphores.
// As of now, only mutexes have been created; counting semaphores and spinlocks are coming soon!