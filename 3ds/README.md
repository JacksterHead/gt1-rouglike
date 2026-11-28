# GT1 Roguelike for New Nintendo 3DS

The roguelike built into the PCSX ReARMed PlayStation emulator, running under RetroArch.
It reads your credits straight from the emulated memory and draws the curses on the game picture.

## Get the app

GitHub builds it: **Actions > Build 3DS >** newest successful run **> Artifacts > gt1-roguelike-3ds**
(you must be signed in). Unzip it to get `gt1_roguelike.3dsx` and `gt1_roguelike.smdh`.

## Install

You need a New 3DS with Luma3DS 8.0 or newer and the Homebrew Launcher.

1. Copy both files to the `/3ds/` folder on the SD card.
2. Copy a disc image of your own copy of Gran Turismo to the card. `.chd` loads fastest.
3. Start it from the Homebrew Launcher, then use **Load Content** to pick the disc image.

## Controls

**Hold SELECT and press D-pad UP** to open or close the roguelike menu.
In the menu: D-pad moves, **A** selects, **B** closes. The game keeps running behind the menu, so pause it first.

## First time

1. Enter Simulation Mode and pass at least the B licence. Buy no car.
2. Make a save state in RetroArch. This is your clean state.
3. Open the roguelike menu, enter your credits and press A. If it asks again, buy something and enter the new amount.
4. Pick your licences and a driver.

For each new run, load the clean state first, then pick a driver.

## Playing

Pick a race, set it up in the game, then open the menu and choose **LOCK IN**.
After the race, open the menu in the game menu screen and report your finish.
Your run is stored in `gt1rogue_<disc id>.sav` in RetroArch's save folder.
Save your game itself with a save state or the memory card, as usual.

## Licence

`rogue.c`, `rogue.h` and `hook.py` are GPL-2.0-or-later. The emulator is
[PCSX ReARMed](https://github.com/libretro/pcsx_rearmed) and the app shell is
[RetroArch](https://github.com/libretro/RetroArch), each under its own licence.

## Status

The roguelike module is tested on its own with fake memory and a fake picture.
The app builds on GitHub with the roguelike linked in. It has not been run on a 3DS.
