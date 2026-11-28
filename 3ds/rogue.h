/* GT1 roguelike layer for the PCSX ReARMed libretro core. */
#ifndef GT1_ROGUE_H
#define GT1_ROGUE_H

#include <stddef.h>
#include <stdint.h>

#define ROGUE_RAM_SIZE 0x200000

/* save_dir may be NULL; disc_id keeps one run file per disc */
void rogue_init(const char *save_dir, const char *disc_id);
void rogue_shutdown(void);

/* Call once per frame with PS1 RAM and the libretro joypad bits of player 1.
 * Returns the bits the game may see. */
uint16_t rogue_input(uint8_t *ram, uint16_t pad);
int rogue_menu_open(void);

/* frame: what the core was going to show (may be NULL for a repeated frame).
 * buf:   the core's last drawn picture.  Returns what to show instead. */
const void *rogue_video(const void *frame, const void *buf, unsigned w, unsigned h,
                        size_t pitch, int xrgb8888, size_t *out_pitch);

#endif
