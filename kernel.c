#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ==================== VGA Terminal ==================== */
enum vga_color {
	VGA_COLOR_BLACK = 0,
	VGA_COLOR_BLUE = 1,
	VGA_COLOR_GREEN = 2,
	VGA_COLOR_CYAN = 3,
	VGA_COLOR_RED = 4,
	VGA_COLOR_MAGENTA = 5,
	VGA_COLOR_BROWN = 6,
	VGA_COLOR_LIGHT_GREY = 7,
	VGA_COLOR_DARK_GREY = 8,
	VGA_COLOR_LIGHT_BLUE = 9,
	VGA_COLOR_LIGHT_GREEN = 10,
	VGA_COLOR_LIGHT_CYAN = 11,
	VGA_COLOR_LIGHT_RED = 12,
	VGA_COLOR_LIGHT_MAGENTA = 13,
	VGA_COLOR_LIGHT_BROWN = 14,
	VGA_COLOR_WHITE = 15,
};

static inline uint8_t vga_entry_color(enum vga_color fg, enum vga_color bg) {
	return fg | bg << 4;
}

static inline uint16_t vga_entry(unsigned char uc, uint8_t color) {
	return (uint16_t) uc | (uint16_t) color << 8;
}

size_t terminal_row;
size_t terminal_column;
uint8_t terminal_color;
uint16_t* terminal_buffer;

void terminal_initialize(void) {
	terminal_row = 0;
	terminal_column = 0;
	terminal_color = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
	terminal_buffer = (uint16_t*) 0xB8000;
	for (size_t y = 0; y < 25; y++) {
		for (size_t x = 0; x < 80; x++) {
			const size_t index = y * 80 + x;
			terminal_buffer[index] = vga_entry(' ', terminal_color);
		}
	}
}

void terminal_setcolor(uint8_t color) {
	terminal_color = color;
}

void terminal_putentryat(char c, uint8_t color, size_t x, size_t y) {
	const size_t index = y * 80 + x;
	terminal_buffer[index] = vga_entry(c, color);
}

void terminal_putchar(char c) {
	if (c == '\n') {
		terminal_column = 0;
		if (++terminal_row == 25) {
			// Simple scroll
			for (size_t y = 1; y < 25; y++) {
				for (size_t x = 0; x < 80; x++) {
					terminal_buffer[(y-1)*80 + x] = terminal_buffer[y*80 + x];
				}
			}
			for (size_t x = 0; x < 80; x++) {
				terminal_buffer[24*80 + x] = vga_entry(' ', terminal_color);
			}
			terminal_row = 24;
		}
		return;
	}

	terminal_putentryat(c, terminal_color, terminal_column, terminal_row);
	if (++terminal_column == 80) {
		terminal_column = 0;
		if (++terminal_row == 25) {
			terminal_row = 24;
		}
	}
}

void terminal_write(const char* data, size_t size) {
	for (size_t i = 0; i < size; i++)
		terminal_putchar(data[i]);
}

size_t strlen(const char* str) {
	size_t len = 0;
	while (str[len]) len++;
	return len;
}

void terminal_writestring(const char* data) {
	terminal_write(data, strlen(data));
}

void terminal_clear(void) {
	terminal_initialize();
}

/* ==================== Keyboard (polling) ==================== */
static inline uint8_t inb(uint16_t port) {
	uint8_t ret;
	asm volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
	return ret;
}

static inline void outb(uint16_t port, uint8_t val) {
	asm volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

char scancode_to_ascii(uint8_t scancode) {
	// Very basic US keyboard map (no shift, only main keys)
	static const char map[128] = {
		0,  27, '1','2','3','4','5','6','7','8','9','0','-','=', '\b',
		'\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
		0,  'a','s','d','f','g','h','j','k','l',';','\'','`',
		0,  '\\','z','x','c','v','b','n','m',',','.','/', 0,
		'*', 0, ' ', 0
	};
	if (scancode < 128) return map[scancode];
	return 0;
}

char keyboard_getchar(void) {
	uint8_t scancode;
	while (1) {
		if (inb(0x64) & 1) {          // Data available?
			scancode = inb(0x60);
			if (!(scancode & 0x80)) { // Key press (not release)
				char c = scancode_to_ascii(scancode);
				if (c) return c;
			}
		}
	}
}

/* ==================== Simple Shell ==================== */
#define CMD_BUF_SIZE 128

void shell_prompt(void) {
	terminal_setcolor(vga_entry_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK));
	terminal_writestring("> ");
	terminal_setcolor(vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));
}

void cmd_help(void) {
	terminal_writestring("Available commands:\n");
	terminal_writestring("  help     - show this help\n");
	terminal_writestring("  clear    - clear the screen\n");
	terminal_writestring("  echo     - print text\n");
	terminal_writestring("  about    - about this OS\n");
	terminal_writestring("  reboot   - reboot the system\n");
}

void cmd_about(void) {
	terminal_writestring("MyOS v0.1 - simple educational kernel\n");
	terminal_writestring("Built step by step with Grok\n");
}

void cmd_reboot(void) {
	terminal_writestring("Rebooting...\n");
	// Keyboard controller reset
	uint8_t good = 0x02;
	while (good & 0x02)
		good = inb(0x64);
	outb(0x64, 0xFE);
	while (1) asm("hlt");
}

void shell_execute(const char* cmd) {
	if (strlen(cmd) == 0) return;

	if (strcmp(cmd, "help") == 0) {
		cmd_help();
	} else if (strcmp(cmd, "clear") == 0) {
		terminal_clear();
	} else if (strcmp(cmd, "about") == 0) {
		cmd_about();
	} else if (strcmp(cmd, "reboot") == 0) {
		cmd_reboot();
	} else if (strncmp(cmd, "echo ", 5) == 0) {
		terminal_writestring(cmd + 5);
		terminal_putchar('\n');
	} else {
		terminal_writestring("Unknown command: ");
		terminal_writestring(cmd);
		terminal_writestring("\nType 'help' for list of commands.\n");
	}
}

// Simple string compare (we don't have libc)
int strcmp(const char* s1, const char* s2) {
	while (*s1 && (*s1 == *s2)) { s1++; s2++; }
	return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}

int strncmp(const char* s1, const char* s2, size_t n) {
	while (n && *s1 && (*s1 == *s2)) { s1++; s2++; n--; }
	if (n == 0) return 0;
	return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}

void shell_run(void) {
	char buf[CMD_BUF_SIZE];
	size_t len;

	terminal_writestring("Welcome to MyOS Shell!\n");
	terminal_writestring("Type 'help' to see available commands.\n\n");

	while (1) {
		shell_prompt();
		len = 0;

		while (1) {
			char c = keyboard_getchar();

			if (c == '\n') {
				terminal_putchar('\n');
				buf[len] = '\0';
				shell_execute(buf);
				break;
			} else if (c == '\b') {  // Backspace
				if (len > 0) {
					len--;
					terminal_putchar('\b');
					terminal_putchar(' ');
					terminal_putchar('\b');
				}
			} else if (c >= 32 && c < 127 && len < CMD_BUF_SIZE - 1) {
				buf[len++] = c;
				terminal_putchar(c);
			}
		}
	}
}

/* ==================== Kernel Entry ==================== */
void kernel_main(void) {
	terminal_initialize();
	shell_run();
}
