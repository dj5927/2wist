#ifndef TWIST_BIOS_H
#define TWIST_BIOS_H
#include <stddef.h>
#include <stdint.h>
// The player puts a BIOS into roms/ps2/bios on either card. The game program only reads <home>/system/pcsx2/bios,
// so a good file is copied there once. Files are never changed or removed, and never fetched from anywhere.
enum bios_state { BIOS_NONE, BIOS_BAD, BIOS_READY, BIOS_NO_COPY };
int bios_good(const char *path);                                        // the rules of the core: 4..8 MB, a PS2 ROM directory with a version, no arcade board
enum bios_state bios_find(char *name, size_t n);                        // copies what is new; name = the file that is ready, cannot be used or could not be copied
void bios_folder(void);                                                 // makes roms/ps2/bios where it is missing
uint64_t bios_look(void);                                               // another number when a file came, went or changed
#endif
