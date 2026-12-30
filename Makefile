HOST?=i686-elf
SCREEN?=vga
KEYBOARD?=ps2
TIMER?=pit
OS_SUBNAME?=Quark
OSNAME?=Nova $(OS_SUBNAME)
OSVERSION?=v0.1.9.5
ISONAME?=Nova$(OS_SUBNAME).iso
OSFULLNAME?=$(OSNAME) ($(OSVERSION))
BOOTSPLASH?=false
DEBUG?=false
ARCH:=$(shell if echo "$(HOST)" | grep -Eq 'i[[:digit:]]86-'; then echo i386; else echo "$(HOST)" | grep -Eo '^[[:alnum:]_]*'; fi)
SYSTEM_HEADER_PROJECTS=libc kernel
PROJECTS=libc kernel

MAKE=make
AR=$(HOST)-ar
AS=$(HOST)-as
CC=$(HOST)-gcc
GRUB=$(HOST)-grub

PREFIX=/usr
EXEC_PREFIX=$(PREFIX)
BOOTDIR=/boot
LIBDIR=$(EXEC_PREFIX)/lib
INCLUDEDIR=$(PREFIX)/include

CFLAGS=-O2 -g2 -m32
CPPFLAGS=
LDFLAGS=
LIBS=
VERBOSE:=0
SHELL_WIDTH := 60

ifeq ("$(VERBOSE)","1")
# We don't need progress bars if we're printing everything.
define PROGRESS_BAR
	:
endef
VMAKE_FLAGS=
else
# format: $(call PROGRESS_BAR tasks_done all_tasks current_task_name)
# if tasks_done=-1 will print full bar
define PROGRESS_BAR
	if [ $1 -lt 0 ]; then \
		i="$2"; \
		c='='; \
	else \
		i="$1"; \
		c='>'; \
	fi; \
	filled=$$(( $$i * $(SHELL_WIDTH) / $2 )); \
	[ "$$filled" -gt 0 ] || filled=1; \
	bar=$$( \
		printf '%*s' $$(( $$filled - 1 )) "" | tr ' ' '='; \
		printf '%s' "$$c" \
	); \
	printf "\r\033[2K[%-$(SHELL_WIDTH)s] %s %3d%%" \
		"$$bar" \
		"$3" \
		"$$(( $$i * 100 / $2 ))"
endef
VMAKE_FLAGS=-s --no-print-directory >/dev/null
# How to use:
# target-binaries:
#	@for i in $(shell seq 1 $(words $(TARGET_OBJS))); do \
#		target=$$(echo $(TARGET_OBJS) | cut -d' ' -f$$i); \
#		$(call PROGRESS_BAR, $$i, $(words $(TARGET_OBJS)), $$(basename $$target)); \
#		make $$target $(VMAKE_FLAGS); \
#	done
#	@$(call PROGRESS_BAR, -1, 1, Done)
#	@printf "\n"
endif

# Configure the cross-compiler to use the desired system root.
SYSROOT=sysroot/
PLAIN_CC=$(CC) --sysroot=$(SYSROOT)

# Work around the fact that -elf gcc targets don't have a system include directory because they're configured with --without-headers rather than --with-sysroot.
CC:=$(shell if echo "$(HOST)" | grep -Eq -- '-elf($$|-)'; then echo "$(PLAIN_CC) -isystem=$(INCLUDEDIR)"; else echo "$(PLAIN_CC)"; fi)

# The only reason I'm keeping this seperate is because I have a feeling I'll need to change this for userspace.
CFLAGS:=$(CFLAGS) -ffreestanding -fno-omit-frame-pointer -Wall -Werror -Wextra
LDFLAGS:=$(LDFLAGS)
LIBS:=$(LIBS) -nostdlib -lk -lgcc
ARCHDIR=arch/$(ARCH)

ifeq ("$(DEBUG)","true")
CFLAGS:=$(CFLAGS) -D__is_debug
CPPFLAGS:=$(CPPFLAGS) -D__is_debug
endif

include libc/make.config
include kernel/make.config
include kernel/$(ARCHDIR)/make.config
include libc/$(ARCHDIR)/make.config
CFLAGS:=$(CFLAGS) $(KERNEL_ARCH_CFLAGS)
KERNEL_CPPFLAGS:=$(CPPFLAGS)  -D__is_kernel -D__is_libk -Iinclude $(KERNEL_ARCH_CPPFLAGS)
LDFLAGS:=$(LDFLAGS) $(KERNEL_ARCH_LDFLAGS)
LIBS:=$(LIBS) $(KERNEL_ARCH_LIBS)
CFLAGS:=$(CFLAGS) $(ARCH_CFLAGS)

