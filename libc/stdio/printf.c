#include <limits.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <stdint.h>
#if defined(__is_libk)
#include <drivers/console.h>
#endif
typedef bool (*putchar_func_t)(char ch, void* ctx); // putchar function prototype

/* TODO: currently, printf prints to the screen. While this is correct, we want printf to emulate
 * fprintf, which prints to any stream necessary, instead of just writing to stdout/screen. */

#if defined(__is_libk)
static const console_color_t color_lookup[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
}; // This can probably be optimized away but I'll do it in the next flowcharting (famous last words)
bool ANSI_parse(const char* ANSI_escape_sequence) {
    size_t escseq_length = strlen(ANSI_escape_sequence);
    if (escseq_length == 0 || ANSI_escape_sequence[escseq_length - 1] != 'm') {
        return false; // Invalid escape sequence
    }

    int current_argument = 0;

    for (size_t i = 0; i < escseq_length; i++) {
		char c = ANSI_escape_sequence[i];
        if (isdigit(c)) {
            current_argument = current_argument * 10 + (c - '0');
        } else if (c == ';' || c == 'm') {
            if (current_argument < 108 && current_argument >= 0) {
                uint8_t fg = console_getcolor() & 0xF;
                uint8_t bg = console_getcolor() >> 4;

                if (current_argument == 0) {
                    console_setcolor(CONSOLE_COLOR_WHITE, CONSOLE_COLOR_BLACK);
                } else if (current_argument == 1) {
                    console_setcolor(fg | 8, bg);
                } else if (current_argument < 38 && current_argument >= 30) {
                    console_setcolor(color_lookup[current_argument-30], bg);
                } else if (current_argument < 48 && current_argument >= 40) {
                    console_setcolor(fg, color_lookup[current_argument-40]);
                } else if (current_argument < 98 && current_argument >= 90) {
                    console_setcolor(color_lookup[current_argument-82], bg);
                } else if (current_argument < 108 && current_argument >= 100) {
                    console_setcolor(fg, color_lookup[current_argument-92]);
                } // Others are unsupported
            }
            current_argument = 0;
        }
    }
    return true;
}
#else
static bool ANSI_parse(const char *ANSI_escape_sequence) { return false; }
#endif

static int uint_to_hex(char* buffer, size_t bufsize, unsigned int num, int width, bool zero_pad, bool uppercase) {
	static const char digits_lower[] = "0123456789abcdef";
	static const char digits_upper[] = "0123456789ABCDEF";
	const char* digits = uppercase ? digits_upper : digits_lower;

	char temp[9];
	int idx = 8;
	temp[idx] = '\0';

	if (num == 0) {
		temp[--idx] = '0';
	} else {
		while (num && idx > 0) {
			temp[--idx] = digits[num & 0xF];
			num >>= 4;
		}
	}

	int hex_len = 8 - idx;
	int pad_len = (width > hex_len) ? (width - hex_len) : 0;
	int total_len = pad_len + hex_len;

	if (total_len + 1 > (int)bufsize) // +1 for null terminator
		return EOF; // buffer too small

	int position = 0;
	char pad_char = zero_pad ? '0' : ' ';

	for (int i = 0; i < pad_len; i++)
		buffer[position++] = pad_char;
	for (int i = idx; i < 8; i++)
		buffer[position++] = temp[i];
	buffer[position] = '\0';

	return position;
}

typedef struct {
	putchar_func_t putch;
	void *ctx;
	bool ansi_enabled;
	int written; // count chars written
} print_context_t;

static bool putc_context(char ch, print_context_t* pc) {
	if (!pc->putch(ch, pc->ctx)) {
		return false; // output failure
	}
	pc->written++;
	return true;
}

