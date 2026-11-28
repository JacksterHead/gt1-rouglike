#!/usr/bin/env python3
"""Add the roguelike layer to a PCSX ReARMed source tree.  Usage: hook.py <tree>"""
import pathlib
import shutil
import sys

tree = pathlib.Path(sys.argv[1])
here = pathlib.Path(__file__).resolve().parent


def edit(path, old, new):
    f = tree / path
    text = f.read_text()
    count = text.count(old)
    if count != 1:
        sys.exit(f"hook failed: expected 1 match in {path}, found {count}: {old!r}")
    f.write_text(text.replace(old, new))


for name in ("rogue.c", "rogue_cd.c", "rogue.h"):
    shutil.copy(here / name, tree / "frontend" / name)

edit("Makefile", "OBJS += frontend/libretro.o\n",
     "OBJS += frontend/libretro.o\nOBJS += frontend/rogue.o frontend/rogue_cd.o\n")

src = "frontend/libretro.c"
edit(src, '#include "revision.h"\n', '#include "revision.h"\n#include "rogue.h"\n')

# start and stop with the game
edit(src, "void retro_unload_game(void) {}\n",
     "void retro_unload_game(void) { rogue_shutdown(); }\n")
edit(src, "   set_retro_memmap();\n   retro_set_audio_buff_status_cb();\n",
     "   set_retro_memmap();\n"
     "   retro_set_audio_buff_status_cb();\n"
     "   {\n"
     "      const char *rogue_dir = NULL;\n"
     "      environ_cb(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &rogue_dir);\n"
     "      rogue_init(rogue_dir, CdromId);\n"
     "      if (!is_exe)\n"
     "         rogue_cd_scan();\n"
     "   }\n")

# buttons: the menu sees player 1 first
edit(src, "      switch (type)\n      {\n      case PSE_PAD_TYPE_GUNCON:\n",
     "      if (i == 0)\n"
     "      {\n"
     "         ret = rogue_input((uint8_t *)psxRegs.ptrs.psxM, (uint16_t)ret);\n"
     "         if (rogue_menu_open())\n"
     "         {\n"
     "            in_analog_left[0][0] = in_analog_left[0][1] = 128;\n"
     "            in_analog_right[0][0] = in_analog_right[0][1] = 128;\n"
     "            continue;\n"
     "         }\n"
     "      }\n\n"
     "      switch (type)\n      {\n      case PSE_PAD_TYPE_GUNCON:\n")

# sticks: steering and throttle curses reach analog pads too
last_stick = ("            in_analog_right[i][1] = axis_range_modifier(input_state_cb(i, RETRO_DEVICE_ANALOG, "
              "RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y), axis_bounds_modifier);\n")
edit(src, last_stick, last_stick +
     "            if (i == 0)\n"
     "            {\n"
     "               in_analog_left[0][0] = rogue_stick(ROGUE_STICK_STEER, in_analog_left[0][0]);\n"
     "               in_analog_right[0][1] = rogue_stick(ROGUE_STICK_PEDAL, in_analog_right[0][1]);\n"
     "            }\n")

# picture: curses and menu are drawn on a copy of the frame
edit(src,
     "   video_cb((vout_fb_dirty || !vout_can_dupe) ? vout_buf_ptr : NULL,\n"
     "       vout_width, vout_height, vout_pitch_b);\n",
     "   {\n"
     "      size_t rogue_pitch = vout_pitch_b;\n"
     "      const void *rogue_frame = rogue_video(\n"
     "            (vout_fb_dirty || !vout_can_dupe) ? vout_buf_ptr : NULL, vout_buf_ptr,\n"
     "            vout_width, vout_height, vout_pitch_b,\n"
     "            current_fmt == RETRO_PIXEL_FORMAT_XRGB8888, &rogue_pitch);\n"
     "      video_cb(rogue_frame, vout_width, vout_height, rogue_pitch);\n"
     "   }\n")
print("roguelike layer added")
