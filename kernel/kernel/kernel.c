#include "kernel/paging.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <kernel/kernel_init.h>
#include <kernel/scheduler.h>
#include <kernel/sync.h>
#include <kernel/boot_info.h>
#include <sys/osname.h>

extern void thread_yield(void);

int malloc_test(void) {
	printf("Welcome to the heap tester!\n");
	printf("Testing malloc and free...\n");
	printf("Note: go into debug mode to see the heap's state.\n");
	printf("Currently, the heap is in the initial state.\n");

	char temp[64] = ".";
	scanf("%s", temp); // Every single one of these scanfs is unsafe ᕕ( ᐛ )ᕗ

	// Allocate 32 bytes
	char *p = (char *)malloc(32);
	if (!p) {
		printf("Initial malloc(32) failed.\n");
		return 1;
	}
	printf("malloc(32) returned address %p\n", p);
	scanf("%s", temp);

	// Write data into allocated memory
	strcpy(p, "Hello malloc/free tester world!");
	printf("Written string: %s\n", p);
	scanf("%s", temp);

	// Allocate another block
	int *ip = (int *)malloc(sizeof(int) * 10);
	if (!ip) {
		printf("Second malloc(10 * int) failed.\n");
		free(p);
		return 1;
	}
	printf("malloc(10 * int) returned address %p\n", ip);
	scanf("%s", temp);

	// Initialize array
	for (int i = 0; i < 10; i++) {
		ip[i] = i * i;
	}

	printf("integer array contents:\n");
	for (int i = 0; i < 10; i++) {
		printf("%d ", ip[i]);
	}
	printf("\n");
	scanf("%s", temp);

	// Free first block
	free(p);
	printf("Freed the first block (of string)\n");
	scanf("%s", temp);

	// Allocate a new block of 64 bytes
	char *q = (char *)malloc(64);
	if (!q) {
		printf("Third malloc(64) failed.\n");
		free(ip);
		return 1;
	}
	printf("malloc(64) returned address %p\n", q);
	scanf("%s", temp);

	free(ip);
	free(q);
	printf("Freed all remaining blocks!\n");
	scanf("%s", temp);

	printf("malloc/free test completed successfully. Exiting...\n");
	return 0;
}

static volatile uint32_t thread1_counter = 0;
static volatile uint32_t thread2_counter = 0;
static volatile uint32_t thread3_counter = 0;

void thread_test_1(void) {
	for (;;) {
		thread1_counter++;
		thread_yield();
	}
	// Thread automatically yields and terminates via thread_entry_point
}

void thread_test_2(void) {
	for (;;) {
		thread2_counter++;
		thread_yield();
	}
}

void thread_test_3(void) {
	for (;;) {
		thread3_counter++;
		thread_yield();
	}
}

void thread_test_hog(void) {
	volatile uint32_t x = 0;
	while (1) x++;
}

static mutex_t test_mutex;
static volatile int shared_counter = 0;
#define THREAD_ITERATIONS 125

void mutex_test_worker(void) {
	for (int i = 0; i < THREAD_ITERATIONS; i++) {
		mutex_lock(&test_mutex);
		int temp = shared_counter;
		thread_yield(); // We yield here to screw over the other threads because we own the mutex :D
		shared_counter = temp + 1;
		mutex_unlock(&test_mutex);
		thread_yield(); // And we yield here to give the others a chance
	}
}

void sleep_test_A(void) {
	for (int i = 0; i < 9; i++) {
		printf("A ");
		thread_sleep(200);
	}
	thread_exit();
}

void sleep_test_B(void) {
	for (int i = 0; i < 5; i++) {
		printf("B ");
		thread_sleep(400);
	}
	thread_exit();
}

void sleep_test_C(void) {
	for (int i = 0; i < 3; i++) {
		printf("C \n");
		thread_sleep(800);
	}
	thread_exit();
}

