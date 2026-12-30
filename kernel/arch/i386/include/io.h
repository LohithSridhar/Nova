#pragma once
#include <stdint.h>

/**
 * @brief Writes outwards to a port.
 * @param port The port to write to.
 * @param value The value to write.
 */
void outb(uint16_t port, uint8_t value);


/**
 * @brief Reads data given by a port.
 * @param port The port to read from.
 * @return The value read from the port.
 */
uint8_t inb(uint16_t port);

// io.h - io.c's respective header file, made to abstract away those annoying arch-specific asm commands.