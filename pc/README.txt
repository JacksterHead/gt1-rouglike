GT1 ROGUELIKE v0.1
==================
A roguelike mode for Gran Turismo (PS1), Simulation Mode. It is a script that
runs next to the game. It does not patch the disc.

YOU NEED
- A PC with the BizHawk emulator, version 2.9 or newer
- A PS1 BIOS and a disc image of your own copy of Gran Turismo

ONE-TIME SETUP
1. Start Gran Turismo in BizHawk and enter Simulation Mode.
2. Pass at least the B licence. A and International A make longer runs.
3. Do not buy a car yet. Make a savestate. This is your "clean state".

START
1. Load your clean state.
2. Tools > Lua Console > open gt1_roguelike.lua
3. Type the credits shown in the game and press "Find my wallet".
   US discs v1.0 and v1.1 use known addresses. Other discs are searched; you may
   be asked to change your balance (buy or sell something) and enter it again.
4. Pick your licences, then a driver. This OVERWRITES your credits.

EACH FLOOR
1. Pick one of three races. Each has a curse and a win bonus.
2. Set the race up in the game. Press LOCK IN just before you start it.
3. Race, then report your finish.

   1st          bonus credits + pick a relic
   2nd or 3rd   move on with nothing (on a BOSS floor this is a loss)
   4th / quit   repair bill + lose a life, new offers

No lives left: your wallet is wiped. Load the clean state and start over.
Boss floors are full championships. Clear the last floor to win.

HONOUR RULES (the script cannot check these)
- Report results truthfully
- No loading savestates to undo a race
- No selling prize cars
- Follow curses marked [honour]
- Use the car maker you are given for your first car, if you can afford one

CHANGING THINGS
Starting money, lives, curses, relics and events are plain tables at the top of
gt1_roguelike.lua. If a track direction differs from your game, trust the game.

Quitting mid-run: make a savestate too. The script remembers the run itself
(gt1_roguelike_save.lua).

STATUS
Not yet run in BizHawk or against the real game. It was tested against a
simulated emulator only. Balance numbers are first guesses.
