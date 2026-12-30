#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <drivers/timer.h>
#include <arch/interrupts.h>
#include <kernel/scheduler.h>
#include <kernel/kernel_init.h>
#include <kernel/paging.h>

static bool scheduler_initialized = false;
static int scheduler_paused = 0;
static thread_t *current_thread = NULL;
static thread_t *thread_before_skipper = NULL;
static thread_t *thread_list_head = NULL;
static thread_t *thread_list_tail = NULL;
static thread_t *idle_thread = NULL;
static thread_t *reaper_thread = NULL;
int ticks_per_thread = 0; // If this is zero remember to initialise
static int thread_id_counter = 1;

__attribute__((no_stack_protector))
extern void context_switch(struct context **old, struct context *new, uintptr_t pgdir_new);

__attribute__((no_stack_protector))
void scheduler_tick(void) {
	// Interrupts are already disabled by both the timer and the yielding thread (hopefully).
	// enabling of interrupts will also be handled by them.
	
	if (!thread_list_head || !current_thread || scheduler_paused || !idle_thread) {
		return; // Scheduler is badly initialised; we need to hope that whatever's running fixes that
	}
	
	if (thread_before_skipper && current_thread == thread_before_skipper->next) thread_before_skipper = NULL;
	
	thread_t *prev = current_thread;
	if (prev->state == THREAD_RUNNING) {
		prev->state = THREAD_READY; // This should only happen if an interrupt triggered this;
		// yields automatically edit the state.
	}

	// TODO: This is O(n). We can make a queue system which is better instead later.
	for (thread_t *t = thread_list_head; t != NULL; t = t->next) {
		if ((t->state == THREAD_BLOCKED || t->state == THREAD_DEAD) && t->block_reason == BLOCK_SLEEP &&
			t->wakeup_tick != UINT64_MAX && get_ticks() >= t->wakeup_tick) {
			t->state = t->state == THREAD_DEAD ? THREAD_DEAD : THREAD_READY;
			t->block_reason = BLOCK_NONE;
		}
	}

	thread_t *next = prev->next ? prev->next : thread_list_head;
	thread_t *start = next;
	while (next && next->state != THREAD_READY) {
		next = next->next ? next->next : thread_list_head; // Truly the greatest lines of code ever written
		if (next == start) break;
	}

	if (next == NULL || next->state != THREAD_READY) {
		if (prev->state != THREAD_READY) {
			abort("Scheduler task corrupted; even idle refuses to run");
		} else {
			prev->state = THREAD_RUNNING;
			return;
		}
	}
	
	current_thread = next;
	current_thread->state = THREAD_RUNNING;
	if (current_thread != prev) context_switch(&prev->context, current_thread->context,
											   current_thread->pgdir_physical);
	
	return;
}

extern void enter_neutrino(void);

__attribute__((__noreturn__))
static void idle_func(void) {
	while (1) {
		enable_interrupts(); // They should be enabled, as a hang HERE is the last thing we need.
		while (1) {}
	}
	__builtin_unreachable();
	// This is not designed to return.
}

