#include <kernel/neutrino.h>
#include <kernel/scheduler.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arch/interrupts.h>
#include <stdbool.h>
#include <ctype.h>
#include <sys/osname.h>
#ifdef __is_debug
#include <kernel/sync.h>
#endif

#define IS_SPECIAL (c == 0x00 || c == 0xFF || c == 0x0A || c == 0x08)
#define IS_PRINTABLE (c >= 0x20 && c <= 0x7E)
#define IS_EXT_PRINTABLE (c >= 0x80 && c <= 0xFE)

extern void print_heap_header_data(void);
extern void print_heap_memory_data(void);
extern bool heap_check(void);

void print_memory(void *addr, size_t len) {
	uint8_t *p = (uint8_t *)addr;
	putchar(' '); putchar(218); for (int i = 3; i <= 61; i++) putchar(196);
	putchar(210); for (int i = 63; i < 79; i++) putchar(196); putchar(191);
    putchar('\n');
	for (size_t i = 0; i < len; i += 16) {
		putchar(' ');
		putchar(179);
		printf(" %08X: ", (unsigned)(uintptr_t)(p + i));
		for (size_t j = 0; j < 16; j++)
			if (i + j < len-1) printf("%02X ", p[i+j]);
			else if (i + j < len) printf("%02X", p[len-1]);
			else printf(" XX"); // padding
		if ((i + 16) >= len) putchar(' ');
		putchar(186);
		for (size_t j = 0; j < 16; j++) {
			uint8_t c = p[i+j];
			if (i + j < len) printf("%c", !IS_SPECIAL && (IS_PRINTABLE || IS_EXT_PRINTABLE) ? c : '.');
			else printf(" ");
		}

		putchar(179);
		putchar('\n');
	}

	putchar(' '); putchar(192); for (int i = 3; i <= 61; i++) putchar(196);
	putchar(208); for (int i = 63; i < 79; i++) putchar(196); putchar(217);
	putchar('\n');
}

int convert_to_hex(int value) {
	// This assumes that the value is a hex number with all digits in decimal (eg. 0x16 -> 0x10)
	int result = 0;
	int multiplier = 1;

	while (value > 0) {
		int digit = value % 16;
		if (digit > 9) {
			// Invalid
			return 0xFFFFFFFF;
		}

		result += digit * multiplier;
		multiplier *= 10;
		value /= 16;
	}

	return result;
}

