#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <arch/io.h>
#include <drivers/console.h>
#include <kernel/cursor.h>
#include <kernel/params.h>
#include <kernel/kernel_init.h>
#include <kernel/scheduler.h>
#include <kernel/sync.h>

// VGA Screen Buffer Dimensions and Memory Location
// vga_color - VGA colour standard definition. Very cursed.
typedef enum {
	VGA_BLACK = 0,
	VGA_BLUE,
	VGA_GREEN,
	VGA_CYAN,            // Damn, I wish I could call this teal
	VGA_RED,
	VGA_MAGENTA,
	VGA_BROWN,
	VGA_LIGHTGRAY,
	VGA_DARKGRAY,
	VGA_LIGHTBLUE,       // I call it sky but light works as well
	VGA_LIGHTGREEN,      // Too saturated to be "light" but ok
	VGA_LIGHTCYAN,       // Isn't this Cyan?
	VGA_LIGHTRED,
	VGA_LIGHTMAGENTA,
	VGA_LIGHTBROWN,      // Look, I get that this is a standard but
	VGA_WHITE = 15       // WHAT THE HELL???
} vga_color;

vga_color console_to_vga_color(console_color_t col) {
	// Maps abstract CONSOLE colors to VGA's color space.
	static const uint8_t table[] = {
		VGA_BLACK,      // CONSOLE_COLOR_BLACK
		VGA_RED,        // CONSOLE_COLOR_RED
		VGA_GREEN,      // CONSOLE_COLOR_GREEN
		VGA_BROWN,      // CONSOLE_COLOR_YELLOW
		VGA_BLUE,       // CONSOLE_COLOR_BLUE
		VGA_MAGENTA,    // CONSOLE_COLOR_MAGENTA
		VGA_CYAN,       // CONSOLE_COLOR_CYAN
		VGA_LIGHTGRAY,  // CONSOLE_COLOR_WHITE
		VGA_DARKGRAY,   // CONSOLE_COLOR_GRAY
		VGA_LIGHTRED,   // CONSOLE_COLOR_BRIGHT_RED
		VGA_LIGHTGREEN, // CONSOLE_COLOR_BRIGHT_GREEN
		VGA_LIGHTBROWN,// CONSOLE_COLOR_BRIGHT_YELLOW
		VGA_LIGHTBLUE,  // CONSOLE_COLOR_BRIGHT_BLUE
		VGA_LIGHTMAGENTA, // CONSOLE_COLOR_BRIGHT_MAGENTA
		VGA_LIGHTCYAN,  // CONSOLE_COLOR_BRIGHT_CYAN
		VGA_WHITE       // CONSOLE_COLOR_BRIGHT_WHITE, CONSOLE_COLOR_DEFAULT
	};
	if (col < sizeof(table)/sizeof(*table))
		return table[col];
	return VGA_WHITE; // fallback
}

uint8_t entry_color(console_color_t fg_color, console_color_t bg_color) {
	return console_to_vga_color(fg_color) | console_to_vga_color(bg_color) << 4;
}

inline uint16_t console_entry(unsigned char character, uint8_t color) {
	return (uint16_t) character | (uint16_t) color << 8;
}

#define CONSOLE_DEFAULT entry_color(CONSOLE_COLOR_WHITE, CONSOLE_COLOR_BLACK)
#define CONSOLE_DEBUG entry_color(CONSOLE_COLOR_MAGENTA, CONSOLE_COLOR_BRIGHT_MAGENTA) // the inversion is intentional

#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define MAX_VGA_INDEX (VGA_HEIGHT * VGA_WIDTH - 1)
#define VGA_CTRL_REGISTER 0x3D4
#define VGA_DATA_REGISTER 0x3D5
#define SCREEN_STRIDE (VGA_WIDTH * VGA_HEIGHT)

static inline size_t screen_index(size_t x, size_t y) {
	return y * VGA_WIDTH + x;
}

static inline size_t index_to_x(size_t index) {
	return index % VGA_WIDTH;
}

static inline size_t index_to_y(size_t index) {
	return (index - index_to_x(index)) / VGA_WIDTH;
}

static volatile uint16_t *const VGA_MEMORY = (volatile uint16_t *)(KERNEL_VIRTUAL_BASE + 0xB8000);
static bool console_initialized = false;
mutex_t console_mutex;

// Cursor Settings
static size_t console_row, console_column;
static uint16_t cursor_position;
static uint8_t console_color;
static uint8_t console_color_public;
static volatile uint16_t *console_buffer; // Actual screen buffer

