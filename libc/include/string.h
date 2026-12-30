#pragma once

#include <sys/cdefs.h>
#include <stddef.h>

/**
 * @brief Compares two blocks of memory and returns -1 if `aptr` is smaller, 1 if it's larger, & 0 if they're equal.
 *
 * @param aptr The pointer to the first block of memory.
 * @param bptr The pointer to the second block of memory.
 * @param size Number of bytes to compare through.
 * @return The result of the comparison (see the brief).
 */
int memcmp(const void *aptr, const void *bptr, size_t size);

/**
 * @brief Copies a block of memory from source to destination. Quick, but possibly unsafe.
 *
 * @param dstptr Pointer to destination memory buffer.
 * @param srcptr Pointer to source memory buffer.
 * @param size Number of bytes to copy.
 * @return Pointer to where `dstptr` points.
 * @warning Buffers must not overlap, as undefined behaviour occurs if so. Use `memmove()` if they might.
 */
void *memcpy(void *__restrict dstptr, const void *__restrict srcptr, size_t size);

/**
 * @brief Move a block of data from `srcptr` to `dstptr` sequentially and halts if the given `character` is found.
 *
 * @param dstptr Pointer to destination memory buffer.
 * @param srcptr Pointer to source memory buffer.
 * @param character The character to halt at if found.
 * @param size Number of bytes to copy.
 * @return Pointer to the byte immediately after `character`'s appearance in `dstptr`, or `NULL` otherwise.
 * @warning Buffers must not overlap, as undefined behaviour occurs if so. Use `memchr()` + `memmove()` if they might.
 */
void *memccpy(void *__restrict dstptr, const void *__restrict srcptr, int character, size_t size);

/**
 * @brief Copies a block of memory from source to destination. Safe, but slower.
 *
 * @param dstptr Pointer to destination memory buffer.
 * @param srcptr Pointer to source memory buffer.
 * @param size Number of bytes to copy.
 * @return Pointer to where `dstptr` points.
 * @note This is slower than memcpy, but can handle overlapping buffers.
 */
void *memmove(void* dstptr, const void* srcptr, size_t size);

/**
 * @brief Sets a block of memory to a given value.
 *
 * @param bufptr Pointer to the block of memory.
 * @param value The value to set the block to.
 * @param size The length of the block to set.
 * @return Pointer to where `bufptr` points.
 */
void *memset(void *bufptr, int value, size_t size);

/**
 * @brief Looks through a block of memory to find the address of the given `value`.
 *
 * @param ptr Pointer to the block of memory.
 * @param value The value to search for within the block.
 * @param size The length of the block to search through.
 * @return Pointer to where `value` was first found and `NULL` if not found within `size` bytes.
 */
void *memchr(const void *ptr, int value, size_t size);

/**
 * @brief Returns the length of the given string, in `char`s.
 *
 * @param str The string to be measured.
 * @return The length of the string.
 */
size_t strlen(const char *str);

/**
 * @brief Compares two strings (i.e. `NUL`-terminated blocks of memory) by ASCII value. This includes string literals.
 *
 * @param astr The first string to compare.
 * @param bstr The second string to compare.
 * @return -1 if `astr` is smaller, 1 if `bstr` is smaller, and 0 if they're equal.
 */
int strcmp(const char *astr, const char *bstr);

/**
 * @brief Copies a string (i.e. `NUL`-terminated block of memory) from `srcstr` to `dststr`.
 *
 * @param dststr The destination string to copy to.
 * @param srcstr The source string to copy from.
 * @return A pointer to where `dststr` points.
 * @warning If `dststr` and `srcstr` overlap, undefined behaviour occurs. Use `memmove()` and `strlen()` instead.
 */
char *strcpy(char *dststr, const char *srcstr);

/**
 * @brief Concatenates the `srcstr` to `dststr` and keeps the output in `dststr`.
 *
 * @param dststr The destination string to concatenate to. (Note that this must be able to fit `srcstr` in its buffer).
 * @param srcstr The source string to concatenate from.
 * @return A pointer to where `dststr` points.
 * @warning If `dststr` and `srcstr` overlap, don't terminate, or can't contain each other, undefined behaviour occurs.
 */
char *strcat(char *dststr, const char *srcstr);

/**
 * @brief Returns a pointer to the first instance of the given `value` character in the given `str`.
 *
 * @param str The string to search through.
 * @param value The value to search for.
 * @return A pointer to the first instance of `value` in `str`, and `NULL` if one can't be found.
 */
char *strchr(const char *str, int value);