static int vkprintf(print_context_t* pc, const char* format, va_list args) {
	pc->written = 0;
	while (*format != '\0') {
		if (pc->ansi_enabled && format[0] == '\e' && format[1] == '[') {
			// Parse ANSI escape sequence
			format += 2;
			char ANSI_esc_sequence[32] = "";
			int i = 0;
			while (*format && (isdigit(*format) || *format == ';') && i < 31) {
				ANSI_esc_sequence[i++] = *format++;
			}
			if (*format) {
				ANSI_esc_sequence[i++] = *format++;
			}
			ANSI_esc_sequence[i] = '\0';

			if (!ANSI_parse(ANSI_esc_sequence)) {
				// If not handled, print raw escape sequence
				putc_context('\e', pc);
				putc_context('[', pc);
				for (int j = 0; j < i; j++) {
					putc_context(ANSI_esc_sequence[j], pc);
				}
			}

			continue;
		}

		if (*format != '%' || (format[1] == '%')) {
			if (*format == '%')
				format++; // skip first % for %%
			if (!putc_context(*format++, pc))
				return -1;
			continue;
		}

		format++; // skip '%'
		bool zero_pad = false;
		int width = 0;

		if (*format == '0') {
			zero_pad = true;
			format++;
		}

		while (isdigit(*format)) {
			width = width * 10 + (*format - '0');
			format++;
		}

		// Handle specifiers
		switch (*format) {
			case 'z':
				if (*(format + 1) == 'u') {
					format += 2;
					size_t u = va_arg(args, size_t);
					char str[21];
					int i = 0;
					if (u == 0) {
						str[i++] = '0';
						str[i] = '\0';
					}
					else {
						size_t n = u;
						int num_len = 0;
						size_t tmp = n;
						while (tmp) {
							tmp /= 10;
							num_len++;
						}
						str[i + num_len] = '\0';
						while (n) {
							str[i + num_len - 1] = '0' + (n % 10);
							n /= 10;
							num_len--;
						}
					}
					for (int j = 0; str[j] != '\0'; j++) {
						if (!putc_context(str[j], pc)) return -1;
					}
				} else goto unknown_specifier;
				break;

			case 'c': {
				format++;
				char c = (char)va_arg(args, int);
				if (!putc_context(c, pc))
					return -1;
				break;
			}

			case 's': {
				format++;
				const char* str = va_arg(args, const char*);
				if (!str) break;
				size_t len = strlen(str);
				for (size_t i = 0; i < len; i++) {
					if (!putc_context(str[i], pc)) return -1;
				}
				break;
			}

			case 'd': {
				format++;
				int num = va_arg(args, int);
				char str[15];
				int i = 0;
				if (num == 0) {
					str[i++] = '0';
					str[i] = '\0';
				} else {
					int n = (num < 0) ? (0u - (unsigned int)num) : (unsigned int)num;;
					if (n < 0) str[i++] = '-';
					int temp = n, num_len = 0;
					while (temp) {
						temp /= 10;
						num_len++;
					}
					str[i + num_len] = '\0';
					while (n) {
						str[i + num_len - 1] = (n % 10) + '0';
						n /= 10;
						num_len--;
					}
				}
				for (int j = 0; str[j] != '\0'; j++) {
					if (!putc_context(str[j], pc)) return -1;
				}
				break;
			}

			case 'u': {
				format++;
				unsigned int num = va_arg(args, unsigned int);
				char str[20];
				int temp = 0;
				if (num == 0) {
					if (!putc_context('0', pc)) return -1;
					break;
				}

				int i = 0;
				while (num > 0) {
					str[i++] = (num % 10) + '0';
					num /= 10;
				}

				while (i > 0) {
					if (!putc_context(str[--i], pc)) return -1;
				}
				break;
			}

			case 'x': case 'X': {
				char caps = *format;
				format++;
				unsigned int uint_for_hex = va_arg(args, unsigned int);
				char str[11];
				int len = uint_to_hex(str, sizeof(str), uint_for_hex, width, zero_pad, caps == 'X');
				if (len == EOF) return -1;
				for (int i = 0; i < len; i++) {
					if (!putc_context(str[i], pc)) return -1;
				}
				break;
			}

			case 'p': {
				format++;
				void* pointer = va_arg(args, void*);
				uintptr_t address = (uintptr_t)pointer;
				char str[2 + sizeof(uintptr_t)*2 + 1];
				int position = 0;
				str[position++] = '0';
				str[position++] = 'x';
				bool started = false;
				for (int i = (int)(sizeof(uintptr_t)*2) - 1; i >= 0; i--) {
					int shift = i * 4;
					char digit = "0123456789ABCDEF"[(address >> shift) & 0xF];
					if (digit != '0' || started || i == 0) {
						started = true;
						str[position++] = digit;
					}
				}
				str[position] = '\0';
				for (int i = 0; i < position; i++) {
					if (!putc_context(str[i], pc)) return -1;
				}
				break;
			}

			default:
			unknown_specifier:
				// print unknown sequence literally
				if (!putc_context('%', pc)) return -1;
				if (!putc_context(*format, pc)) return -1;
				format++;
				break;
		}
	}

	return pc->written;
}

