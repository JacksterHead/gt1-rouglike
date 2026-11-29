# GT1 Roguelike

A roguelike mode for the original Gran Turismo (PS1). It does not patch the disc.
You supply a disc image of your own copy. This repository holds no game files.

| Version | Where |
|---|---|
| Phone browser | `index.html` |
| PC, BizHawk emulator | [`pc/`](pc/README.txt) |
| New Nintendo 3DS | [`3ds/`](3ds/README.md) |

## Put the phone version online (once)

In this repository: **Settings > Pages > Deploy from a branch > `main` / `(root)` > Save**.
After a minute or two the page is at https://jacksterhead.github.io/gt1-rouglike/

## You need

- A disc image stored on the phone. `.chd` or `.pbp` are smallest. A large `.bin` may crash the browser.
- Internet. The emulator (EmulatorJS) downloads from cdn.emulatorjs.org.
- A PS1 BIOS is optional. Add yours (matching the disc region) if the game does not boot.

## First time

1. Choose the disc image and start the emulator.
2. Enter Simulation Mode and pass at least the B licence. Buy no car.
3. Tap **Save clean state**.
4. Type your credits and tap **Find my wallet**. If it asks again, buy something, then enter the new amount.
5. Pick your licences and a driver. A driver loads your clean state.

## Playing

- The yellow button at the top opens the run menu.
- Take a race, set it up in the game and drive it, holding the phone sideways. The page notices the race
  starting and switches the curses on by itself.
- Your next drive after taking a race is the race: do not qualify, test drive or take a licence test first.
  Drive only that one race.
- Back in the GT mode menus, your result is read from your prize money.
- The game is saved when you take a race, after each result and after taking a relic. Tap
  **Save my game now** after buying a car.
- After closing the page, choose the same disc file, then **Load my saved game**.

| Result | What happens |
|---|---|
| 1st | win bonus and a relic |
| 2nd or 3rd | you move on with nothing (a loss on a boss floor) |
| anything else, or quitting | repair bill and one life lost |

A drive of under about 15 seconds that pays nothing is not counted. A race with no prize money is judged after
about a minute in the menus, or at once with **No prize money: count as failed**.

## Rules

The page applies every curse and decides the result. Two things are still up to you: do not use the
emulator's own save states to undo a race, and do not sell prize cars.

## If it gets a race wrong

The run menu shows what the page thinks is on screen (`Sees: GT mode`, `race`, and so on).
Results rely on the US prize amounts, taken from fan sites. If your game pays differently, or the race
start is missed, switch **Automatic race start** to OFF: tap **LOCK IN** before the race and report your
finish yourself.

## Status

Tested only with stand-ins for the emulators, not with a real emulator, game or phone.
