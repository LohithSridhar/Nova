# Changelog

All notable changes to this project will be documented in this file.
###### yes i am using a decimal SemVer it just feels cleaner okay

## Nova Muon [v0.1.9.4] - 25-Dec-2026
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