// Only this guy may free threads & their substructures; nobody else should.
__attribute__((__noreturn__))
static void reaper_func(void) {
	while (1) {
		disable_interrupts(); // atomicizes reaper with mind
		bool reaper_success = true;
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
				if ((reaped_thread->block_reason != BLOCK_NONE && reaped_thread->block_reason != BLOCK_SLEEP &&
					reaped_thread->block_reason != BLOCK_IO) || reaped_thread->join_queue_len != 0) {
					// damn it. This thread has to finish its business unless we want half the OS to dereference itself.
					reaper_success = false;
					reaped_thread = reaped_thread->next;
					continue;
				}
				if (reaped_thread == thread_before_skipper) thread_before_skipper = NULL;
				free(reaped_thread->stackbase);
				if (reaped_thread->pgdir_physical && reaped_thread->pgdir_physical != vmm_get_kernel_pgdir()) {
					vmm_destroy_address_space(reaped_thread->pgdir_physical);
				}
				if (reaped_thread == thread_list_head) {
					thread_list_head = reaped_thread->next;
					if (thread_list_tail == reaped_thread) thread_list_tail = NULL;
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
		if (reaper_success) thread_block(BLOCK_NONE);
		else thread_yield();
	}
	__builtin_unreachable();
	// This is also not designed to return.
}

extern void thread_exit(void);
void thread_entry_point(void (*function)(void)) {
	enable_interrupts();
	function();
	thread_exit();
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
	thread_before_skipper = current_thread;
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

thread_t *create_thread(void (*function)(void), const char *name, uint32_t priority, uintptr_t pgdir_physical) {
	if (!(scheduler_initialized || function == idle_func || function == reaper_func)) return NULL;
	uint32_t flags = read_flags();
	disable_interrupts();
	thread_t *thread = malloc(sizeof(thread_t));
	if (!thread) {
		write_flags(flags);
		return NULL;
	}
	
	uint8_t *stack = malloc(THREAD_STACK_SIZE);
	if (!stack) { free(thread); write_flags(flags); return NULL; }
	memset(stack, 0, THREAD_STACK_SIZE);
	
	uint32_t *stack_top = (uint32_t *)(stack + THREAD_STACK_SIZE);
	stack_top = (uint32_t *)ALIGN_DOWN((uintptr_t)stack_top, ALIGNMENT); // Align the stack for improved efficiency
	*(--stack_top) = (uint32_t)function;
	*(--stack_top) = 0; // Dummy return address
	*(--stack_top) = (uint32_t)thread_entry_point;
	// Initialize context with default values
	// FIXME: okay this part is arch-dependent as hell fix it asap
	*(--stack_top) = 0x202; // EFLAGS (sti preset, so new threads have interrupts enabled)
	*(--stack_top) = 0xDDDDDDDD; // EDI
	*(--stack_top) = 0x55555555; // ESI
	*(--stack_top) = 0xBBBBBBBB; // EBX
	*(--stack_top) = 0x88888888; // EBP
	
	thread->context = (context_t *)stack_top;
	thread->stackbase = stack;
	
	thread->magic = 0xCAFEBABE;
	thread->id = thread_id_counter++;
	snprintf(thread->name, THREAD_NAME_LEN, "%s", name);
	thread->next = NULL;
	
	thread->state = THREAD_READY;
	thread->block_reason = BLOCK_NONE;
	thread->wakeup_tick = 0;
	thread->priority = priority < 35 ? priority : 33;
	thread->effective_priority = thread->priority;
	
	thread->wait_queue_prev = NULL;
	thread->wait_queue_next = NULL;
	thread->join_queue.queue_head = NULL;
	thread->join_queue.queue_tail = NULL;
	thread->join_queue_len = 0;
	thread->waiting_for = NULL;

	thread->pgdir_physical = pgdir_physical;
	
	if (function == enter_neutrino) {
		add_thread_skipqueue(thread);
		scheduler_release();
	}
	else add_thread(thread);
	write_flags(flags);
	return thread;
}

thread_t *create_kernel_thread(void (*function)(void), const char *name, uint32_t priority) {
	return create_thread(function, name, priority, vmm_get_kernel_pgdir());
}

thread_t *create_isolated_thread(void (*function)(void), const char *name, uint32_t priority) {
	uintptr_t new_pgdir = vmm_create_address_space();
	return create_thread(function, name, priority, new_pgdir);
}

void destroy_thread(thread_t *thread) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (!thread || thread == idle_thread || thread == reaper_thread) {
		abort("Tried to delete major/nonexistent thread");
	}

	thread->state = THREAD_DEAD;
	reaper_thread->state = THREAD_READY;
	wait_queue_free(&thread->join_queue);
	write_flags(flags);
	return;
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

	idle_thread = create_kernel_thread(idle_func, "idle", 34);
	reaper_thread = create_kernel_thread(reaper_func, "reaper", 0);

	if (!idle_thread) abort("Idle thread initialization failed");
	if (!reaper_thread) abort("Reaper thread initialization failed");

	scheduler_initialized = true;
	scheduler_paused = false;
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
	uint32_t flags = read_flags();
	disable_interrupts();
	current_thread->state = THREAD_READY;
	scheduler_tick();
	write_flags(flags);
	// scheduler_tick() usually handles restoring a thread's EFLAGS for us, but a manual call means that we don't have this luxury.
	// Fine. I'll do it myself.
}

void thread_block(thread_block_reason_t reason) {
	uint32_t flags = read_flags();
	disable_interrupts();
	current_thread->state = THREAD_BLOCKED;
	if (reason < BLOCK_NONE || reason > BLOCK_SLEEP) current_thread->block_reason = BLOCK_NONE;
	else current_thread->block_reason = reason;
	scheduler_tick();
	write_flags(flags);
}

// TODO: thread sleep queue ordered by sleep_ticks.
void thread_sleep(uint64_t sleep_ticks) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (sleep_ticks == 0) {
		current_thread->state = THREAD_READY;
		scheduler_tick();
		write_flags(flags);
		return;
	}
	if (sleep_ticks >= UINT64_MAX - get_ticks()) current_thread->wakeup_tick = UINT64_MAX; // Whatever ya say, boss...
	else current_thread->wakeup_tick = get_ticks() + sleep_ticks;
	thread_block(BLOCK_SLEEP);
	write_flags(flags);
}

