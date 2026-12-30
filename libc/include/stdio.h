#pragma once

#include <sys/cdefs.h>
#include <stddef.h>
#include <stdarg.h>

#define EOF (-1) // EOF as in End Of File

/**
 * @brief Prints a formatted string to the screen using a `va_list` of arguments.
 *
 * @param fmt Format string to be printed.
 * @param parameters Variable argument list containing values to format.
 * @return Number of characters printed on success, or `-1` if an error occurs.
 * @note Supports ANSI escape codes.
 * TODO: Emulate `vfprintf` to support arbitrary output streams rather than hardcoding `stdout`/screen.
 */
int vprintf(const char *__restrict fmt, va_list parameters);

/**
 * @brief Prints a formatted string to the screen.
 *
 * @param fmt Format string to be printed.
 * @param ... Optional values to format into the string.
 * @return Number of characters printed on success, or `-1` if an error occurs.
 * @note Supports ANSI escape codes.
 */
int printf(const char *__restrict fmt, ...);

/**
 * @brief Formats a string using a `va_list` and writes the output into `buffer`.
 *
 * @param buffer Destination character buffer (must be large enough to hold the formatted result).
 * @param fmt Format string to parse and substitute.
 * @param parameters Variable argument list containing values to format.
 * @return Number of characters written on success (excluding null terminator), or `-1` if an error occurs.
 * @warning Does not check buffer bounds; prefer `vsnprintf()` when buffer size is limited.
 */
int vsprintf(char *buffer, const char *__restrict fmt, va_list parameters);

/**
 * @brief Formats a string and writes the output into `buffer`.
 *
 * @param buffer Destination character buffer (must be large enough to hold the formatted result).
 * @param fmt Format string to parse and substitute.
 * @param ... Optional values to format into the string.
 * @return Number of characters written on success (excluding null terminator), or `-1` if an error occurs.
 * @warning Does not check buffer bounds; prefer `snprintf()` when buffer size is limited.
 */
int sprintf(char *buffer, const char *__restrict fmt, ...);

/**
 * @brief Formats a string using a `va_list` and writes up to `size` bytes into `buffer`.
 *
 * Always null-terminates `buffer` when `size > 0`.
 *
 * @param buffer Destination character buffer.
 * @param size Maximum number of bytes to write (including the null terminator).
 * @param fmt Format string to parse and substitute.
 * @param parameters Variable argument list containing values to format.
 * @return Number of characters that would have been written (excluding null terminator)
 * if `size` were unlimited, or `-1` on error.
 */
int vsnprintf(char *buffer, size_t size, const char *fmt, va_list parameters);

/**
 * @brief Formats a string and writes up to `size` bytes into `buffer`.
 *
 * Always null-terminates `buffer` when `size > 0`.
 *
 * @param buffer Destination character buffer.
 * @param size Maximum number of bytes to write (including the null terminator).
 * @param fmt Format string to parse and substitute.
 * @param ... Optional values to format into the string.
 * @return Number of characters that would have been written (excluding null terminator)
 * if `size` were unlimited, or `-1` on error.
 */
int snprintf(char *buffer, size_t size, const char *fmt, ...);

/**
 * @brief Writes a single character to the screen.
 *
 * @param ic Character to print (passed as `int`, converted to `unsigned char`).
 * @return The character written (`ic`), or `EOF` on error.
 */
int putchar(int ic);

/**
 * @brief Writes a null-terminated string to the screen followed by a newline (`\n`).
 *
 * @param string Null-terminated string to print.
 * @return Non-negative status code on success, or `EOF` on error.
 */
int puts(const char *string);

/**
 * @brief Reads the next character from keyboard input (`stdin`).
 *
 * @return The character read as an `unsigned char` cast to `int`, or `EOF` on error.
 */
int getchar(void);

/**
 * @brief Reads raw characters from keyboard input into `buffer` until a newline or `size - 1` characters are read.
 *
 * @param buffer Destination buffer to write input into.
 * @param size Maximum size of `buffer` in bytes (including the null terminator).
 * @return Pointer to `buffer` on success, or `NULL` if an error occurs or no characters were read.
 * @note Standard C specifies `char *fgets(char *, int, FILE *)`; Nova currently reads directly
 * from keyboard input without a `FILE *` stream.
 */
char* fgets(char *buffer, size_t size);

/**
 * @brief Reads formatted input from keyboard input (`stdin`) according to `format`.
 *
 * @param format Format string specifying expected input patterns.
 * @param ... Pointers to variables where parsed values will be stored.
 * @return Number of input items successfully matched and assigned, or `EOF` (`-1`) if an error occurs
 * before any conversion.
 */
int scanf(const char *format, ...);

// stdio.h - This is possibly the most referenced file in all of C, as it manages outputs and inputs between the program and user.
// It's primarily known for the universal debug, printf & scanf, and for its collection of %(whatever) format strings.