#pragma once

#ifndef NULL
#define NULL ((void*)0)
#endif

#include <sys/cdefs.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

extern uintptr_t *__stack_chk_guard;

/**
 * @brief Stack smashing protector failure handler called when stack corruption is detected.
 *
 * @warning Never returns; halts execution immediately.
 */
__attribute__((__noreturn__))
void __stack_chk_fail(void);

/**
 * @brief Initializes the stack smashing protector guard value.
 *
 * @param seed Seed value used to generate `__stack_chk_guard`.
 */
void __ssp_init(uint32_t);

#ifdef __is_libk
/**
 * @brief Initializes the kernel heap with a given starting size.
 *
 * @param _heap_min_size Initial size of the kernel heap in bytes.
 * @return Status code indicating whether heap initialization succeeded.
 */
int heap_initialize(size_t _heap_min_size);
#endif

/**
 * @brief Possibly THE most used function in C. Allocates uninitialized memory on the heap.
 *
 * @param size Size of the memory region to allocate in bytes.
 * @return Pointer to the allocated heap block, or `NULL` if allocation fails.
 */
void *malloc(size_t size);

/**
 * @brief Possibly the 3rd most used function, after `malloc` and `printf`. Frees a previously allocated heap block.
 *
 * @param heap_block Pointer to the heap block to free.
 * @return Status code indicating whether freeing the block succeeded.
 * @note Standard C specifies `void free(void *)`, whereas Nova's implementation returns a status `int` and
 * can choose to ignore bad free calls instead of doing undefined behaviour.
 */
int free(void *heap_block);

/**
 * @brief Allocates zero-initialized heap memory for an array of elements.
 *
 * @param nmemb Number of elements to allocate.
 * @param size Size of each element in bytes.
 * @return Pointer to the allocated zeroed memory block, or `NULL` if allocation fails.
 */
void *calloc(size_t nmemb, size_t size);

/**
 * @brief Resizes a previously allocated heap memory block.
 *
 * @param prev_block Pointer to the previously allocated block (or `NULL` to behave like `malloc`).
 * @param new_size New requested size in bytes.
 * @return Pointer to the resized memory block, or `NULL` if reallocation fails.
 */
void *realloc(void *prev_block, size_t new_size);

#if defined(__is_libk)
/**
 * @brief Debug Print: prints the kernel heap's header metadata.
 */
void print_heap_header_data(void);

/**
 * @brief Debug Print: prints the kernel heap's memory regions using Neutrino's memory printer.
 */
void print_heap_memory_data(void);

/**
 * @brief Asserts that the kernel heap's doubly-linked list structure is intact and valid.
 *
 * @return `true` if the heap structure passes integrity checks, and `false` otherwise.
 */
bool heap_check(void);
#endif

/**
 * @brief Computes the absolute value of an integer (`|value|`).
 *
 * @param value The integer value.
 * @return The absolute value of `value`.
 */
int abs(int value);

/**
 * @brief Converts a null-terminated numeric string into an `int`.
 *
 * Skips leading spaces and tabs, and accepts an optional leading `+` or `-` sign.
 *
 * @param str The string to convert.
 * @return The parsed integer value, or `0` if `str` is not a valid integer (e.g., `"hello"`).
 */
int atoi(const char *str);

/**
 * @brief Sets the seed for the pseudo-random number generator used by `rand()`.
 *
 * @param seed The seed value.
 */
void srand(int seed);

/**
 * @brief Generates a pseudo-random integer.
 *
 * @return A pseudo-random integer value.
 */
int rand(void);

/**
 * @brief Triggers abnormal termination (or a kernel panic with `reason` when compiled with `__is_libk`).
 *
 * @param reason Null-terminated string describing the failure or panic reason.
 * @warning Never returns.
 * TODO: That part where abort only gives reason when compiled with __is_libk
 */
__attribute__((__noreturn__))
void abort(const char*);

// stdlib.h - One of the libc libraries. This is concerned with core system functions involving killing apps and working with
// core heap allocation processes. It's one of the ways that you can save yourself from your own mistak- I mean segfaults.