#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#if defined (__is_libk)
#include <kernel/neutrino.h>
#include <kernel/params.h>
#include <arch/interrupts.h> // FIXME: Please add thread-safety/atomicity functions instead of having to use asm instructions
#endif

// NOTE: The heap's max size is 1 MB
extern char __heap_start;
extern char __heap_end;

static void *heap_end = &__heap_end; // INFO: we'll need to change this when we go higher half.
static void *heap_start = &__heap_start;
static size_t heap_min_size;
static size_t heap_size;
#define heap_max_size (size_t) ((uint8_t *) heap_end - (uint8_t *) heap_start)
#define heap_top ((void *) ((char *) heap_start + heap_size))

typedef struct header {
	size_t size;
	bool is_free;
	struct header *next;
	struct header *prev;
} __attribute__((aligned(ALIGNMENT))) header_t;

static header_t *first_block;
static header_t *last_block;
static bool heap_is_init;

// NOTE: If we want, we may add a magic number to the header to make most corruption detections O(1) instead of O(n)
static header_t *check_ptr_is_valid_header(void *ptr) {
	// Check if this is a valid block
	header_t *checked_block = ((header_t *) ptr) - 1;
	if ((void*)checked_block < heap_start || (void*)checked_block >= heap_end) return NULL; // OoB error
	if (checked_block->is_free || (uint8_t *)checked_block + sizeof(header_t) + checked_block->size > (uint8_t *)heap_top ||
		checked_block->size < 1 || checked_block->size % ALIGNMENT != 0) return NULL; // Invalid block error
	header_t *current_block = first_block;
	bool found = false;
	while (current_block) {
		if (current_block == checked_block) {
			found = true;
			break;
		}
		current_block = current_block->next;
	} if (!found) return NULL; // This is all to prevent programs from breaking the heap with fake headers

	return checked_block;
}

// libc is going to be so painful...
#if defined(__is_libk)
int heap_initialize(size_t _heap_min_size) {
	disable_interrupts();
	if (_heap_min_size > heap_max_size || _heap_min_size < sizeof(header_t) + 1) {
		enable_interrupts();
		return -1;
	}
	heap_min_size = _heap_min_size;
	heap_size = heap_min_size;
	first_block = (header_t*) heap_start;
	first_block->size = heap_size - sizeof(header_t);
	first_block->is_free = true;
	first_block->next = NULL;
	first_block->prev = NULL;
	last_block = first_block;
	heap_is_init = true;
	enable_interrupts();
	return 0;
}

static void *sbrk(size_t increment) {
	if (!heap_is_init || increment == 0 || increment > SIZE_MAX - (ALIGNMENT - 1)) return NULL;

	size_t aligned_inc = ALIGN_UP(increment, ALIGNMENT);
	if (aligned_inc > SIZE_MAX - sizeof(header_t)) return NULL;
	size_t total_needed = sizeof(header_t) + aligned_inc;

	uint8_t *current_top = (uint8_t *)heap_top;
	uint8_t *next_top = current_top + total_needed;
	// Bounds check against max physical heap limit
	if (next_top > (uint8_t *)heap_end) return NULL; // Out of Memory
	
	header_t *new_block = (header_t *) heap_top;
	new_block->size = aligned_inc;
	new_block->is_free = false;
	new_block->next = NULL;
	new_block->prev = last_block;

	if (last_block) last_block->next = new_block;
	else first_block = new_block; // The heap is empty
	last_block = new_block;
	heap_size += total_needed;
	
	return (void *) (new_block);
}