void debugger() {
	char command[15];
	char arg1[12];
	unsigned int arg2 = 0;
	unsigned int arg3 = 1;
	while (1) {
		printf("\e[32;40mroot> \e[0m"); // TODO: think of something creative to put here
		scanf("%s %s %X %X", command, arg1, &arg2, &arg3); // INFO: Yes, this does mean that commands are remembered without
		// Clearing the arguments, but that's intentional; pressing enter for now just runs the command again.
		for (int i = 0; command[i] != '\0'; i++) command[i] = tolower(command[i]);
		for (int i = 0; arg1[i] != '\0'; i++) arg1[i] = tolower(arg1[i]);
		printf("\e[94;40m");
		if (!strcmp(command, "exit") || !strcmp(command, "quit") || !strcmp(command, "continue") || !strcmp(command, "c")) {
			break;
		} else if ((!strcmp(command, "print") || !strcmp(command, "p"))&& *arg1) {
			if (!strcmp(arg1, "heap_headers") || !strcmp(arg1, "heapheaders") || !strcmp(arg1, "heap-headers") ||
			!strcmp(arg1, "hh")) {printf("printing heap header data...\n"); print_heap_header_data();}
			else if (!strcmp(arg1, "heap_memory") || !strcmp(arg1, "heapmemory") || !strcmp(arg1, "heap-memory") ||
			!strcmp(arg1, "hm")) {printf("printing heap memory data...\n"); print_heap_memory_data();}
			else if (!strcmp(arg1, "threads") || !strcmp(arg1, "t")) {printf("printing thread header data...\n"); scheduler_print();}
#ifdef __is_debug
			else if (!strcmp(arg1, "mutexes") || !strcmp(arg1, "mx")) {printf("printing mutex info...\n"); print_mutex();}
#endif
			else if (!strcmp(arg1, "registers") || !strcmp(arg1, "regs") || !strcmp(arg1, "reg") ||
			!strcmp(arg1, "r")) {printf("printing registers...\n"); print_registers();}
			else if (!strcmp(arg1, "memory") || !strcmp(arg1, "mem") || !strcmp(arg1, "m")) {printf("printing memory...\n");
			printf("0d%p 0x%X\n", (void *) arg2, (size_t) arg3); print_memory((void *) arg2, (size_t) arg3);}
			else if (!strcmp(arg1, "stack") || !strcmp(arg1, "s")) {printf("printing stack...\n"); print_stack();}
			else printf("\e[35mprint: unrecognised subcommand: \e[91m%s\e[35m\nType \"help\" for valid subcommands.\n", arg1);
		} else if (!strcmp(command, "convert") || !strcmp(command, "conv") || !strcmp(command, "cnv")) {
			if (!strcmp(arg1, "hexadecimal") || !strcmp(arg1, "hex") || !strcmp(arg1, "h"))
				printf("hexadecimal(%X) = 0x%X\n", arg2, convert_to_hex(arg2));
			else if (!strcmp(arg1, "decimal") || !strcmp(arg1, "dec") || !strcmp(arg1, "d"))
				printf("decimal(0x%X) = %d\n", arg2, arg2);
			else printf("\e[35mconvert: unrecognised base: \e[91m%s\e[35mtype \"help\" for valid bases.\n", arg1);
		} else if (!strcmp(command, "abort") || !strcmp(command, "panic")) {
			abort("Neutrino caused panic.");
		} else if (!strcmp(command, "version") || !strcmp(command, "ver") || !strcmp(command, "v")) {
			printf("%s version %s\n", OS_NAME, OS_VERSION);
		} else if (!strcmp(command, "assert") || !strcmp(command, "ass") || !strcmp(command, "a")) {
			if (!strcmp(arg1, "heap_integrity") || !strcmp(arg1, "heapintegrity") || !strcmp(arg1, "heap-integrity") ||
			!strcmp(arg1, "hi")) {printf("Asserting heap integrity...\n"); printf(heap_check() ? "\e[92mHeap is working as expected!\e[0m\n" : "\e[91mHeap is corrupted.\e[0m\n");}
			else if (!strcmp(arg1, "scheduler_integrity") || !strcmp(arg1, "schedulerintegrity") || !strcmp(arg1, "scheduler-integrity") ||
			!strcmp(arg1, "si")) {printf("Asserting scheduler integrity...\n"); printf(thread_check() ? "\e[92mScheduler is working as expected!\e[0m\n" : "\e[91mScheduler is corrupted.\e[0m\n");}
#ifdef __is_debug
			else if (!strcmp(arg1, "mutex_integrity") || !strcmp(arg1, "mutexintegrity") || !strcmp(arg1, "mutex-integrity") ||
			!strcmp(arg1, "mi")) {printf("Asserting mutex integrities...\n"); printf(mutex_check() ? "\e[92mMutexes are working as expected!\e[0m\n" : "\e[91mMutexes are corrupted.\e[0m\n");}
#endif
			else printf("\e[35massert: unrecognised assertion: \e[91m%s\e[35m\nType \"help\" for valid subcommands.\n", arg1);
		} else if (!strcmp(command, "help") || !strcmp(command, "man") || !strcmp(command, "h")) {
			printf("Neutrino - IKD for NovaOS - Manual\n");
			printf("Available commands:\nexit/quit/continue/c - quit Neutrino and continues the program.\n");
			printf("help/man/h - print out this instruction manual.\nabort/panic - cause a kernel panic.\n");
			printf("version/ver/v - print the name and version number of the OS.\n");
			printf("convert/conv/cnv - convert between base-16 and base-10 based on next argument:\n");
			printf("\e[34;40m\thexadecimal/hex/h - convert a base-10 number to base-16.\n");
			printf("\tdecimal/dec/d - convert a base-16 number to base-10.\n");
			printf("\e[94;40mprint/p - print relevant data. Available print subcommands:\n");
			printf("\e[34;40m\tstack/s - print stack region.\n\tregisters/regs/reg/r - print registers.\n");
			printf("\tmemory - print memory region based on next arguments:\n\t\tmemory region start\n\t\tmemory region size\n");
			printf("\theap_headers/hh - print the header information of all heap blocks.\n");
			printf("\theap_memory/hm - print the header and memory info of the blocks.\n");
			printf("\tthreads/t - prints the header information of all threads.\n");
#ifdef __is_debug
			printf("\tmutex/mx - prints the information of all mutexes.\n");
#endif
			printf("\e[94;40massert/ass/a - assert the integrity of system processes. Available assertions:\n");
			printf("\e[34;40m\theap_integrity/hi - assert the stability of the heap.\n");
			printf("\tscheduler_integrity/si - assert the stability of the scheduler.\n");
#ifdef __is_debug
			printf("\tmutex_integrity/mi - assert the stability of all mutexes & the linked list that contains them.\n");
#endif
			printf("\e[94;40mNote that any underscores (_) are interchangable with dashes (-) or nothing ().\n");
		} else {
			printf("\e[35;40mUnrecognised command: ");
			printf("\e[91;40m%s\n", command);
			printf("\e[35;40mType \"help\" for valid commands.\n");
		}
	}
	return;
}

extern void neutrino_init(void);
extern void neutrino_fini(void);

extern thread_t *idle_thread;

void enter_neutrino() {
	scheduler_freeze();
	neutrino_init();
	printf("\e[90;40m%s - Neutrino, the Internal Kernel Debugger\n", OS_NAME);

	debugger();

	neutrino_fini();
	scheduler_release();
	return;
}

// neutrino.c - The architecture-agnostic part of Neutrino. Contains the debugging shell and the heap and memory printfs.