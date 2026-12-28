#include <stdio.h>
#include <stdlib.h>
#if defined(__is_libk)
#include <sys/osname.h>
#include <arch/interrupts.h>
extern void halt(void);
#endif

__attribute__((__noreturn__))
void abort(const char* cause) {
#if defined(__is_libk)
	// TODO: Add proper kernel panic.
	printf("\n\e[31;40m%s: kernel: PANIC: abort()\n", OS_NAME);
	printf("\e[1mCause: %s\n", cause);
	printf("\e[30;101m%s\n", "FATAL ERROR");
	printf("\e[0;31m%s\n", "Restart the machine to reset the system.");
	disable_interrupts();
	halt();
#else
	// TODO: Abnormally terminate the process as if by SIGABRT.
	printf("Program: abort() due to cause:%s\n", cause);
#endif
	while (1) {};
	__builtin_unreachable();
}

// abort.c - also called panic, as it's what causes the kernel panic, abort is the function that terminates a program. This is
// still to be done, as we don't have program-to-program interfaces and commands like SIGABRT and SIGKILL yet.