/**
 * @brief Concatenates the `srcstr` to `dststr` up to `length` characters, then keeps the output in `dststr`.
 *
 * @param dststr The destination string to concatenate to. (Note that this must be able to fit `srcstr` in its buffer).
 * @param srcstr The source string to concatenate from.
 * @param length The amount of characters to concatenate from `srcstr`.
 * @return A pointer to where `dststr` points.
 * @warning If `dststr` and `srcstr` overlap, don't terminate, or can't contain each other, undefined behaviour occurs.
 */
char *strncat(char *dststr, const char *srcstr, size_t length);

/**
 * @brief Returns the index of the first instance of a character from `bstr` in `astr`.
 *
 * @param astr The string to search through.
 * @param bstr The string to check for characters from.
 * @return The index of the first instance of a character from `bstr` in `astr`.
 * @note This returns an index; use `strpbrk()` if you want a pointer.
 */
size_t strcspn(const char *astr, const char *bstr);

/**
 * @brief Compares two strings up until either `length` characters are reached or a string terminates.
 *
 * @param astr The first string to compare.
 * @param bstr The second string to compare.
 * @param length The length to compare for.
 * @return -1 if `astr` is smaller, 1 if `bstr` is smaller, and 0 if they're equal or both exceed `length`.
 */
int strncmp(const char *astr, const char *bstr, size_t length);

/**
 * @brief Copies a chunk of `length` characters from the start of `srcstr` to `dststr`.
 *
 * @param dststr The destination string to move characters to.
 * @param srcstr The source string to take characters from.
 * @param length The length to copy for.
 * @return A pointer to where `dststr` points.
 * @warning If `dststr` and `srcstr` overlap, don't terminate, or `length` is larger than `dststr`'s capacity,
 * undefined behaviour occurs (most relevant, `dststr` may not be `NUL`-temrinated).
 */
char *strncpy(char *dststr, const char *srcstr, size_t length);

/**
 * @brief Returns a pointer to the first instance of a character from `bstr` in `astr`.
 *
 * @param astr The string to search through.
 * @param bstr The string to check for characters from.
 * @return A pointer to the first instance of a character from `bstr` in `astr`.
 * @note This returns a pointer; use `strcspn()` if you want an index.
 */
char *strpbrk(const char *astr, const char *bstr);

/**
 * @brief Returns a pointer to the last instance of a character in a string.
 *
 * @param str The string to search through.
 * @param value The value to search for in `str`.
 * @return A pointer to the last instance of `value` in `str`, and `NULL` otherwise.
 */
char *strrchr(const char *str, int value);

/**
 * @brief Find the index of the first instance of a character in `astr` that's NOT from `bstr`.
 *
 * @param astr The string to search through.
 * @param bstr The string to exclude characters from.
 * @return The index of the first instance of a character NOT from `bstr` in `astr`.
 */
size_t strspn(const char *astr, const char *bstr);

/**
 * @brief Returns a pointer to the first instance of a whole substring in another string.
 *
 * @param supstr The string to search through for `substr`.
 * @param substr The string to search for in `supstr`.
 * @return Returns a pointer to the first instance of `substr` in `supstr`, and `NULL` otherwise.
 */
char *strstr(const char *supstr, const char *substr);

/**
 * @brief Extracts the next token from a NUL-terminated string.
 *
 * On the first call, pass the string to tokenize in `str`. On subsequent calls,
 * pass `NULL` to continue tokenizing the same string from where it left off.
 *
 * @param str Mutable string to tokenize on the first call, or `NULL` to continue.
 * @param delim NUL-terminated string containing all delimiter characters.
 * @return Pointer to the start of the next token, or `NULL` if no tokens remain.
 * @warning Modifies `str` in place by overwriting delimiters with `'\0'` (do not pass string literals).
 * @warning Not thread-safe or reentrant; uses internal static state.
 */
char *strtok(char *str, const char *delim);

/**
 * @brief Duplicates a string & returns a pointer to the duplicate.
 *
 * @param str The string to duplicate.
 * @return The duplicated string's pointer.
 * @note This new string is on the heap, so the caller must `free()` the pointer afterwards.
 */
char *strdup(const char *str);

/**
 * @brief Duplicates a string up to `length` characters & returns a pointer to the duplicate.
 *
 * @param str The string to duplicate.
 * @param len The length of string to duplicate.
 * @return The duplicated string's pointer.
 * @note This new string is on the heap, so the caller must `free()` the pointer afterwards.
 */
char *strndup(const char *str, size_t len);

// string.h - This is one of the libc libraries, designed for easy handling of strings and major chunks of memory. It's one
// of the major C libraries, and also one of the ropes of the "noose" C gives you to hang yourself. Segfault here we come!