int thread_test(void) {
	printf("Spawning 3 threads for basic test...\n");
	thread1_counter = 0;
	thread2_counter = 0;
	thread3_counter = 0;

	thread_t *t1 = create_kernel_thread(thread_test_1, "basic_test_1", 18);
	thread_t *t2 = create_kernel_thread(thread_test_2, "basic_test_2", 18);
	thread_t *t3 = create_kernel_thread(thread_test_3, "basic_test_3", 18);

	thread_t *h1 = create_kernel_thread(thread_test_hog, "thread_hog_1", 18);
	thread_t *h2 = create_kernel_thread(thread_test_hog, "thread_hog_2", 18);
	thread_t *h3 = create_kernel_thread(thread_test_hog, "thread_hog_3", 18);

	if (!t1 || !t2 || !t3 || !h1 || !h2 || !h3) {
		printf("Failed to create threads!\n");
		return 1;
	}

	// Wait for both worker threads to finish incrementing their counters.
	// The main thread yields/spins here until background threads complete.
	printf("Waiting for threads to execute...\n");
	
	while ((thread1_counter < 100 && thread2_counter < 100 && thread3_counter < 100) && (thread1_counter < 50 || thread2_counter < 50 || thread3_counter < 50)) {
		printf("%d | %d | %d\n", thread1_counter, thread2_counter, thread3_counter);
		thread_yield();
	}

	printf("Results -> T1 progress: %d/50, T2 progress: %d/50, T3 progress: %d/50\n", thread1_counter, thread2_counter, thread3_counter);
	printf("Note: progress might be greater than the max shown due to race conditions.\n");
	destroy_thread(t1);
	destroy_thread(t2);
	destroy_thread(t3);
	destroy_thread(h1);
	destroy_thread(h2);
	destroy_thread(h3);

	// Verify both threads got scheduled and reached completion
	if (thread1_counter < 50 || thread2_counter < 50 || thread3_counter < 50) {
		printf("Basic test failed.");
		return 1;
	}

	printf("Basic test successful!\nTesting mutexes...\nInitializing mutex and creating threads...\n");

	mutex_init(&test_mutex);
	shared_counter = 0;

	const int num_workers = 8;
	thread_t *workers[num_workers];
	char worker_name[THREAD_NAME_LEN];

	for (int i = 0; i < num_workers; i++) {
		snprintf(worker_name, sizeof(worker_name), "mutex_worker_%d", i);
		workers[i] = create_kernel_thread(mutex_test_worker, worker_name, 18);
		if (!workers[i]) {
			printf("Failed to create threads!\n");
			return 1;
		}
	}
	
	printf("Waiting for mutex workers to complete...\n");

	for (int i = 0; i < num_workers; i++) {
		thread_join(workers[i]);
	}

	printf("Expected counter value: %d\n", num_workers * THREAD_ITERATIONS);
	printf("Actual shared counter value: %d\n", shared_counter);

	
	if (shared_counter == num_workers * THREAD_ITERATIONS) {
		printf("Mutex test passed!\e[0m\n");
	} else {
		printf("Mutex test failed!\e[0m\n");
		return 1;
	}

	t1 = create_kernel_thread(sleep_test_A, "sleep_test_A", 18);
	t2 = create_kernel_thread(sleep_test_B, "sleep_test_B", 18);
	t3 = create_kernel_thread(sleep_test_C, "sleep_test_C", 18);

	thread_join(t1);
	thread_join(t2);
	thread_join(t3);

	return 0;
}

volatile bool isolation_test_ready = false;
bool isolation_test_passed = true;

void isolation_test_A(void) {
	while (!isolation_test_ready) {}

	vmm_map_page((void *)0x00400000, pmm_allocate_frame(), PAGE_PRESENT | PAGE_READWRITE);
	volatile uint32_t *shared_value = (uint32_t *)0x00400000;
	*shared_value = 0xAAAAAAAA;
	for (int i = 0; i < 3; i++) {
		printf("The shared value is: %X, at address %p\n", *shared_value, shared_value);
		if (*shared_value != 0xAAAAAAAA) isolation_test_passed = false;
		thread_yield();
	}

	return;
}

void isolation_test_B(void) {
	while (!isolation_test_ready) {}

	vmm_map_page((void *)0x00400000, pmm_allocate_frame(), PAGE_PRESENT | PAGE_READWRITE);
	volatile uint32_t *shared_value = (uint32_t *)0x00400000;
	*shared_value = 0xBBBBBBBB;
	for (int i = 0; i < 3; i++) {
		printf("The shared value is: %X, at address %p\n", *shared_value, shared_value);
		if (*shared_value != 0xBBBBBBBB) isolation_test_passed = false;
		thread_yield();
	}

	return;
}

bool isolation_test(void) {
	printf("Isolation test: You should see two threads writing to the same memory thrice.\n");
	thread_t *thread_A = create_isolated_thread(isolation_test_A, "Isolated_A", 18);
	thread_t *thread_B = create_isolated_thread(isolation_test_B, "Isolated_B", 18);

	isolation_test_ready = true;

	thread_join(thread_A);
	thread_join(thread_B);

	return isolation_test_passed;
}

static const char *temp_memory_type_string_converter(mem_region_type_t type) {
	switch (type) {
		case MEMORY_REGION_USABLE: return "Usable";
		case MEMORY_REGION_RESERVED: return "Reserved";
		case MEMORY_REGION_ACPI_RECLAIMABLE: return "Reclaimable";
		case MEMORY_REGION_ACPI_NVS: return "NVS (Hibernate)";
		case MEMORY_REGION_BAD: return "Bad RAM";
		default: return "Unknown";
	}
}