// Our custom screenbuffer
#define SCREENBUFFER_SIZE 500
static uint16_t screen_buffer[SCREENBUFFER_SIZE * SCREEN_STRIDE];
static uint16_t buffer_copy[SCREENBUFFER_SIZE * SCREEN_STRIDE];
static size_t console_row_copy, console_column_copy, console_color_copy, console_color_public_copy;
static uint16_t current_buffer_pos, current_buffer_max, current_buffer_min;
static uint16_t current_buffer_pos_copy, current_buffer_max_copy, current_buffer_min_copy;

extern bool in_atomic(void); // this feels like a stopgap but apparently isn't (at least for now)

static inline void console_lock(void) {
	if (!in_atomic()) {
		mutex_lock(&console_mutex);
	}
}

static inline void console_unlock(void) {
	if (!in_atomic()) {
		mutex_unlock(&console_mutex);
	}
}

static inline void console_update_buffer(size_t x, size_t y) {
	screen_buffer[current_buffer_pos * VGA_WIDTH + screen_index(x, y)] = console_buffer[screen_index(x, y)];
}

static void console_putentryat(unsigned char c, uint8_t color, size_t x, size_t y) {
	const size_t index = screen_index(x, y);
	console_buffer[index] = console_entry(c, color);
	console_update_buffer(x, y);
}

static inline void console_set_cursor_location(int x, int y) {
	if (screen_index(x, y) <= MAX_VGA_INDEX) cursor_position = screen_index(x, y);
}

static void console_update_cursor_location_internal(void) {
	outb(VGA_CTRL_REGISTER, 0x0F);
	outb(VGA_DATA_REGISTER, (uint8_t)(cursor_position & 0xFF));
	
	outb(VGA_CTRL_REGISTER, 0x0E);
	outb(VGA_DATA_REGISTER, (uint8_t)((cursor_position >> 8) & 0xFF));
	
	return;
}


void console_update_cursor_location(void) {
	console_lock();
	console_update_cursor_location_internal();
	console_unlock();
}

static void console_clear_screen(void) {
	for (int i = 0; i < SCREENBUFFER_SIZE * VGA_WIDTH; i++) {
		screen_buffer[i] = console_entry(' ', CONSOLE_DEBUG);
	}

	for (size_t y = 0; y < VGA_HEIGHT; y++) {
		for (size_t x = 0; x < VGA_WIDTH; x++) {
			const size_t index = screen_index(x, y);
			console_buffer[index] = console_entry(' ', CONSOLE_DEFAULT);
			console_update_buffer(x, y);
		}
	}
}

void console_initialize(void) {
	scheduler_freeze();
	if (console_initialized) {
		scheduler_release();
		return;
	}
	
	mutex_init(&console_mutex);
	console_reset();
	console_initialized = true;
	scheduler_release();
	return;
}

void console_reset(void) {
	console_lock();
	console_row = 0;
	console_column = 0;
	console_color = CONSOLE_DEFAULT;
	console_color_public = CONSOLE_DEFAULT;
	console_buffer = VGA_MEMORY;
	current_buffer_pos = 0;
	current_buffer_min = current_buffer_pos;
	current_buffer_max = current_buffer_pos;
	console_clear_screen();
	console_set_cursor_location((int) console_column, (int) console_row);
	console_update_cursor_location_internal();
	console_unlock();

	return;
}

void console_setcolor(console_color_t fg_color, console_color_t bg_color) {
	console_lock();
	console_color = entry_color(fg_color, bg_color);
	console_color_public = bg_color << 4 | fg_color;
	console_unlock();
	return;
}

uint8_t console_getcolor(void) {
	return console_color_public;
}

static inline void console_update_screen(void) {
	const uint16_t *src = screen_buffer + (current_buffer_pos * VGA_WIDTH);
	for (size_t i = 0; i < SCREEN_STRIDE; i++) {
		console_buffer[i] = src[i];
	}
}

void console_save_screen(void) {
	console_lock();
	memcpy(buffer_copy, screen_buffer, SCREENBUFFER_SIZE * SCREEN_STRIDE * sizeof(uint16_t));
	console_row_copy = console_row;
	console_column_copy = console_column;
	console_color_copy = console_color;
	console_color_public_copy = console_color_public;
	current_buffer_max_copy = current_buffer_max;
	current_buffer_min_copy = current_buffer_min;
	current_buffer_pos_copy = current_buffer_pos;
	console_unlock();
	return;
}

void console_load_screen(void) {
	console_lock();
	memcpy(screen_buffer, buffer_copy, SCREENBUFFER_SIZE * SCREEN_STRIDE * sizeof(uint16_t));
	console_row = console_row_copy;
	console_column = console_column_copy;
	console_color = console_color_copy;
	console_color_public = console_color_public_copy;
	current_buffer_max = current_buffer_max_copy;
	current_buffer_min = current_buffer_min_copy;
	current_buffer_pos = current_buffer_pos_copy;
	console_update_screen();
	console_unlock();
	return;
}

