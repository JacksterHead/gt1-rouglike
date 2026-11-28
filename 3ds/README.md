# GT1 Roguelike for New Nintendo 3DS

The roguelike built into the PCSX ReARMed PlayStation emulator, running under RetroArch.
It notices races by itself, applies every curse itself and reads your result from your credits.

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
In the menu: D-pad moves, **A** selects, **B** closes. The game keeps running behind the menu.
The menu also opens by itself with the verdict after a race.

## First time

1. Enter Simulation Mode and pass at least the B licence. Buy no car.
2. Make a save state in RetroArch. This is your clean state.
3. Open the roguelike menu. The top right should say `SEES: GT MODE`.
4. Enter your credits and press A. If it asks again, buy something and enter the new amount.
5. Pick your licences and a driver.

For each new run, load the clean state first, then pick a driver.

## Playing

1. Pick one of the three races in the roguelike menu.
2. Buy or choose a car, enter that race in the game and drive. The curses start by themselves.
3. Go back to the GT mode menus. The result is read from your prize money.

What counts:

- **Your next drive is the race.** After picking, do not qualify, test drive or take a licence test.
- Drive only the one race shown, even if it belongs to a series.
- 1st wins the bonus and a relic. 2nd or 3rd survives, except on boss floors. Anything else costs a life.
- Quitting a race costs a life. With no prize money the verdict comes after about a minute,
  or at once with **NO PRIZE MONEY: COUNT AS FAILED**.
- A drive under 15 seconds that pays nothing is not counted.

Your run is stored in `gt1rogue_<disc id>.sav` in RetroArch's save folder.
Runs from the earlier build are not carried over.
Save your game itself with a save state or the memory card, as usual.

## Curses

| Curse | What the app does |
|---|---|
| Smashed Mirror | Blacks out the top centre |
| Dead Dashboard | Blacks out the bottom |
| Tunnel Vision | Blacks out both sides |
| Fog Bank | Hazes the horizon |
| Low Roof | Blacks out the top 30% |
| Power Cuts | Screen goes black briefly every 7 seconds |
| Misfire | Face and shoulder buttons cut out briefly every 5 seconds |
| Loose Wheel | Steering jerks left or right every few seconds |
| Crossed Wires | Left and right are swapped |
| Entry Fee | Takes 1000 x tier from your credits |

Curses stay on for as long as the race program runs, including its pause menu and replay.

## If automatic start does not work

The app looks for the game's menu and race programs (`GTMENU.EXE`, `GTMAIN.EXE`) on your disc.

- **`NO AUTO RACE START ON THIS DISC`:** note the program names shown under it. You lock in
  and report results by hand until the app knows your disc.
- **`NOT FROM THIS EVENT`:** the game paid an amount the app does not expect. The amounts are
  those published for the US game. In the race briefing, set **AUTO RACE START: OFF** and
  report by hand.

## Licence

`rogue.c`, `rogue_cd.c`, `rogue.h` and `hook.py` are GPL-2.0-or-later. The emulator is
[PCSX ReARMed](https://github.com/libretro/pcsx_rearmed) and the app shell is
[RetroArch](https://github.com/libretro/RetroArch), each under its own licence.

## Status

Tested only with a stand-in for the game: made-up memory, picture and disc.
It has not been run with the real game or on a 3DS.
