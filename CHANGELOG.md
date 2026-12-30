# Changelog

All notable changes to this project will be documented in this file.
###### yes i am using a strange SemVer it'll be fixed soon i promise

## Nova Quark [v0.1.9.5] - 30-Dec-2026
### Added
- A new name! (Quark)
- Higher-half kernel mapping during boot, with a little switcheroo to kick it off
- Physical Memory Manager (PMM) with a page-frame bitmap and small frame allocator
- Virtual Memory Manager (VMM) with dynamic page allocation (no disk allocation yet!)
- TLB invalidation using `invlpg` wherever page tables are modified
- Per-task page directory creation and destruction for master threads (aka. tasks/processes)
- `CR3` register switching in `context_switch()` to isolate threads from each other
- `_isolated_` and `_kernel_` wrappers around `create_thread()` for isolated task address spaces
- A GRUB parser that is literally only there for multiboot but it's cute and I like it
- the `%u` fmt specifier (how did I not already have this???)
- a Makefile option to sort my files by sizes so that I can regret my code choices
- A full Doxygen documentation refactor (help me) so that my autocomplete actually works
### Improved
- Moved `enable_paging()`'s arch-dependent madness into `loader.s`
- Cleaned up `link.ld` & `loader.s` and finally understood how linkerscript and assembly work (yay!)
- Reworked the whole interrupt handler to avoid macros and to separate ISQs and ISRs (with/without errors)
- Simplified the entire header file mess, again, for clangd to properly autocomplete
- Optimized `printf()` a bit
### Fixed
- `make clean` deleting compiled libraries (i.e. `libk.a` and `libc.a`) for some dumb reason???
- `abort()` failing to print on a newline and cutting its text across lines
- A minor `unsigned char` typecast bug in `memchr()`

## Nova Muon [v0.1.9.4] - 26-Dec-2026
###### Bit of a long break, eh?
### Added
- Mutexes
- Separate debug builds with overhead-inducing features
- Saving Interrupts
- thread_sleep()
- A magic number to ensure thread stability
- A tty mutex & related helpers
- A keyboard thread & related helpers
### Improved
- OS Header architecture and agnosticity
- tty architecture & thread safety
- keyboard driver architecture & interrupt speed
- Renamed the tty driver to the console driver because the naming makes more sense that way
### Fixed
- Disabled/Enabled interrupts leaking every other function
- A genuinely INFURIATING bug with idle_thread's context corrupting when switching from neutrino
- The accidental merging of vga text display & stdout formatting
- The accidental merging of the keyboard & stdin formatting
- The accidental merging of the vga and keyboard drivers (now it's the basis for a line discipline)

---

## Nova Muon [v0.1.9.3] - 24-Jul-2026
### Added
- Cleaner Makefile interface (Progress Bars!)
- Preemptive Scheduling
- Alignment Macros
- Idle & Reaper Threads
- Scheduler freezing for the debugger
- Manual yielding and self-blocking
- A heap integrity check
### Improved
- ANSI Parser logic
- free() Logic (I don't know how there's always an improvement)
- sbrk() Logic (Corner case management)
- IRQ Handler generation via macros
- Round-robin logic
- Input sanitation in the heap
### Fixed
- The Scheduler crashing after 2 context switches
- The heap not being thread-safe
- Thread returns triggering undefined behaviour
- The scheduler not being thread-safe (how does one forget this???)
- The scheduler disabling interrupts if you look at it the wrong way
- Literally 11 different overflow bugs in the heap

---

## Nova Muon [v0.1.9.2x] - NOT UPLOADED
### Added
- Cooperative Scheduling
- PIT Timer & Associated Driver
### Improved
- Memory allocation logic
- Code organisation and compilation
### Fixed
- Error where free() wouldn't shrink the heap
- Error where the Makefile wouldn't clean up all .o files

---

## Nova Muon [v0.1.9.1] - 12-Sep-2025
### Added
- Paging without disk switching
### Improved
- Memory allocation logic
- Code organisation and compilation
### Fixed
- Error where the heap initialiser would just not work

---

## Nova Electron [v0.1.9.0] - 12-Sep-2025
### Added
- Stack Smash Protection
### Improved
- Breakpoint Interrupt Logic (at least it's readable)
- Interrupt Handling Logic
### Fixed
- Error where going into Neutrino would randomly just freeze the keyboard

---

## Nova Electron [v0.1.8.9] - 23-Aug-2025
### NOTE: THIS IS THE FIRST ADDED ENTRY
### Added
- Kernel text scrolling and Internal Kernel Debugger (IKD)
- Breakpoint interrupt support
- ANSI Escape Key support
- Bootsplash with dynamic naming (e.g., XP, Vista)
- Switchable drivers with an agnostic kernel design
- A proper README.md and LICENSE, along with this very CHANGELOG.md

### Improved
- Fully modular build system for easier configuration
- Heap memory management improvements (malloc, free, calloc, realloc)
- Screen loading/saving for smoother display handling

### Fixed
- Various minor bugs and performance issues

---
