/* Hands the roguelike the start of Gran Turismo's programs, read from the
 * disc, so it can tell which one is running.  Nothing in PS1 RAM is touched.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include <stdlib.h>
#include <string.h>

#include "../libpcsxcore/misc.h"
#include "../libpcsxcore/cdrom.h"
#include "../libpcsxcore/cdrom-async.h"
#include "rogue.h"

#define SECTOR 2048
#define MAX_SECTORS 32

static void next_sector(unsigned char *msf)
{
   if (++msf[2] < 75) return;
   msf[2] = 0;
   if (++msf[1] < 60) return;
   msf[1] = 0;
   msf[0]++;
}

/* the 2048 data bytes of one sector, or NULL */
static const unsigned char *read_sector(const unsigned char *msf)
{
   const unsigned char *raw;
   if (cdra_readTrack(msf)) return NULL;
   raw = cdra_getBuffer();
   return raw ? raw + 12 : NULL;
}

static void add_program(int which, const char *name)
{
   EXE_HEADER head;
   u8 bcd[4];
   unsigned char msf[3], *code;
   uint32_t size, got = 0;

   if (LoadCdromFile(name, 0, &head, bcd) != 0) return;   /* header only */
   if (memcmp(head.id, "PS-X EXE", 8)) return;
   size = SWAP32(head.t_size);
   if (size > MAX_SECTORS * SECTOR) size = MAX_SECTORS * SECTOR;
   if (size < SECTOR || !(code = malloc(size))) return;
   msf[0] = btoi(bcd[0]);
   msf[1] = btoi(bcd[1]);
   msf[2] = btoi(bcd[2]);
   while (got + SECTOR <= size) {
      const unsigned char *data = read_sector(msf);
      if (!data) break;
      memcpy(code + got, data, SECTOR);
      got += SECTOR;
      next_sector(msf);
   }
   rogue_add_program(which, SWAP32(head.t_addr), code, got);
   free(code);
}

static uint32_t le32(const unsigned char *p)
{
   return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* names of the programs in the disc's top folder, to show if the expected
 * ones are missing */
static void list_programs(void)
{
   unsigned char msf[3] = { 0, 2, 16 };      /* volume descriptor */
   const unsigned char *data = read_sector(msf);
   uint32_t block, sectors, s;
   char list[128];
   size_t used = 0;

   if (!data) return;
   block = le32(data + 156 + 2) + 150;
   sectors = le32(data + 156 + 10) / SECTOR;
   if (sectors > 4) sectors = 4;
   list[0] = 0;
   for (s = 0; s < sectors; s++, block++) {
      size_t at = 0;
      msf[0] = block / 4500;
      msf[1] = block / 75 % 60;
      msf[2] = block % 75;
      if (!(data = read_sector(msf))) break;
      while (at + 34 <= SECTOR && data[at] >= 34 && at + data[at] <= SECTOR) {
         size_t len = data[at + 32];
         const char *name = (const char *)data + at + 33;
         if (len > 6 && 33 + len <= data[at] && !memcmp(name + len - 6, ".EXE;1", 6)
             && used + len < sizeof(list) - 1) {
            memcpy(list + used, name, len - 2);   /* drop ";1" */
            used += len - 2;
            list[used++] = ' ';
            list[used] = 0;
         }
         at += data[at];
      }
   }
   rogue_set_disc_files(list);
}

void rogue_cd_scan(void)
{
   add_program(ROGUE_PROG_MENU, "GTMENU.EXE;1");
   add_program(ROGUE_PROG_RACE, "GTMAIN.EXE;1");
   add_program(ROGUE_PROG_OTHER, "GTOS.EXE;1");
   list_programs();
}