void temp_print_memory_map(const boot_info_t *info) {
	printf("Memory Map (%u regions, %u MiB usable):\n", (unsigned int)info->region_count,
			(unsigned int)(info->total_usable_ram / (1024 * 1024)));
	
	for (size_t i = 0; i < info->region_count; i++) {
		const mem_region_t *region = &info->regions[i];
		printf("\t[%u] 0x%08X%08X - 0x%08X%08X (%s)\n", (unsigned int) i,
				(uint32_t) (region->base >> 32), (uint32_t)region->base,
				(uint32_t)((region->base + region->length) >> 32),
				(uint32_t)(region->base + region->length), temp_memory_type_string_converter(region->type));
	}
}

void kernel_main(boot_info_t *boot_info) {
	// Standard initalisation and basic bootsplash here.
	kernel_init(boot_info);
	printf("\e[90;40mWelcome to %s\n", OS_FULL_NAME);
	printf("To enter debug mode, press [CTRL]+[OPT/ALT]+[ESC]\e[0m\n\n");

	/* Primary kernel code here. */
	
	bool malloc_working = malloc_test();
	printf(malloc_working ? "\e[91;40mHeap test failed.\e[0m\n" : "\e[92;40mHeap test successful!\e[0m\n");
	
	bool thread_working = thread_test();
	printf(thread_working ? "\e[91;40mThread test failed.\e[0m\n" : "\e[92;40mThread test successful!\e[0m\n");
	
	bool isolation_working = !isolation_test();
	printf(isolation_working ? "\e[91;40mIsolation test failed.\e[0m\n" : "\e[92;40mIsolation test successful!\e[0m\n");

	printf("Moving on...\nWould you like to play a game? ");

	char temp[100];
	scanf("%s", temp);
	printf("\e[35;40mEither way, you're playing!\e[0m\n");
	bool won = false;

	int secret, guess, attempts = 0;
	const int max_attempts = 7;

	int *guesses = (int *)malloc(max_attempts * sizeof(int));
	if (!guesses) {
		printf("\e[31;40mFailed to allocate memory for guesses. Continuing without record.\e[0m\n");
	}

	// Make a random number
	random_init();
	secret = rand() % 100 + 1;
	
	printf("Welcome to the Number Guesser Game! I have a number between 1 and 100. Guess it in %d attempts!\n", max_attempts);
	printf("Hint: the secret is at memory address \e[95;40m%p\e[0m. Catch it if you can!\n", &secret);

	while (attempts < max_attempts) {
		printf("\e[0mAttempt #%d: \e[94;40m", attempts + 1);

		if (scanf("%d", &guess) != 1) {
			printf("\e[35;40mIt's alright; it isn't the first time you forgot how to count!\n");
			continue;
		}

		if (guesses) {
			guesses[attempts] = guess;
		}

		attempts++;

		if (guess == secret) {
			printf("\e[32;40mCongratulations! \e[0mYou guessed the correct number, %d, in %d attempts.\n", secret, attempts);
			won = true;
			break;
		}

		if (attempts >= max_attempts) {
			break;
		} else {
			if (guess < secret) {
				printf("\e[35;40mToo low! Try again.\n");
			} else {
				printf("\e[36;40mToo high! Try again.\n");
			}
		}
	}

	if (!won) printf("\e[91;40mAww, you've failed. The correct answer was %d.\n", secret);

	// If guesses were recorded, print them
	if (guesses) {
		if (attempts == 1) printf("\e[0mYour guess was: %d. \e[92;40mWow, only one guess?! Very good!\e[0m\n", guesses[0]);
		else {
			printf("\e[0mYour guesses were:");
			for (int i = 0; i < attempts - 1; i++) {
				printf(" %d,", guesses[i]);
			}
			printf(" and %d.\n", guesses[attempts - 1]);
		}
		free(guesses);
	}

	abort(won ? "Congratulations, you won!" : "You failed.");
	// IMPORTANT: NEVER PUT RETURN HERE. THIS IS THE MASTER THREAD, MEANING THAT A RETURN OF THIS SHOULD NEVER HAPPEN. THIS SHOW EITHER ENDS IN A SHUTDOWN OR ABORT.
	// Why didn't I put __noreturn__? I have no idea!
}

// kernel.c - Our main man! This file is what will eventually contain the main loop that works with the user to form the OS.
// As of now, it simply consists of a mutithreading & mallocation test and a simple number guessing game to check if the OS is operational.