#if defined(__is_libk)
static bool console_printf_putchar(char ch, void* ctx) {
	(void)ctx;
	console_putchar(ch);
	return true;
}

static bool console_printf_putchar_fini(void) {
	console_update_cursor_location();
	return true;
}
#else
static bool console_printf_putchar(char ch, void* ctx) {
	(void)ctx;
	// TODO: user space putchar
	return true;
}

static bool console_printf_putchar_fini(void) {
	// TODO: user space putchar_fini
	return true;
}
#endif

struct strbuf {
	char* buffer;
	size_t position;
	size_t size;
};

static bool strbuf_putchar(char ch, void* ctx) {
	struct strbuf* sb = (struct strbuf*)ctx;
	if (sb->position < sb->size - 1) { // reserve space for NUL
		sb->buffer[sb->position++] = ch;
		return true;
	}
	return false; // no space left
}

static bool snprintf_putchar(char ch, void* ctx) {
	struct strbuf* sb = (struct strbuf*)ctx;
	// If we still have room in the buffer (leaving space for '\0'), write the char
	if (sb->size > 0 && sb->position < sb->size - 1) {
		sb->buffer[sb->position] = ch;
	}
	// Always increment position to track total required length
	sb->position++;
	return true;
}

int vsnprintf(char* buffer, size_t size, const char* format, va_list args) {
	struct strbuf sb = { .buffer = buffer, .position = 0, .size = size };
	print_context_t pc = { 
		.putch = snprintf_putchar, 
		.ctx = &sb, 
		.ansi_enabled = false, 
		.written = 0 
	};

	int ret = vkprintf(&pc, format, args);
	if (ret < 0) {
		return -1;
	}

	// Null-terminate safely if the buffer size is greater than 0
	if (size > 0) {
		size_t null_idx = (sb.position < size) ? sb.position : (size - 1);
		buffer[null_idx] = '\0';
	}

	// snprintf returns the total number of characters that WOULD have been written 
	// (excluding the null-terminator) to match standard C behavior.
	return (int)sb.position;
}

int snprintf(char* buffer, size_t size, const char* format, ...) {
	va_list args;
	va_start(args, format);
	int ret = vsnprintf(buffer, size, format, args);
	va_end(args);
	return ret;
}

int vprintf(const char* format, va_list args) {
	print_context_t pc = { .putch = console_printf_putchar, .ctx = NULL, .ansi_enabled = true, .written = 0 };
	int return_value = vkprintf(&pc, format, args);
	console_printf_putchar_fini();
	return return_value;
}

int printf(const char* format, ...) {
	va_list args;
	va_start(args, format);
	int ret = vprintf(format, args);
	va_end(args);
	return ret;
}

int vsprintf(char* buffer, const char* format, va_list args) {
	struct strbuf sb = { .buffer = buffer, .position = 0, .size = SIZE_MAX };
	print_context_t pc = { .putch = strbuf_putchar, .ctx = &sb, .ansi_enabled = false, .written = 0 };
	int ret = vkprintf(&pc, format, args);
	sb.buffer[sb.position] = '\0';
	return ret;
}

int sprintf(char* buffer, const char* format, ...) {
	va_list args;
	va_start(args, format);
	int ret = vsprintf(buffer, format, args);
	va_end(args);
	return ret;
}

// printf.c - Why do there have to be so many xprintxs??? The way this works is that vkprintf is a
// catch-all that checks for format specifiers, and has functions like vsprintf and vprintf derive from it.