// FIXME: In quark, when redesigning the scheduler, thread_join now needs to check if the join_target is valid unless we want undefined behaviour.
void thread_join(thread_t *join_target) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (join_target == NULL || join_target == current_thread || join_target->magic != 0xCAFEBABE || join_target->state == THREAD_DEAD) {
		write_flags(flags);
		return; // waiting for yourself to stop waiting?
	}
	
	current_thread->waiting_for = (void *) join_target;
	wait_queue_push(&join_target->join_queue);
	join_target->join_queue_len++;
	thread_block(BLOCK_JOIN);
	join_target->join_queue_len--;
	write_flags(flags);
	return;
}

void wait_queue_push(waiting_queue_t *queue) {
	uint32_t flags = read_flags();
	disable_interrupts();
	current_thread->wait_queue_prev = NULL;
	if (queue->queue_head == NULL) {
		queue->queue_head = current_thread;
		queue->queue_tail = current_thread;
	} else {
		queue->queue_tail->wait_queue_next = current_thread;
		current_thread->wait_queue_prev = queue->queue_tail;
		queue->queue_tail = current_thread;
	}
	current_thread->wait_queue_next = NULL; // theoretically should automatically be true but...

	write_flags(flags);
	return;
}

void wait_queue_pop(waiting_queue_t *queue) {
	uint32_t flags = read_flags();
	disable_interrupts();
	
	if (queue->queue_head == NULL) {
		write_flags(flags);
		return;
	}
	
	while (queue->queue_head != NULL && queue->queue_head->state == THREAD_DEAD) {
		// we don't need to clean up the dead queues, as they'll be freed by the reaper anyways.
		queue->queue_head = queue->queue_head->wait_queue_next;
	}

	if (queue->queue_head == NULL) {
		queue->queue_tail = NULL;
		write_flags(flags);
		return;
	}

	queue->queue_head->block_reason = BLOCK_NONE;
	queue->queue_head->waiting_for = NULL; // this is set before the push by the thread.
	queue->queue_head->wait_queue_prev = NULL;
	queue->queue_head->state = THREAD_READY;
	thread_t *head = queue->queue_head;
	queue->queue_head = queue->queue_head->wait_queue_next;
	head->wait_queue_next = NULL;
	if (queue->queue_head == NULL) queue->queue_tail = NULL;
	else queue->queue_head->wait_queue_prev = NULL;
	write_flags(flags);
	return;
}

void wait_queue_free(waiting_queue_t *queue) {
	uint32_t flags = read_flags();
	disable_interrupts();

	if (queue->queue_head == NULL) {
		write_flags(flags);
		return;
	}

	for (thread_t *t = queue->queue_head; t != NULL; t = t->wait_queue_next) {
		if (t->wait_queue_prev) t->wait_queue_prev->wait_queue_next = NULL;
		t->wait_queue_prev = NULL;
		t->block_reason = BLOCK_NONE;
		t->state = t->state == THREAD_DEAD ? THREAD_DEAD : THREAD_READY;
		t->waiting_for = NULL;
	}

	queue->queue_head = NULL;
	queue->queue_tail = NULL;

	write_flags(flags);
	return;
}