void console_change_leftright_position(int amount) {
	console_lock();
	if (screen_index(console_column + amount, console_row) <= MAX_VGA_INDEX) {
		console_set_cursor_location(console_column + amount, console_row);
		console_column += (size_t) amount;
	}
	console_update_cursor_location_internal();
	console_unlock();
	return;
}

static void console_scroll_up_internal(void) {
	if (current_buffer_pos > current_buffer_min) {
		current_buffer_pos--;
		console_update_screen();
		console_set_cursor_location(0, 0);
		console_update_cursor_location_internal();
	}
	return;
}

static void console_scroll_down_internal(void) {
	if (current_buffer_pos < current_buffer_max) {
		current_buffer_pos++;
		console_update_screen();
		console_set_cursor_location(VGA_WIDTH-1, VGA_HEIGHT-1);
		console_update_cursor_location_internal();
	}
	return;
}

static void console_scroll_start_internal(void) {
	current_buffer_pos = current_buffer_min;
	console_update_screen();
	console_set_cursor_location(console_column, console_row);
	console_update_cursor_location_internal();
	return;
}

static void console_scroll_end_internal(void) {
	current_buffer_pos = current_buffer_max;
	console_update_screen();
	console_set_cursor_location(console_column, console_row);
	console_update_cursor_location_internal();
	return;
}

void console_scroll_up(void) {
	console_lock();
	console_scroll_up_internal();
	console_unlock();
}

void console_scroll_down(void) {
	console_lock();
	console_scroll_down_internal();
	console_unlock();
}

void console_scroll_start(void) {
	console_lock();
	console_scroll_start_internal();
	console_unlock();
}

void console_scroll_end(void) {
	console_lock();
	console_scroll_end_internal();
	console_unlock();
}

inline bool console_at_end(void) {
	return (current_buffer_pos == current_buffer_max);
}

static void console_newline(void) {
	console_column = 0;
	if (++console_row == VGA_HEIGHT) {
		if (current_buffer_max < (SCREENBUFFER_SIZE - 1) * VGA_HEIGHT) current_buffer_max++;
		console_scroll_down_internal();
		for (int i = 0; i < VGA_WIDTH; i++) {
			console_putentryat(' ', CONSOLE_DEFAULT, i, console_row-1);
			console_update_buffer(i, console_row-1);
		}
		console_row--;
	}
	console_set_cursor_location(0, (size_t) console_row);
	return;
}

static void console_backspace(void) {
	if (console_column == 0) {
		console_column = VGA_WIDTH-1;
		if (console_row == 0) {
			console_row = VGA_HEIGHT-1;
		} else {
			console_row--;
		}
	} else {
		console_column--;
	}
	console_set_cursor_location(console_column, console_row); // what (again).
	console_putentryat(' ', console_color, console_column, console_row);
	console_update_buffer(console_column, console_row);
	return;
}

static void console_putchar_internal(char c) {	// Different from putentryat in that you don't have to
	unsigned char uc = c;					// specify anything about colour or location
	if (uc == '\n') {
		console_newline();
		console_update_cursor_location_internal();
		return;
	} else if (uc == '\b') {
		console_backspace();
		console_update_cursor_location_internal();
		return;
	} else if (uc == '\t') {
		for (int i = 0; i < 4; i++) console_putchar_internal(' ');
		console_update_cursor_location_internal();
		return;
	}
	console_putentryat(uc, console_color, console_column, console_row);
	if (++console_column == VGA_WIDTH) {
		console_column = 0;
		if (++console_row == VGA_HEIGHT) {
			if (current_buffer_max < (SCREENBUFFER_SIZE - 1) * VGA_HEIGHT) current_buffer_max++;
			else abort("We filled out the screen?!");
			console_scroll_down_internal();
			for (int i = 0; i < VGA_WIDTH; i++) {
				console_putentryat(' ', CONSOLE_DEFAULT, i, console_row-1);
				console_update_buffer(i, console_row-1);
			}
			console_row--;
		}
	}

	console_set_cursor_location((int) console_column, (int) console_row); // what (yet again).
	console_update_cursor_location_internal();

	return;
}

void console_putchar(char c) {
	console_lock();
	console_putchar_internal(c);
	console_unlock();
	return;
}

void console_writestring(const char* data) {
	console_lock();
	for (size_t i = 0; data[i] != '\0'; i++)
		console_putchar_internal(data[i]);
	console_update_cursor_location_internal();
	console_unlock();
}

// vga_console.c - The driver responsible for displaying text mode to the screen in the case of VGA - Video Graphics Array.
// It functions by directly writing to memory region 0xB8000. Has support for scrolling, newlines, arrowkeys, and backspaces.