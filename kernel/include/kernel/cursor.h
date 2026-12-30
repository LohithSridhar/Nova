#pragma once
#include <stdbool.h>

/**
 * @brief Change the left and right position of the cursor in a line.
 *
 * @param amount The amount to shift to apply to the cursor.
 */
void console_change_leftright_position(int amount);

/**
 * @brief "Squish" or shift the excess lines to the right of a backspace leftwards.
 *
 * @param amount The amount of characters to squish by.
 */
void console_backspace_squish(int amount);

/**
 * @brief Scroll the visible 'window' into the `screen_buffer` downwards.
 */
void console_scroll_down(void);

/**
 * @brief Scroll the visible 'window' into the `screen_buffer` upwards.
 */
void console_scroll_up(void);

/**
 * @brief Scroll the visible 'window' into the `screen_buffer` up to the top (or `start`).
 */
void console_scroll_start(void);

/**
 * @brief Checks if the visible 'window' into the `screen_buffer` is at the bottom (or `end`).
 */
bool console_at_end(void);

/**
 * @brief Scroll the visible 'window' into the `screen_buffer` down to the bottom (or `end`).
 */
void console_scroll_end(void);

// cursor.h - The dual-driver file working between the keyboard and text console to control the
// screen's cursor using the arrow keys.