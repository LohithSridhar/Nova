#pragma once

#define ALIGNMENT 16
#define ALIGN_UP(size, align)   (((size) + ((align) - 1)) & ~((align) - 1))
#define ALIGN_DOWN(size, align) ((size) & ~((align) - 1))
#define IS_ALIGNED(size, align) (((size) & ((align) - 1)) == 0)

#define THREAD_NAME_LEN 32
#define THREAD_STACK_SIZE 4096

#define GDT_ENTRIES 4
#define KERNEL_VIRTUAL_BASE 0xC0000000 // Again, this is 3 GB, but it's the standard so we're keeping it the same for now
#define KERNEL_STACK_TOP (KERNEL_VIRTUAL_BASE + 0x200000)

// params.h - This header's a massive control room for all necessary numbers in the OS
// that aren't big enough to warrant their own headers.