bool check_if_current_thread(thread_t *thread) {
	return thread == current_thread;
}

thread_t *get_current_thread(void) {
	return current_thread;
}

// NOTE: THESE ARE EXTREMELY DANGEROUS; ONLY LET TRUSTED PROCESSES USE THEM
void scheduler_freeze(void) {
	uint32_t flags = read_flags();
	disable_interrupts();
	scheduler_paused++;
	write_flags(flags);
}

void scheduler_release(void) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (scheduler_paused > 0) scheduler_paused--;
	write_flags(flags);
}

void scheduler_print(void) {
	if (!thread_check()) printf("WARNING: Scheduler is unstable!\n");
	
	if (thread_before_skipper) printf("previous thread %d name %s state %d blocker %d next %s\n", thread_before_skipper->id, thread_before_skipper->name,
		thread_before_skipper->state, thread_before_skipper->block_reason, thread_before_skipper->next ? thread_before_skipper->next->name : "(none)");
		printf("active thread %d name %s state %d blocker %d next %s\n\n", current_thread->id, current_thread->name,
			current_thread->state, current_thread->block_reason, current_thread->next ? current_thread->next->name : "(none)");
			int safety_counter = 0;
			for (thread_t *t = thread_list_head; t != NULL; t = t->next) {
				printf("thread %d name %s state %d blocker %d next %s\n", t->id, t->name, t->state, t->block_reason, t->next ? t->next->name : "(none)");
				if (++safety_counter == 200) break;
			}
			
			return;
		}
		
bool thread_check(void) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (thread_list_head == NULL || thread_list_tail == NULL || current_thread == NULL || idle_thread == NULL || reaper_thread == NULL) {
		write_flags(flags);
		return false;
	}
	if (thread_list_tail->next != NULL) {
		write_flags(flags);
		return false;
	}
	
	thread_t *slow = thread_list_head;
	thread_t *fast = thread_list_head;
	while (slow != NULL && fast != NULL && fast->next != NULL) {
		slow = slow->next;
		fast = fast->next->next;
		if (slow == fast) {
			write_flags(flags);
			return false;
		}
	}

	bool current_thread_found = false;
	bool reaper_thread_found = false;
	bool thread_tail_found = false;
	if ((thread_before_skipper ? thread_before_skipper : current_thread) == idle_thread) current_thread_found = true;
	for (thread_t *t = thread_list_head; t != NULL; t = t->next) {
		if (t == (thread_before_skipper ? thread_before_skipper : current_thread)) {
			current_thread_found = true;
			if (t == current_thread && t->state != THREAD_RUNNING) {
				write_flags(flags);
				return false;
			}
		} else {
			if (!thread_before_skipper && t->state == THREAD_RUNNING) {
				write_flags(flags);
				return false;
			}
		}
		if (t == reaper_thread) reaper_thread_found = true;
		if (t == thread_list_tail) thread_tail_found = true;
		if (memchr(t->name, '\0', THREAD_NAME_LEN) == NULL) {
			write_flags(flags);
			return false;
		}
		if (t->context == NULL || t->stackbase == NULL || t->wait_queue_next == t || t->wait_queue_prev == t || t->state < THREAD_RUNNING ||
			t->state > THREAD_DEAD || t->block_reason < BLOCK_NONE || t->block_reason > BLOCK_SLEEP || t->magic != 0xCAFEBABE) {
			write_flags(flags);
			return false;
		}
	}

	write_flags(flags);
	return current_thread_found && reaper_thread_found && thread_tail_found;
}

// scheduler.c - This is the beating heart of the OS. It handles the creation, destruction, managing, prioritisation,
// swapping, and segregation of threads, which allows for the OS to perform functions it couldn't do otherwise (such as
// a GUI or simultaneous drivers).