void *malloc(size_t size) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (!heap_is_init) {
		write_flags(flags);
		return NULL; // init the heap first lmao
	}

	if (size == 0 || size > SIZE_MAX - (ALIGNMENT - 1)) {
		write_flags(flags);
		return NULL;
	}

	size = ALIGN_UP(size, ALIGNMENT);

	header_t *current_block = first_block;
	while (current_block) {
		if (current_block->is_free && current_block->size >= size) {
			// We have a winner!
			// WELCOME TO POINTER HELL
			size_t leftover_size = current_block->size - size;
			if (leftover_size >= sizeof(header_t) + ALIGNMENT) {
				header_t *new_block = (header_t *) ((char *)current_block + sizeof(header_t) + size);
				new_block->size = leftover_size - sizeof(header_t);
				new_block->is_free = true;
				new_block->next = current_block->next;
				new_block->prev = current_block;

				if (current_block->next) current_block->next->prev = new_block;
				current_block->next = new_block;

				if (last_block == current_block) last_block = new_block;
				current_block->size = size; // This is in here to avoid heap fragmentation
			}

			current_block->is_free = false;
			write_flags(flags);
			return (void *) (current_block + 1);
		} else {
			current_block = current_block->next;
		}
	}

	// Current heap isn't suitable. Let's E X P A N D the heap
	if (last_block == NULL) {
		write_flags(flags);
		return NULL; // woooow nice corrupted heap wonder how that happened
	}
	void *new_mem = sbrk(last_block->is_free ? (size - last_block->size) : size);
	if (new_mem) {
		if (last_block == NULL || !last_block->prev || !last_block->prev->is_free) {
			// Great, we have a new block
			header_t *sbrk_block = (header_t *)new_mem;
			// We don't need to set is_free, as sbrk did that.
			sbrk_block->size = size;
			write_flags(flags);
			return (void *) (sbrk_block + 1);
		} else {
			if (last_block->prev) {
				last_block->prev->size = size + sizeof(header_t);
				last_block->prev->next = NULL; // Merge the two blocks
				last_block = last_block->prev;
			} // else, YOU'RE PINING FOR A DADDY THAT DOESN'T EXIST.
			last_block->is_free = false;
			write_flags(flags);
			return (void *) (last_block + 1);
		}
	}

	// No more heap memory :[ (probably heapspam, call free())
	write_flags(flags);
	return NULL;
}

int free(void *ptr) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (!heap_is_init || ptr == NULL) {
		write_flags(flags);
		return -1;
	}
	
	header_t *freed_block = check_ptr_is_valid_header(ptr);
	if (freed_block == NULL) {
		write_flags(flags);
		return -1; // Stop lying to me
	}

	freed_block->is_free = true;
	if (freed_block->next) {
		if (freed_block->next->is_free) {
			// Merge this block and the next
			freed_block->size += freed_block->next->size + sizeof(header_t);
			header_t *old_next = freed_block->next;
			freed_block->next = freed_block->next->next;
			old_next->prev = NULL; // DESTROY THE EVIDENCE!
			old_next->next = NULL;
			if (freed_block->next) freed_block->next->prev = freed_block;
			// This dereferences the block after this, practically removing it from the heap.
			// We know that the block after this is used, so we don't need to bother about that.
			if (freed_block->next == NULL) last_block = freed_block;
		}
	}

	if (freed_block->prev) {
		if (freed_block->prev->is_free) {
			// Merge this block (and possibly the next) with the previous
			freed_block->prev->size += freed_block->size + sizeof(header_t);
			freed_block->prev->next = freed_block->next;
			if (freed_block->next) freed_block->next->prev = freed_block->prev;
			// See the code for the ->next merge check for more info
			// That was painful to write.
			if (freed_block->prev->next == NULL) last_block = freed_block->prev;
		}
	}

	if (heap_size > heap_min_size && last_block->is_free) {
		// shrink the heap if possible
		size_t heap_excess = heap_size - heap_min_size;
		if (last_block->size <= heap_excess + ALIGNMENT && last_block->prev) {
				heap_size -= sizeof(header_t) + last_block->size;
				last_block = last_block->prev;
				last_block->next = NULL;
		} else {
			last_block->size -= heap_excess;
			heap_size -= heap_excess;
		}
	}

	write_flags(flags);
	return 0;
}
#endif

void *calloc(size_t nmemb, size_t size) {
	if (nmemb == 0 || size == 0) return NULL;
	if (size > SIZE_MAX / nmemb) return NULL; // overflow attempted
	size_t total = nmemb * size;
	if (total >= heap_max_size - heap_size) return NULL;
	if (nmemb != 0 && total / nmemb != size) return NULL;
	void *ptr = malloc(total);
	if (ptr) {
		memset(ptr, 0, total);
	}
	return ptr;
}

