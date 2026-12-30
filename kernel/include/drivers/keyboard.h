#pragma once
#include <stddef.h>
#include <stdbool.h>

#define NOP (char) 0x13 /**< The char for a read scancode where you do NOTHING (but something still happened). */

/**
 * @brief Clears the keyboard input buffer and readies it for any future input.
 */
void clear_buffer(void);

/**
 * @brief Clears the buffer, resets several flags, and initializes the mutex to initialize the keyboard.
 */
void keyboard_initialize(void);

/**
 * @brief I don't know WHY, but the driver thinks that the first debug scancode is a NOP. Therefore, this exists.
 */
void keyboard_debug_init(void);

/**
 * @brief Read the oldest character in the buffer, returning a -1 if no character is retrievable.
 *
 * @return Oldest character in the buffer (which is popped), or -1 if no such character exists or an error occurs.
 */
 char read_buffer(void);

/**
 * @brief Read a message up to buflen characters from the keyboard into a buffer.
 *
 * Options for multiline and silent typing.
 * 
 * @param buffer Destination buffer to store the read characters.
 * @param buflen Maximum number of characters to read.
 * @param silent If true, masks typed characters with a white block (IBM CP437 Nr. 219)
 */
void read_keyboard(char *buffer, size_t buflen, bool silent);

// keyboard.h - the API for the libk and kernel to interface with the keyboard. Primarily uses read_keyboard.
// P.S. OH MY GOD HOW DID I MISS THE FUNCTION NAMES UNTIL NOW ToT