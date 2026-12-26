#include <stdio.h>
#if defined (__is_libk)
#include <drivers/console.h>
#include <string.h>
#endif

int puts(const char* string) {
#if defined (__is_libk)
	console_writestring(string);
#else
	// TODO: write syscall
#endif
	return strlen(string);
}

// puts.c - this is the smallest one I've ever done. It's a simple console wrapper that prints a clean string.