LIBC_CPPFLAGS:=$(CPPFLAGS) -D__is_libc -Iinclude $(ARCH_CPPFLAGS)
LIBK_CFLAGS:=$(LIBK_CFLAGS) $(KERNEL_ARCH_CFLAGS) -g2
LIBK_CPPFLAGS:=$(LIBK_CPPFLAGS) -D__is_libk $(KERNEL_ARCH_CPPFLAGS)
KERNEL_ARCH_OBJS:=$(strip $(KERNEL_ARCH_OBJS))
ARCH_FREEOBJS:=$(strip $(ARCH_FREEOBJS))

KERNEL_OBJS=\
kernel/$(ARCHDIR)/crti.o \
kernel/$(ARCHDIR)/crtbegin.o \
$(KERNEL_C_OBJS) \
kernel/$(ARCHDIR)/crtend.o \
kernel/$(ARCHDIR)/crtn.o \

LINKER_FILE=kernel/$(ARCHDIR)/link.ld

LINK_LIST=\
$(LDFLAGS) \
kernel/$(ARCHDIR)/crti.o \
kernel/$(ARCHDIR)/crtbegin.o \
$(KERNEL_C_OBJS) \
$(LIBS) \
kernel/$(ARCHDIR)/crtend.o \
kernel/$(ARCHDIR)/crtn.o \

HOSTEDOBJS=\
$(ARCH_HOSTEDOBJS) \

LIBC_OBJS=\
$(FREEOBJS) \
$(HOSTEDOBJS) \

LIBK_OBJS= $(FREEOBJS:.o=.libk.o)

#BINARIES=libc.a libk.a # Not ready for libc yet.
BINARIES=libk.a

.PHONY: all headers install-kernel install-libs grub-cfg build run clean cycle line-count \
quick-run Nova.iso NovaOS.iso iso debug quick-debug clean-iso kernel-binaries libc-binaries \
libk-binaries Done clean-build clean-libs

all: nova.kernel $(BINARIES)

# I'm pretty sure that this will change as I add more projects but whatever
headers:
	$(info Deleting the old system root directory...)
# I don't trust this to not delete my root so I'm hardcoding it in
	@rm -rf "sysroot/"
	$(info Building system root directory...)
	@mkdir -p "$(SYSROOT)"
	@mkdir -p $(SYSROOT)$(INCLUDEDIR)
	@mkdir -p $(SYSROOT)$(INCLUDEDIR)/arch
	$(info Copying headers...)
	@echo '#define OS_NAME "$(OSNAME)"\n#define OS_VERSION "$(OSVERSION)"\n#define \
	OS_FULL_NAME "$(OSFULLNAME)"\n// osname.h - The only purpose of this header \
	is to centralise our OS name in here.' > libc/include/sys/osname.h
	@cp -R */include/. $(SYSROOT)$(INCLUDEDIR)/.
	@cp -R kernel/$(ARCHDIR)/include/. $(SYSROOT)$(INCLUDEDIR)/arch/.

# And this part is because my clangd WILL NOT SHUT UP unless given a symlink:
	@rm -rf "$(SYSROOT)$(INCLUDEDIR)/arch"
	@ln -s ../../../kernel/$(ARCHDIR)/include $(SYSROOT)$(INCLUDEDIR)/arch

Done:
	@echo

kernel-binaries:
	$(info Compiling kernel binaries...)
	@for i in $(shell seq 1 $(words $(KERNEL_OBJS))); do \
		target=$$(echo $(KERNEL_OBJS) | cut -d' ' -f$$i); \
		$(call PROGRESS_BAR, $$i, $(words $(KERNEL_OBJS)), $$(basename $$target)); \
		$(MAKE) $$target $(VMAKE_FLAGS); \
	done
	@$(call PROGRESS_BAR, -1, 1, Done)
	@printf "\n"

