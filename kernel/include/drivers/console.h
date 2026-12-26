#pragma once
#include <stddef.h>
#include <stdint.h>

/* console_color_t
 * The ANSI Colour key, which is used for the 'console' tty driver. */
typedef enum {
    CONSOLE_COLOR_BLACK = 0,
    CONSOLE_COLOR_RED,
    CONSOLE_COLOR_GREEN,
    CONSOLE_COLOR_YELLOW,
    CONSOLE_COLOR_BLUE,
    CONSOLE_COLOR_MAGENTA,
    CONSOLE_COLOR_CYAN,
    CONSOLE_COLOR_WHITE, // Other name: Light Grey
    CONSOLE_COLOR_GRAY, // Other name: DARK Grey???
    CONSOLE_COLOR_BRIGHT_RED,
    CONSOLE_COLOR_BRIGHT_GREEN,
    CONSOLE_COLOR_BRIGHT_YELLOW,
    CONSOLE_COLOR_BRIGHT_BLUE,
    CONSOLE_COLOR_BRIGHT_MAGENTA,
    CONSOLE_COLOR_BRIGHT_CYAN,
    CONSOLE_COLOR_BRIGHT_WHITE = 15 // Used as a default/fallback
} console_color_t;

/* entry_color
 * PURPOSE - Take foreground and background colour inputs and unabstract to VGA standard.
 * INPUT - console_color_t fg_color (text colour), console_color_t bg_color (highlight color)
 * OUTPUT - uint8_t color (colour entry that can be put into screenbuffer) */
uint8_t entry_color(console_color_t, console_color_t);

/* console_entry
 * PURPOSE - Take colour from entry_color and character and convert into printable entry.
 * INPUT - uchar character (character to be printed), uint8_t color (text and highlight colour)
 * OUTPUT - uint16_t entry (2 byte entry ready to be put into screenbuffer) */
uint16_t console_entry(unsigned char, uint8_t);

/* console_initialize
 * PURPOSE - Blank out anything put onscreen, reset text colour, and initialize the mutex.
 * INPUT - NULL
 * OUTPUT - NULL (screenbuffer is blanked out)
 * NOTES - Only meant to be run at the creation of a console instance.
 * EXCEPTIONS - Undefined behaviour occurs (mainly deadlock) if run again afterwards. */
void console_initialize(void);

/* console_reset
 * PURPOSE - Blank out anything put onscreen and reset text colour.
 * INPUT - NULL
 * OUTPUT - NULL (screenbuffer is blanked out)
 * NOTES - Can be run again! */
void console_reset(void);

/* console_putchar
 * PURPOSE - Print character at cursor and move cursor.
 * INPUT - char c (any ASCII/UTF-8 character)
 * OUTPUT - NULL (character is printed and cursor is moved) */
void console_putchar(char);

/* console_update_cursor_location
 * PURPOSE - Self-explanatory. Note that you can't set, only update.
 * INPUT - NULL
 * OUTPUT - NULL */
void console_update_cursor_location(void);

/* console_setcolor
 * PURPOSE - Change text colour to inputted colour.
 * INPUT - console_color_t fg_color (text colour), console_color_t bg_color (highlight color)
 * OUTPUT - NULL (text colour is changed) 
 * NOTES - yes, this IS very race-y, but it's meant to be simple with the 
 * thread-based separation being handled by the pconsoles. */
void console_setcolor(console_color_t, console_color_t);

/* console_getcolor
 * PURPOSE - Retrieve current text colour.
 * INPUT - NULL
 * OUTPUT - uint8_t text_color (exactly what it sounds like) */
uint8_t console_getcolor(void);

/* console_writestring
 * PURPOSE - Take inputted string and write to screenbuffer.
 * INPUT - const char* data (string to be written)
 * OUTPUT - NULL (string is written to screenbuffer) */
void console_writestring(const char*);

/* console_save_screen
 * PURPOSE - Save the state of the screen_buffer (even the unseen stuff) and any extra flags.
 * INPUT - NULL
 * OUTPUT - NULL (all the data is saved to the secondary copy) */
void console_save_screen(void);

/* console_load_screen
 * PURPOSE - Load the data and flags from the copy to the screen_buffer (yes, the unseen stuff).
 * INPUT - NULL
 * OUTPUT - NULL (all the data is loaded from the secondary copy) */
void console_load_screen(void);

// console.h - The primary API between libk/kernel and the screen, in the form of a VGA-STYLE text UI in the screen (see the TTY UI)
// NOTE: Yes, I know the text colours are very VGA-centric. Yes, that is intentional. No, I will not extend it for other displays.