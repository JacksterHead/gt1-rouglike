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
- Take a race, set it up in the game, tap **LOCK IN** and hold the phone sideways.
- When you are back in the game menu, report your finish.
- The game is saved at LOCK IN, after each result and after taking a relic. Tap **Save my game now** after buying a car.
- After closing the page, choose the same disc file, then **Load my saved game**.

## Rules for the phone and PC versions (on your honour)

Report truthfully, follow `[honour]` curses and do not sell prize cars.

## Status

Tested only with stand-ins for the emulators, not with a real emulator, game or phone.