libc-binaries:
	$(info Compiling libc binaries...)
	@for i in $(shell seq 1 $(words $(LIBC_OBJS))); do \
		target=$$(echo $(LIBC_OBJS) | cut -d' ' -f$$i); \
		$(call PROGRESS_BAR, $$i, $(words $(LIBC_OBJS)), $$(basename $$target)); \
		$(MAKE) $$target $(VMAKE_FLAGS); \
	done
	@$(call PROGRESS_BAR, -1, 1, Done)
	@printf "\n"

libk-binaries:
	$(info Compiling libk binaries...)
	@for i in $(shell seq 1 $(words $(LIBK_OBJS))); do \
		target=$$(echo $(LIBK_OBJS) | cut -d' ' -f$$i); \
		$(call PROGRESS_BAR, $$i, $(words $(LIBK_OBJS)), $$(basename $$target)); \
		$(MAKE) $$target $(VMAKE_FLAGS); \
	done
	@$(call PROGRESS_BAR, -1, 1, Done)
	@printf "\n"

nova.kernel: kernel/$(ARCHDIR)/link.ld $(BINARIES)
	$(MAKE) -j kernel-binaries
	$(info Linking kernel files into $@...)
	@$(CC) -T $(LINKER_FILE) -o $@ $(CFLAGS) $(LINK_LIST)
	$(info Linking GRUB Bootloader to $@...)
	@$(GRUB)-file --is-x86-multiboot nova.kernel

libc.a:
	$(MAKE) -j libc-binaries
	@$(info Compressing and Archiving libc.a...)
	@$(AR) rcs $@ $(LIBC_OBJS)

libk.a:
	$(MAKE) -j libk-binaries
	$(info Compressing and Archiving libk.a...)
	@$(AR) rcs $@ $(LIBK_OBJS)

kernel/$(ARCHDIR)/crtbegin.o kernel/$(ARCHDIR)/crtend.o:
	$(info Fetching $(@F)...)
	@OBJ=`$(CC) $(CFLAGS) $(LDFLAGS) -print-file-name=$(@F)` && cp "$$OBJ" $@

%.o: %.c
	$(info Compiling $(<F)...)
	@$(CC) -MD -c $< -o $@ -std=gnu11 $(CFLAGS) $(CPPFLAGS)

%.o: %.s
	$(info Assembling $(<F)..)
	@$(CC) -MD -c $< -o $@ $(CFLAGS) $(CPPFLAGS)

%.k.o: %.c
	$(info Compiling $(<F)...)
	@$(CC) -MD -c $< -o $@ -std=gnu11 $(CFLAGS) $(KERNEL_CPPFLAGS)

%.k.o: %.s
	$(info Assembling $(<F)..)
	@$(CC) -MD -c $< -o $@ $(CFLAGS) $(KERNEL_CPPFLAGS)

%.libk.o: %.c
	$(info Compiling $(<F)...)
	@$(CC) -MD -c $< -o $@ -std=gnu11 $(LIBK_CFLAGS) $(LIBK_CPPFLAGS)

%.libk.o: %.s
	$(info Assembling $(<F)..)
	@$(CC) -MD -c $< -o $@ $(LIBK_CFLAGS) $(LIBK_CPPFLAGS)

install-kernel: nova.kernel
	$(info Installing kernel...)
	@mkdir -p $(SYSROOT)$(BOOTDIR)
	@mv nova.kernel $(SYSROOT)$(BOOTDIR)

install-libs: $(BINARIES)
	$(info Installing libraries...)
	@mkdir -p $(SYSROOT)$(LIBDIR)
	@cp $(BINARIES) $(SYSROOT)$(LIBDIR)

build: headers install-libs install-kernel

grub-cfg:
	$(info Creating the grub configuration directory...)
	@mkdir -p isodir/boot/grub
	@cp $(SYSROOT)$(BOOTDIR)/nova.kernel isodir/boot/nova.kernel

	@if [ "$(BOOTSPLASH)" = "true" ]; then \
		echo "Bootsplash enabled."; \
		cp -r kernel/$(ARCHDIR)/grub isodir/boot/; \
		echo '\nmenuentry "$(OSFULLNAME)" {\nmultiboot /boot/nova.kernel\nboot\n}' >> isodir/boot/grub/grub.cfg; \
		cp kernel/kernel/bootsplash.png isodir/boot/grub/bootsplash.png; \
	else \
		echo "Bootsplash not enabled."; \
		echo 'set timeout=0\nset menu_hidden=true\nmenuentry "$(OSNAME)" {\nmultiboot /boot/nova.kernel\nboot\n}' \
		> isodir/boot/grub/grub.cfg; \
	fi

