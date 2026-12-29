/* What the core needs from the system and the game's process: ps5/ on the console, tests/ on a PC. */
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stddef.h>
#include <stdint.h>

/* Game memory. Each returns 0, or -1 (unmapped, game gone). A read must not cross a 4 KB page. */
int target_read(uint64_t addr, void *buf, size_t len);
/* Four bytes over `expected`; -1 with nothing written when anything else is there. */
int target_swap4(uint64_t addr, uint32_t expected, uint32_t value);
uint64_t clock_ms(void);
void log_text(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
/* The settings file, replaced in one step. The save returns 0 or -1, the load how many bytes, -1 without a file. */
int settings_write(const char *text, size_t len);
long settings_read(char *text, size_t cap);
/* The file could not be understood: it is kept under another name. */
void settings_set_aside(void);
/* The same for the file with the person's own presets. */
int presets_write(const char *text, size_t len);
long presets_read(char *text, size_t cap);
void presets_set_aside(void);
/* GTA Shortcuts before 1.2.2 looks for this: its menu for the sliders is on. */
void menu_mark(int on);
#endif