void *realloc(void *ptr, size_t new_size) {
	uint32_t flags = read_flags();
	disable_interrupts();
	if (ptr == NULL) {
		write_flags(flags);
		return new_size ? malloc(new_size) : NULL;
	}
	if (new_size == 0) {
		free(ptr); // We assume realloc(0) means "free the block"
		write_flags(flags);
		return NULL;
	}
	header_t *hdr = check_ptr_is_valid_header(ptr);	
	if (hdr == NULL) {
		write_flags(flags);
		return NULL;
	}
	if (new_size > SIZE_MAX - (ALIGNMENT - 1)) {
		write_flags(flags);
		return NULL;
	}
	new_size = ALIGN_UP(new_size, ALIGNMENT);
	if (new_size == hdr->size) {
		write_flags(flags);
		return ptr; // We don't need to do extra work.
	}

	if (new_size > hdr->size) {
		header_t *next = hdr->next;

		if (next && next->is_free && (hdr->size + sizeof(header_t) + next->size) >= new_size) {
			hdr->size += sizeof(header_t) + next->size;
			hdr->next = next->next;
			if (hdr->next) hdr->next->prev = hdr;
			if (next == last_block) last_block = hdr;

			size_t excess_size = hdr->size - new_size;
			if (excess_size >= sizeof(header_t) + ALIGNMENT) {
				header_t *new_block = (header_t *) ((uint8_t *) ptr + new_size);
				new_block->size = excess_size - sizeof(header_t);
				new_block->is_free = true;
				new_block->next = hdr->next;
				new_block->prev = hdr;

				hdr->next = new_block;
				hdr->size = new_size;
				if (new_block->next) new_block->next->prev = new_block;
				if (new_block->next == NULL) last_block = new_block;
			}

			hdr->is_free = false;
			write_flags(flags);
			return ptr;
		}
	}

	void *new_ptr = malloc(new_size);
	if (new_ptr == NULL) {
		write_flags(flags);
		return NULL;
	}
	size_t copy_size = hdr->size < new_size ? hdr->size : new_size;
	memcpy(new_ptr, ptr, copy_size);
	free(ptr);
	write_flags(flags);
	return new_ptr;
}

#if defined (__is_libk)
void print_heap_header_data() { // NOTE: DEBUG FUNCTION
	header_t *current_block = first_block;
	while (current_block) {
		printf("Block %p size %zu is_free %d next %p prev %p\n", current_block, current_block->size, current_block->is_free, current_block->next, current_block->prev);
		current_block = current_block->next;
	}
	return;
}

extern void print_memory(void *, size_t);

void print_heap_memory_data() { // NOTE: ALSO A DEBUG FUNCTION
	header_t *current_block = first_block;
	while (current_block) {
		printf("Block %p size %zu is_free %d\n", current_block, current_block->size, current_block->is_free);
		if ((size_t) current_block->size < 112) {
			print_memory((void *) current_block, sizeof(header_t) + (size_t) current_block->size);
		} else {
			print_memory((void *) current_block, 128);
			printf("                 Omitted %d bytes of memory for readability.\n", (size_t) current_block->size - 112);
		}
		current_block = current_block->next;
	}
	return;
}

bool heap_check(void) {
	header_t *current = first_block;
	header_t *previous = NULL;
	size_t calculated_size = 0;

	// We need to do cycle detection first because otherwise while (current) gets stuck in a loop
	header_t *faster_current = first_block;
	while (faster_current && faster_current->next) {
		current = current->next;
		faster_current = faster_current->next->next;
		if (current == faster_current) return false; // we have a cycle!
	}

	// HAHAHAHAHA IT NEVER ENDS IT NEVER ENDS SEND HELP

	current = first_block;
	while (current) {
		if (current->prev != previous) return false; // Double-Linkedness Check
		if ((uintptr_t) current % ALIGNMENT || current->size % ALIGNMENT) return false; // Alignment Checks
		if (current->next && current->next->prev != current) return false; // Sanity check 1
		if (current->prev && current->prev->next != current) return false; // Sanity check 2
		if ((uint8_t *)current + sizeof(header_t) + current->size > (uint8_t *) heap_top) return false; // Header size check
		if ((uint8_t *) current < (uint8_t *) heap_start || (uint8_t *) current >= (uint8_t *) heap_top) return false; // OoB check
		calculated_size += sizeof(header_t) + current->size;

		previous = current;
		current = current->next;
	}

	if (last_block != previous || calculated_size != heap_size) return false;

	return true;
}
#endif

// heap.c - Oh wow, this is quite a bit, isn't it? This is heap.c, which contains a set of closely related functions that need
// to work together to maintain the "allocated heap" form of data. If you notice, there's a lot of pointer structs in here,
// which is why this place has the kindly-given nickname of POINTER HELL.