$(ISONAME) NovaOS.iso Nova.iso iso: build grub-cfg
	$(info mkrescue-ing $(ISONAME)...)
	@$(GRUB)-mkrescue -o $(ISONAME) isodir 2>/dev/null
	@$(MAKE) clean-build

run: $(ISONAME)
	$(info Emulating on $(ARCH) QEMU with en-us keyboard on cdrom...)
	$(info Make sure to quit QEMU using the close button and not CTRL+C to continue any processes.)
	@qemu-system-$(ARCH) -k en-us -cdrom $(ISONAME) 2>/dev/null

quick-run:
	$(info Emulating on $(ARCH) QEMU with en-us keyboard on cdrom...)
	@qemu-system-$(ARCH) -k en-us -cdrom $(ISONAME) 2>/dev/null

debug:
	@$(MAKE) $(ISONAME) DEBUG=true
	$(info Emulating on $(ARCH) QEMU with en-us keyboard on cdrom...)
	@(qemu-system-$(ARCH) -k en-us -s -S -cdrom $(ISONAME) 2>/dev/null &)
	$(info Starting gdb...)
	@(sleep 1 && gdb sysroot/boot/nova.kernel)
	@$(MAKE) clean-build

quick-debug:
	$(info Emulating on $(ARCH) QEMU with en-us keyboard on cdrom...)
	@(qemu-system-$(ARCH) -k en-us -s -S -cdrom $(ISONAME) 2>/dev/null &)
	$(info Starting gdb...)
	@(sleep 1 && gdb sysroot/boot/nova.kernel)

clean-build:
	$(info Deleting Objects and Dependancies...)
	@rm -rf $(KERNEL_OBJS) $(LIBC_OBJS) $(LIBK_OBJS) *.o */*.o */*/*.o */*/*/*.o */*/*/*/*.o */*/*/*/*/*.o
	@rm -rf $(KERNEL_OBJS:.o=.d) $(LIBC_OBJS:.o=.d) $(LIBK_OBJS:.o=.d) *.d */*.d */*/*.d */*/*/*.d */*/*/*/*.d */*/*/*/*/*.d
	$(info Deleting file structures...)
	@rm -rf isodir "isodir 2"
	$(info Deleting generated headers...)
	@rm -rf libc/include/sys/osname.h
	$(info Run rm -f $(ISONAME) or make clean-iso to remove the .iso file.)
	$(info And run make clean-libs to delete the static libraries. NOTE: They won't be recompiled if you don't delete them.)

clean-libs:
	$(info Deleting static libraries...)
	@rm -rf *.a */*.a */*/*.a */*/*/*.a */*/*/*/*.a

clean-iso:
	$(info Deleting iso... (did you really need a target for this?))
	@rm -rf $(ISONAME) sysroot\ 2

clean: clean-build clean-iso

cycle: run clean-iso

line-count:
	$(info Finding line count across .c, .h, .config, Makefile, .ld, .s, .config, and .cfg...)
	@find . -type d \( -name .git -o -name sysroot \) -prune -o -type f \( -name "*.c" -o -name "*.h" -o -name \
	"*.cpp" -o -name "*.ld" -o -name "*.cfg" -o -name "*.s" -o -name "*.config" -o -name "Makefile" \) -print0 | \
	xargs -0 wc -l | tail -n 1

sort-size:
	$(info Dumping files by size from smallest to largest... (note: unicode and images counted too))
	@find . -type d \( -name .git -o -name sysroot \) -prune -o -type f \( -name "*.c" -o -name "*.h" -o -name \
	"*.cpp" -o -name "*.ld" -o -name "*.cfg" -o -name "*.s" -o -name "*.config" -o -name "Makefile" \) -not -exec \
	wc -l {} + | sort -n

check-duplicates:
	$(info Finding duplicate filenames...)
	@find . -type f =printf '%f\t%p\n' | sort | uniq -d -w 100

-include $(KERNEL_OBJS:.o=.d)
-include $(LIBC_OBJS:.o=.d)
-include $(LIBK_OBJS:.o=.d)

# Makefile - the program that brings the whole OS together; it's what compiles and links all the code found.
# P.S. i'm never switching to cmake