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

void add_thread(thread_t *);
thread_t *create_thread(void (*function)(void));
void destroy_thread(thread_t *);
void thread_exit(void);
void thread_yield(void);
void thread_block(void);
void scheduler_initialize(int, thread_t *);
void scheduler_freeze(void);
void scheduler_release(void);