#pragma once
#include <stddef.h>
#include <stdint.h>

/** @brief Standard 16-color ANSI palette indices used by the console TTY driver. */
typedef enum {
    CONSOLE_COLOR_BLACK = 0, /**< Default/fallback background colour. */
    CONSOLE_COLOR_RED,
    CONSOLE_COLOR_GREEN,
    CONSOLE_COLOR_YELLOW,
    CONSOLE_COLOR_BLUE,
    CONSOLE_COLOR_MAGENTA,
    CONSOLE_COLOR_CYAN,
    CONSOLE_COLOR_WHITE, /**< Other names: Light Grey */
    CONSOLE_COLOR_GRAY, /**< Other names: DARK Grey, and BRIGHT BLACK??? */
    CONSOLE_COLOR_BRIGHT_RED,
    CONSOLE_COLOR_BRIGHT_GREEN,
    CONSOLE_COLOR_BRIGHT_YELLOW,
    CONSOLE_COLOR_BRIGHT_BLUE,
    CONSOLE_COLOR_BRIGHT_MAGENTA,
    CONSOLE_COLOR_BRIGHT_CYAN,
    CONSOLE_COLOR_BRIGHT_WHITE = 15 /**< Default/fallback foreground colour. */
} console_color_t;

/**
 * @brief Converts a given foreground and background colour into one device-specific colour entry.
 *
 * @param fg_color The foreground colour (colour of text).
 * @param bg_color The background colour (colour of highlight).
 * @return Device-specific colour entry that can be outputted into the screenbuffer.
 */
uint8_t entry_color(console_color_t fg_color, console_color_t bg_color);

/**
 * @brief Combines a device-specific colour entry and an IBM CP437 character into a VGA-style character entry.
 *
 * @param character The IBM CP437 (A type of extended ASCII) character to be printed.
 * @param color The colour entry (colour of text and highlight combined).
 * @return VGA-style character entry that can be sent to the screen.
 */
uint16_t console_entry(unsigned char character, uint8_t color);

/**
 * @brief Clears the screen, resets the text and highlight colour to default, and initializes the console mutex.
 *
 * @pre Must only be called once, when creating a console instance.
 * @warning Calling this function more than once causes undefined behaviour (primarily deadlock).
 */
void console_initialize(void);

/**
 * @brief Clears the screen and resets the text & highlight colour to default.
 */
void console_reset(void);

/**
 * @brief Prints a character at the current cursor location and advances the cursor.
 *
 * @param c The character (from `IBM CP 437`, which is ASCII + extra symbols in the extra bit) to print.
 */
void console_putchar(char c);

/**
 * @brief Updates the cursor on-screen to the internal cursor state in the VGA driver.
 */
void console_update_cursor_location(void);

/**
 * @brief Changes the text colour to the inputted colours (not colour entry!)
 *
 * @note Yes, this _is_ very race-y, but it's meant to work with thread-based separation using pconsoles.
 *
 * @param fg_color Colour of the foreground (the text).
 * @param bg_color Colour of the background (the highlight).
 */
void console_setcolor(console_color_t fg_color, console_color_t bg_color);

/**
 * @brief Retrieves the current text colour.
 *
 * @return The colour entry the driver is currently printing text with.
 */
uint8_t console_getcolor(void);

/**
 * @brief Write the inputted string to the driver's `screen_buffer`.
 *
 * @param data The string to write to the screen.
 */
void console_writestring(const char* data);

/**
 * @brief Saves the state of the current `screen_buffer` to a copy, including the unseen flags.
 */
void console_save_screen(void);

/**
 * @brief Loads the screen data and flags from the copy of the `screen_buffer` to the `screen_buffer`.
 */
void console_load_screen(void);

// console.h - The primary API between libk/kernel and the screen, in the form of a VGA-STYLE text UI in the screen (see the TTY UI)
// NOTE: Yes, I know the text colours are very VGA-centric. Yes, that is intentional. No, I will not extend it for other displays.