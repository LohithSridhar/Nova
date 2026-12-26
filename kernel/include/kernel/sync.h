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

void mutex_init(mutex_t *);
void mutex_lock(mutex_t *);
void mutex_unlock(mutex_t *);

#ifdef __is_debug
bool mutex_check(void);
void print_mutex(void);
#endif