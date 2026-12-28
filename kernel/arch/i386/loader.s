# Declare constants for the multiboot header.
.set ALIGN,    1<<0             # align loaded modules on page boundaries
.set MEMINFO,  1<<1             # provide memory map
.set FLAGS,    ALIGN | MEMINFO  # this is the Multiboot 'flag' field
.set MAGIC,    0x1BADB002       # 'magic number' lets bootloader find the header
.set CHECKSUM, -(MAGIC + FLAGS) # checksum of above, to prove we are multiboot

.set KERNEL_VIRTUAL_BASE, 0xC0000000 # I dislike having to put this value so many places
# At least it's under the same name so I can grep for it later...?

# Declare a header as in the Multiboot Standard.
.section .multiboot
.align 4
.long MAGIC
.long FLAGS
.long CHECKSUM

# reserve room for all the boot_page tables/directories
.section .boot.bss, "aw", @nobits
.align 4096
boot_page_directory:
	.skip 4096
boot_page_table_1:
	.skip 4096
boot_page_table_2:
	.skip 4096

# Reserve a stack for the initial thread.
.section .bss
.align 16
stack_bottom:
	.skip 16384 # 16 KiB
stack_top:

# We move start here to set up the paging in a different spot before jumping
.section .boot.text, "ax"
.global _start
.type _start, @function
_start:
	movl %eax, %esi # save the multiboot magic values
	movl %ebx, %edi # save the multiboot info's pointer

	# map the first 8 MiB (2048 frames of 4 KiB) into the tables
	movl $boot_page_table_1, %edx
	movl $0x00000003, %eax # physical start at 0x0, Currently Present, RW, Supervisor Perms
	movl $2048, %ecx # Amount of frames in one of the tables
1:
	movl %eax, (%edx)
	addl $4096, %eax
	addl $4, %edx
	loop 1b

	# PD Entry 0 & 1 are an identity map for lower half (0x00000000...0x007FFFFF)
	movl $boot_page_table_1, %eax
	orl $0x3, %eax
	movl %eax, boot_page_directory

	movl $boot_page_table_2, %eax
	orl $0x3, %eax
	movl %eax, boot_page_directory + 4

	# PD Entry 768 & 769 are for the higher half (0xC0000000...0xC07FFFFF)
	movl $boot_page_table_1, %eax
	orl $0x3, %eax
	movl %eax, boot_page_directory + 768 * 4

	movl $boot_page_table_2, %eax
	orl $0x3, %eax
	movl %eax, boot_page_directory + 769 * 4
	
	# Load CR3 and enable paging (le gulp...) (yes we're bypassing paging init for now)
	movl $boot_page_directory, %ecx
	movl %ecx, %cr3

	movl %cr0, %ecx
	orl $0x80000000, %ecx
	movl %ecx, %cr0

	# LET ME OOOOOUT
	lea higher_half_entry, %ecx
	jmp *%ecx
.size _start, . - _start

# The kernel entry point.
.section .text
.type higher_half_entry, @function
higher_half_entry:
	# Obliterate the lower half identity map
	# (We don't need it and we're not touching it till userspace)
	movl $0, boot_page_directory + KERNEL_VIRTUAL_BASE
	movl $0, boot_page_directory + KERNEL_VIRTUAL_BASE + 4
	movl %cr3, %ecx
	movl %ecx, %cr3

	# Higher half stack!
	movl $stack_top, %esp

	# We now have to pass the multiboot info to kernel_main using cdecl
	# Arguments are (uint32_t magic, void *multiboot_info)
	addl $KERNEL_VIRTUAL_BASE, %edi
	pushl %edi
	pushl %esi
	call arch_parse_boot_info
	addl $8, %esp # clean up the 2 args according to cdecl

	# %eax now has our boot_info_t *!
	pushl %eax
	# Transfer control to the main kernel, with our boot info.
	call kernel_main

	# For now, this should never be called.
	call kernel_exit

	# Hang if kernel_main unexpectedly returns.
	cli
2:	hlt
	jmp 2b
.size higher_half_entry, . - higher_half_entry

# loader.s - GRUB based multiboot standard header for loading the kernel. This is also crt0, if you're curious.
