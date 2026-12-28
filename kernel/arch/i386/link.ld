ENTRY(_start)

/* This is adjustible; 0xC0000000 means 1 GB higher "half", but we can also
 * set it as 0x80000000 for an actual half, or anywhere below 0xF0000000 */
KERNEL_VIRTUAL_BASE = 0xC0000000;

SECTIONS
{
	/* This is the physical memory root for the bootloader!
	 * It's set at 1 MB from the root because that's what GRUB prefers. */
	. = 0x100000;

	/* This is where the physically-rooted boot stuff goes */
	.boot ALIGN(4K) :
	{
		*(.multiboot)
		*(.boot.text)
	}

	/* BSS has to go outside due to it being RW and boot being RX */
	.boot.bss ALIGN(4K) (NOLOAD) :
	{
		*(.boot.bss)
	}

	/* This is where the virtual stuff starts! */
	. += KERNEL_VIRTUAL_BASE;

	__kernel_virtual_start = .;
	__kernel_physical_start = . - KERNEL_VIRTUAL_BASE;

	.text ALIGN(4K) : AT(ADDR(.text) - KERNEL_VIRTUAL_BASE)
	{
		*(.text)
	}

	.rodata ALIGN(4K) : AT(ADDR(.rodata) - KERNEL_VIRTUAL_BASE)
	{
		*(.rodata*)
	}

	.data ALIGN(4K) : AT(ADDR(.data) - KERNEL_VIRTUAL_BASE)
	{
		*(.data*)
	}

	.bss ALIGN(4K) : AT(ADDR(.bss) - KERNEL_VIRTUAL_BASE)
	{
		*(COMMON)
		*(.bss)
	}

	/* Define heap immediately after .bss and aligned */
	.heap ALIGN(4K) : AT(ADDR(.heap) - KERNEL_VIRTUAL_BASE)
	{
		__heap_start = .;
		/* Reserve 960KB for heap (0xF0000) to avoid overlapping stack */
		. = . + 0xF0000;
		__heap_end = .;
	}

	/* Align and place GDT, TSS, IDT after heap */
	. = ALIGN(4K);

	/* Yes, we did just align, but just in case! */
	.gdt ALIGN(4K) : AT(ADDR(.gdt) - KERNEL_VIRTUAL_BASE)
	{
		*(.gdt)
	}

	. = ALIGN(4K);

	.tss ALIGN(4K) : AT(ADDR(.tss) - KERNEL_VIRTUAL_BASE)
	{
		*(.tss)
	}

	. = ALIGN(4K);

	.idt ALIGN(4K) : AT(ADDR(.idt) - KERNEL_VIRTUAL_BASE)
	{
		*(.idt)
	}

	/* Define stack region explicitly with symbols, just after IDT */
	. = ALIGN(4K);

	/* This one's just in case; PROVIDE only adds variables if they aren't already there, which they are in loader.s */
	PROVIDE(stack_top = . + 0x4000); /* 16 KB stack size */
	PROVIDE(stack_bottom = .);

	/* No actual section content for stack as stack grows down from stack_top */

	/* We're at the end of the kernel section; we can terminate here */
	__kernel_virtual_end = .;
	__kernel_physical_end = . - KERNEL_VIRTUAL_BASE;
}

/* link.ld - The linker file designed to link the entire kernel together. Temporary until the initrd and diskutil work. */