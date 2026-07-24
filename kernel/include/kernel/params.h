#pragma once

#define ALIGNMENT 16
#define ALIGN_UP(size, align)   (((size) + ((align) - 1)) & ~((align) - 1))
#define ALIGN_DOWN(size, align) ((size) & ~((align) - 1))
#define IS_ALIGNED(size, align) (((size) & ((align) - 1)) == 0)

// params.h - This header's a miscellaneous box for all necessary features of an OS
// that aren't big enough to warrant their own headers.