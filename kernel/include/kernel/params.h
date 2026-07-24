#pragma once

#define ALIGNMENT 16
#define ALIGN_UP(size, align)   (((size) + ((align) - 1)) & ~((align) - 1))
#define ALIGN_DOWN(size, align) ((size) & ~((align) - 1))
#define IS_ALIGNED(size, align) (((size) & ((align) - 1)) == 0)