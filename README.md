# Nova Quark (v0.1.9.5)

_A hobby operating system for x86, featuring plug-and-play drivers, a preemptive priority-based scheduler, isolated virtual address spaces, and a comprehensive kernel to test it. Made for educational use by me, Lohith._

---

## Table of Contents

- [Features](#features)
- [Screenshots](#screenshots)
- [Getting Started](#getting-started)
- [Roadmap](#roadmap)
- [Contributing](#contributing)
- [License](#license)
- [Credits](#credits)

## Features

- Heap memory management (`malloc`, `free`, `calloc`, and `realloc`)
- Breakpoint interrupts & IRQ/ISR exception handling
- Kernel text scrolling & IKD (Internal Kernel Debugger)
- Bootsplashes with GNU GRUB 2.12 alongside multiboot memory map parsing
- Agnostic Kernel & Switchable Drivers
- Console & Keyboard Driver with ANSI & Scrolling support
- Preemptive & Cooperative Scheduling with per-task `CR3` address space isolation
- Scheduling primitives (mutexes, `thread_sleep()`, `thread_join()`, and thread wrappers)
- A higher-half kernel with dynamic paging, a bitmap-based PMM, and a VMM
- Full Doxygen-style documentation across all kernel and `libc`/`libk` headers

---

## Screenshots

![Bootsplash](images/bootsplash.png)
![Cheating a Guessing Game](images/usage.gif)

---

## Getting Started

**Requirements**
- x86 emulator: currently only tested on QEMU (`qemu-system-i386`)
- GCC cross-compiler (`i686-elf-gcc`)
- GNU cross-binutils (`i686-elf-binutils`)
- GNU Make

**Unfortunately, the build system only currently works in MacOS ¯\\\_(ツ)_/¯**

 I'll fix it soon, but until then Windows & Linux have to rely on Github Releases! Sorry!

**Building**

```
git clone https://github.com/LohithSridhar/Nova
cd Nova
make iso
```

**Running**
```
make quick-run
```
_Or, if you haven't built yet,_ `make run`.

**NOTE**: The Bootsplash is off by default. Do `make iso/run/cycle BOOTSPLASH=true` for it to be on (NOTE: DOES NOT WORK WITH `quick-run`).

**Cleaning**
```
make clean
```
_Or, if you want to run and clean quickly,_ `make cycle`.

Remember to clean after running the program if making changes, as `make iso` assumes that no `*.o` or `*.d` files exist yet.

---

## Roadmap

- [x] Basic Non-Switching Paging
- [x] Multithreading
- [x] Best-Fit Memory Management
- [x] Mutexes
- [x] New Name (again) (Quark)
- [x] Higher Half Kernel
- [x] Dynamic Paging
- [ ] Disk Driver & initrd
- [ ] SMP & Multicoring
- [ ] Thread Prioritization
- [ ] Improved IKD with Stack Traceback
- [ ] Grand Refactor!

---

## Contributing

Contributions and suggestions are welcome!  
Feel free to open issues or send pull requests.

---

## License

This project is licensed under the GNU General Public License v3.0 (GPLv3).

You can view the full license text [here](LICENSE).

This ensures that the project and any derivatives remain free and open-source under the same license.

---

## Credits

- Lead Developer: Lohith (more like _only_ developer, but okay)
- Formerly Inspired by the [OSDev Wiki](https://wiki.osdev.org/Main_Page) (although not in the attitude), Namely their [Meaty Skeleton](https://wiki.osdev.org/Meaty_Skeleton) OS Structure, although this has evolved into its own thing with time.