/* GT1 roguelike layer for the PCSX ReARMed libretro core. */
#ifndef GT1_ROGUE_H
#define GT1_ROGUE_H

#include <stddef.h>
#include <stdint.h>

#define ROGUE_RAM_SIZE 0x200000

/* the programs on the disc that matter: GT mode menus, racing, title/arcade */
enum { ROGUE_PROG_MENU, ROGUE_PROG_RACE, ROGUE_PROG_OTHER, ROGUE_PROGRAMS };
enum { ROGUE_STICK_STEER, ROGUE_STICK_PEDAL };

/* save_dir may be NULL; disc_id keeps one run file per disc */
void rogue_init(const char *save_dir, const char *disc_id);
void rogue_shutdown(void);

/* After rogue_init: the start of each program as the disc holds it, and the
 * address it loads to.  Seeing it in RAM is how a race start is noticed. */
void rogue_add_program(int which, uint32_t load_addr, const uint8_t *code, size_t len);
void rogue_set_disc_files(const char *names);   /* shown if detection is impossible */
void rogue_cd_scan(void);                       /* rogue_cd.c: does the two above */

/* Call once per frame with PS1 RAM and the libretro joypad bits of player 1.
 * Returns the bits the game may see. */
uint16_t rogue_input(uint8_t *ram, uint16_t pad);
int rogue_menu_open(void);

/* Analog sticks, 0..255 with 128 in the middle.  Returns what the game may see. */
uint8_t rogue_stick(int stick, uint8_t value);

/* frame: what the core was going to show (may be NULL for a repeated frame).
 * buf:   the core's last drawn picture.  Returns what to show instead. */
const void *rogue_video(const void *frame, const void *buf, unsigned w, unsigned h,
                        size_t pitch, int xrgb8888, size_t *out_pitch);

#endif
