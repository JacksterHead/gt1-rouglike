/* GT1 roguelike layer for the PCSX ReARMed libretro core.
 * Menu: hold SELECT and press D-pad UP.  SPDX-License-Identifier: GPL-2.0-or-later */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rogue.h"

#define MAX_MONEY 999999999u
#define SAVE_MAGIC 0x32524754u /* "TGR2" */

/* libretro joypad bits */
#define PAD_B      (1 << 0)
#define PAD_SELECT (1 << 2)
#define PAD_START  (1 << 3)
#define PAD_UP     (1 << 4)
#define PAD_DOWN   (1 << 5)
#define PAD_LEFT   (1 << 6)
#define PAD_RIGHT  (1 << 7)
#define PAD_A      (1 << 8)
/* every face and shoulder button: what a misfire cuts (any control layout) */
#define PAD_ACTION ((1 << 0) | (1 << 1) | (1 << 8) | (1 << 9) | \
                    (1 << 10) | (1 << 11) | (1 << 12) | (1 << 13))

/* timings in emulated frames (60 a second, 50 on PAL discs) */
#define GRACE        600   /* periodic curses wait this long into a drive */
#define SHORT_DRIVE  900   /* a shorter drive that pays nothing is not a race */
#define PAY_TIMEOUT 3600   /* how long to wait in GT mode for prize money */

/* wallet addresses from published US cheat codes; other discs are searched */
static const uint32_t KNOWN[] = { 0x09B864, 0x09B8F4 };

/* ---------------- game data ---------------- */
typedef struct {
   const char *name, *need;
   int open;                    /* any car may enter */
   uint32_t pay[6], pole;       /* prize money by finishing place; pole bonus */
   const char *tracks[6];
} event_t;

/* prize money as published for the US game: each place pays a different sum,
 * which is how the finishing place is read from the wallet */
static const event_t EV1[] = {
   { "SUNDAY CUP", "ANY CAR", 1, { 3000, 1000, 500, 400, 300, 200 }, 1500,
     { "AUTUMN RING MINI", "HIGH SPEED RING", "GRAND VALLEY EAST" } },
   { "FF CHALLENGE", "FRONT-WHEEL DRIVE", 0, { 5000, 2000, 1500, 1000, 500, 300 }, 0,
     { "DEEP FOREST (REV)", "GRAND VALLEY EAST", "SS ROUTE 11" } },
   { "FR CHALLENGE", "FRONT ENGINE, REAR DRIVE", 0, { 5000, 2000, 1500, 1000, 500, 300 }, 0,
     { "GRAND VALLEY EAST (REV)", "DEEP FOREST", "GRAND VALLEY (REV)" } },
   { "4WD CHALLENGE", "FOUR-WHEEL DRIVE", 0, { 5000, 2000, 1500, 1000, 500, 300 }, 0,
     { "TRIAL MOUNTAIN (REV)", "GRAND VALLEY", "SS ROUTE 5 (REV)" } },
   { "LIGHTWEIGHT BATTLE", "LIGHTWEIGHT CAR", 0, { 5000, 3000, 2500, 1500, 1000, 500 }, 0,
     { "AUTUMN RING MINI (REV)", "CLUBMAN STAGE R5", "DEEP FOREST (REV)" } },
};
static const event_t EV2[] = {
   { "CLUBMAN CUP", "ANY CAR", 1, { 7000, 5000, 2000, 1000, 700, 500 }, 2500,
     { "AUTUMN RING", "CLUBMAN STAGE R5", "TRIAL MOUNTAIN" } },
   { "GRAN TURISMO CUP", "ANY CAR", 1, { 10000, 7000, 3000, 2000, 1000, 500 }, 0,
     { "GRAND VALLEY", "DEEP FOREST", "SS ROUTE 5", "TRIAL MOUNTAIN" } },
   { "MEGASPEED CUP", "ANY CAR", 1, { 15000, 10000, 5000, 2000, 1000, 500 }, 0,
     { "HIGH SPEED RING", "TEST COURSE", "HIGH SPEED RING (REV)" } },
   { "US-JAPAN", "AMERICAN OR JAPANESE", 0, { 10000, 7000, 5000, 2000, 1000, 500 }, 0,
     { "TRIAL MOUNTAIN (REV)", "SS ROUTE 5", "HIGH SPEED RING" } },
   { "UK-JAPAN", "BRITISH OR JAPANESE", 0, { 10000, 7000, 5000, 2000, 1000, 500 }, 0,
     { "TRIAL MOUNTAIN (REV)", "SS ROUTE 5", "HIGH SPEED RING" } },
   { "UK-US", "BRITISH OR AMERICAN", 0, { 10000, 7000, 5000, 2000, 1000, 500 }, 0,
     { "TRIAL MOUNTAIN (REV)", "SS ROUTE 5", "HIGH SPEED RING" } },
   { "NORMAL CAR SPEED", "UNTUNED CAR", 0, { 50000, 10000, 5000, 4000, 2000, 500 }, 0,
     { "AUTUMN RING MINI (REV)", "GRAND VALLEY EAST (REV)", "SS ROUTE 11 (REV)" } },
};
static const event_t EV3[] = {
   { "GT WORLD CUP", "ANY CAR", 1, { 20000, 10000, 5000, 4000, 2000, 1000 }, 0,
     { "HIGH SPEED RING", "TRIAL MOUNTAIN", "GRAND VALLEY", "SS ROUTE 5", "DEEP FOREST", "SS ROUTE 11" } },
   { "HARD-TUNED CONTEST", "NO RACE-MOD/SPECIAL CARS", 0, { 50000, 30000, 20000, 10000, 5000, 1000 }, 0,
     { "HIGH SPEED RING (REV)", "GRAND VALLEY (REV)", "AUTUMN RING (REV)" } },
};
static const event_t *const EVENTS[3] = { EV1, EV2, EV3 };
static const int EVENT_COUNT[3] = { 5, 7, 2 };
static const int BOSS_EVENT[3] = { 0, 1, 0 };

/* plans: tier 1-3, +10 marks a boss floor */
static const int PLANS[3][10] = {
   { 1, 1, 11, 1, 1, 11 },
   { 1, 1, 1, 11, 2, 2, 2, 12 },
   { 1, 1, 1, 11, 2, 2, 12, 3, 3, 13 },
};
static const int PLAN_LEN[3] = { 6, 8, 10 };

static const struct { const char *name; uint32_t money; int lives; } DRIVERS[3] = {
   { "PRIVATEER", 12000, 3 }, { "TRUST FUND", 25000, 2 }, { "SCRAPPER", 8000, 4 },
};

/* every curse is applied by this code; none relies on the player */
enum { C_MIRROR, C_DASH, C_TUNNEL, C_FOG, C_ROOF, C_BLINK, C_MISFIRE, C_TWITCH, C_CROSSED, C_FEE, C_COUNT };
#define SCREEN_CURSES 0x3F
static const struct { const char *name, *text; int mult10; } CURSES[C_COUNT] = {
   { "SMASHED MIRROR", "TOP CENTRE BLACKED OUT", 12 },
   { "DEAD DASHBOARD", "BOTTOM BLACKED OUT", 15 },
   { "TUNNEL VISION", "SIDES BLACKED OUT", 16 },
   { "FOG BANK", "HAZE ON THE HORIZON", 18 },
   { "LOW ROOF", "TOP 30% BLACKED OUT", 17 },
   { "POWER CUTS", "SCREEN BLINKS OUT", 18 },
   { "MISFIRE", "PEDALS AND BUTTONS CUT OUT", 16 },
   { "LOOSE WHEEL", "STEERING KICKS ON ITS OWN", 15 },
   { "CROSSED WIRES", "LEFT AND RIGHT SWAPPED", 20 },
   { "ENTRY FEE", "COSTS 1000 X TIER", 15 },
};

enum { RL_SPARE, RL_SPONSOR, RL_INSURANCE, RL_TOW, RL_WIPE, RL_REROLL, RL_BANK, RL_WAIVER, RL_CASH, RL_COUNT };
static const struct { const char *name, *text; int unique; } RELICS[RL_COUNT] = {
   { "SPARE CHASSIS", "+1 LIFE", 0 },
   { "TITLE SPONSOR", "+25% WIN BONUS (STACKS)", 0 },
   { "INSURANCE", "REPAIR BILLS HALVED", 1 },
   { "TOW TRUCK", "NEXT LOSS COSTS NO LIFE", 0 },
   { "VISOR TEAR-OFF", "CLEAR SCREEN CURSES ONCE", 0 },
   { "SCOUT REPORT", "REROLL OFFERS ONCE", 0 },
   { "SAVINGS", "5% INTEREST PER RACE SURVIVED", 1 },
   { "FEE WAIVER", "ENTRY FEES ARE FREE", 1 },
   { "CASH DROP", "+5000 CREDITS NOW", 0 },
};
static const uint32_t BASE_BONUS[3] = { 3000, 7000, 12000 };

/* ---------------- state ---------------- */
enum { P_CALIBRATE, P_LICENCE, P_DRIVER, P_DRAFT, P_BRIEFING, P_RACING, P_RELIC, P_OVER, P_VICTORY, P_COUNT };

typedef struct { int32_t event, track, curses; uint32_t bonus; } offer_t;

typedef struct {
   uint32_t magic, size;
   int32_t phase, plan, floor, lives, pick, wiped, best;
   uint32_t rng;
   int32_t addr_count;
   uint32_t addr[4];
   int32_t relic[RL_COUNT];
   int32_t relic_offer[3];
   offer_t offer[3];
   int32_t manual;              /* player switched automatic race start off */
   int32_t long_drive, forfeit; /* about the race in progress */
   uint32_t stake;              /* credits when it started */
} state_t;

static state_t S;
static uint8_t *RAM;
static char save_path[512];
static char note[2][54];

static int menu, cursor, confirm_abandon, wait_release, overlay_was_on;
static uint16_t last_pad;
static uint32_t frames;
static uint32_t typed = 10000;
static int digit = 4;           /* 0 = ones */
static uint32_t *candidates;
static int candidate_count, scans;
static uint8_t *out_buf;
static size_t out_size;

/* ---- what the game is doing ---- */
enum { SCR_UNKNOWN, SCR_MENU, SCR_RACE, SCR_OTHER };
static const char *const SCREENS[4] = { "?", "GT MODE", "RACE", "TITLE" };
#define SIG_LEN 64
#define SIGS 4
typedef struct {
   uint8_t *code;
   size_t len;
   uint32_t base;
   int usable;
   uint32_t at[SIGS];
   uint8_t sig[SIGS][SIG_LEN];
} prog_t;
static prog_t progs[ROGUE_PROGRAMS];
static int sig_stale;
static char disc_files[128];
static int screen, last_screen, have_menu_wallet, lock_frames, kick_left, kick_dir;
static uint32_t menu_frames, steady, seen, menu_wallet, race_frames, next_kick;
static uint32_t noise_state = 0x9E3779B9u;

static void set_note(int line, const char *fmt, ...)
{
   va_list ap;
   va_start(ap, fmt);
   vsnprintf(note[line], sizeof(note[line]), fmt, ap);
   va_end(ap);
}
static void say(const char *a, const char *b)
{
   set_note(0, "%s", a);
   set_note(1, "%s", b);
}

static void save(void)
{
   FILE *f;
   if (!save_path[0] || !(f = fopen(save_path, "wb")))
      return;
   fwrite(&S, 1, sizeof(S), f);
   fclose(f);
}

static int state_ok(const state_t *s)
{
   int i;
   if (s->magic != SAVE_MAGIC || s->size != sizeof(*s)) return 0;
   if (s->phase < 0 || s->phase >= P_COUNT || s->plan < 0 || s->plan > 2) return 0;
   if (s->floor < 1 || s->floor > PLAN_LEN[s->plan] || s->pick < 0 || s->pick > 2) return 0;
   if (s->addr_count < 0 || s->addr_count > 4) return 0;
   if (s->phase == P_RELIC && s->floor >= PLAN_LEN[s->plan]) return 0;
   for (i = 0; i < s->addr_count; i++)
      if (s->addr[i] > ROGUE_RAM_SIZE - 4) return 0;
   for (i = 0; i < 3; i++) {
      int tier = PLANS[s->plan][s->floor - 1] % 10 - 1;
      const offer_t *o = &s->offer[i];
      if (s->relic_offer[i] < 0 || s->relic_offer[i] >= RL_COUNT) return 0;
      if (s->phase < P_DRAFT || s->phase > P_RACING) continue;
      if (o->event < 0 || o->event >= EVENT_COUNT[tier] || o->track < 0 || o->track > 5) return 0;
      if (!EVENTS[tier][o->event].tracks[o->track]) return 0;
   }
   return 1;
}

static void drop_programs(void)
{
   int i;
   for (i = 0; i < ROGUE_PROGRAMS; i++)
      free(progs[i].code);
   memset(progs, 0, sizeof(progs));
   sig_stale = 0;
}

static void fresh_state(void)
{
   memset(&S, 0, sizeof(S));
   S.magic = SAVE_MAGIC;
   S.size = sizeof(S);
   S.phase = P_CALIBRATE;
   S.floor = 1;
}

void rogue_init(const char *save_dir, const char *disc_id)
{
   state_t loaded;
   FILE *f;

   fresh_state();
   menu = cursor = confirm_abandon = wait_release = overlay_was_on = 0;
   last_pad = 0;
   free(candidates);
   candidates = NULL;
   candidate_count = scans = 0;
   frames = 0;
   drop_programs();
   disc_files[0] = 0;
   screen = last_screen = SCR_UNKNOWN;
   have_menu_wallet = lock_frames = kick_left = kick_dir = 0;
   menu_frames = steady = seen = menu_wallet = race_frames = next_kick = 0;
   snprintf(save_path, sizeof(save_path), "%s%sgt1rogue_%.16s.sav",
            save_dir ? save_dir : "", save_dir && save_dir[0] ? "/" : "",
            disc_id && disc_id[0] ? disc_id : "disc");
   if ((f = fopen(save_path, "rb"))) {
      if (fread(&loaded, 1, sizeof(loaded), f) == sizeof(loaded) && state_ok(&loaded))
         S = loaded;
      fclose(f);
   }
   say("HOLD SELECT + UP TO OPEN OR CLOSE", "");
}

void rogue_shutdown(void)
{
   if (S.magic == SAVE_MAGIC)
      save();
   free(candidates);
   free(out_buf);
   drop_programs();
   screen = last_screen = SCR_UNKNOWN;
   candidates = NULL;
   out_buf = NULL;
   out_size = 0;
   candidate_count = menu = 0;
   RAM = NULL;
}

int rogue_menu_open(void) { return menu; }

/* ---------------- which program is running ----------------
 * GT1 loads its menus and its races as separate programs to the same address.
 * A few pieces of each, read from the disc, show which one is in memory. */
void rogue_add_program(int which, uint32_t load_addr, const uint8_t *code, size_t len)
{
   prog_t *p;
   if (which < 0 || which >= ROGUE_PROGRAMS || !code || len < SIG_LEN)
      return;
   if (len > 0x20000)
      len = 0x20000;
   p = &progs[which];
   free(p->code);
   if (!(p->code = malloc(len)))
      return;
   memcpy(p->code, code, len);
   p->len = len;
   p->base = load_addr;
   sig_stale = 1;
}

void rogue_set_disc_files(const char *names)
{
   snprintf(disc_files, sizeof(disc_files), "%s", names ? names : "");
}

/* is this piece of program k something no other program would leave there? */
static int distinct(int k, size_t off)
{
   const prog_t *p = &progs[k];
   uint32_t a = p->base + (uint32_t)off;
   int i, j, used = 0;

   for (i = 0; i < SIG_LEN; i++)
      used += p->code[off + i] != 0;
   if (used < SIG_LEN / 3)
      return 0;
   for (j = 0; j < ROGUE_PROGRAMS; j++) {
      const prog_t *q = &progs[j];
      if (j == k || !q->code)
         continue;
      if (a >= q->base && a - q->base + SIG_LEN <= q->len) {
         if (!memcmp(p->code + off, q->code + (a - q->base), SIG_LEN))
            return 0;
      } else if (q->base == p->base)
         return 0;              /* old memory could still be there */
   }
   return 1;
}

static void build_signatures(void)
{
   int k, i;
   size_t off;

   sig_stale = 0;
   for (k = 0; k < ROGUE_PROGRAMS; k++) {
      prog_t *p = &progs[k];
      size_t n = 0, nth = 0;
      p->usable = 0;
      if (!p->code)
         continue;
      for (off = 0; off + SIG_LEN <= p->len; off += SIG_LEN)
         n += distinct(k, off);
      if (n < SIGS)
         continue;
      for (off = 0, i = 0; off + SIG_LEN <= p->len && i < SIGS; off += SIG_LEN) {
         if (!distinct(k, off) || nth++ != (size_t)i * (n - 1) / (SIGS - 1))
            continue;
         p->at[i] = (p->base + (uint32_t)off) & (ROGUE_RAM_SIZE - 1);
         if (p->at[i] > ROGUE_RAM_SIZE - SIG_LEN)
            break;
         memcpy(p->sig[i], p->code + off, SIG_LEN);
         i++;
      }
      p->usable = i == SIGS;
   }
   for (k = 0; k < ROGUE_PROGRAMS; k++) {
      free(progs[k].code);
      progs[k].code = NULL;
   }
}

static int resident(const prog_t *p)
{
   int i, hits = 0;
   /* the first piece is overwritten first when something else loads */
   if (!p->usable || memcmp(RAM + p->at[0], p->sig[0], SIG_LEN))
      return 0;
   for (i = 1; i < SIGS; i++)
      hits += !memcmp(RAM + p->at[i], p->sig[i], SIG_LEN);
   return hits >= SIGS - 2;
}

static int detect(void)
{
   int k;
   for (k = 0; k < ROGUE_PROGRAMS; k++)
      if (resident(&progs[k]))
         return k + 1;
   return SCR_UNKNOWN;
}

static int have_auto(void) { return progs[ROGUE_PROG_MENU].usable && progs[ROGUE_PROG_RACE].usable; }
static int auto_on(void) { return have_auto() && !S.manual; }
static int in_gt_mode(void) { return !auto_on() || screen == SCR_MENU; }
static int cursed(void) { return S.phase == P_RACING && (!auto_on() || screen == SCR_RACE); }
static int misfiring(void) { return race_frames > GRACE && (race_frames - GRACE) % 300 >= 282; }
static int blinking(void) { return race_frames > GRACE && (race_frames - GRACE) % 420 >= 396; }

static uint32_t noise(void)
{
   noise_state ^= noise_state << 13;
   noise_state ^= noise_state >> 17;
   noise_state ^= noise_state << 5;
   return noise_state;
}

/* ---------------- wallet ---------------- */
static uint32_t peek(uint32_t a) { uint32_t v; memcpy(&v, RAM + a, 4); return v; }
static uint32_t wallet(void) { return S.addr_count ? peek(S.addr[0]) : 0; }

static void set_wallet(uint32_t v)
{
   int i;
   if (v > MAX_MONEY) v = MAX_MONEY;
   for (i = 0; i < S.addr_count; i++)
      memcpy(RAM + S.addr[i], &v, 4);
}
static void add_money(uint32_t v)
{
   uint32_t w = wallet();
   set_wallet(w > MAX_MONEY - v ? MAX_MONEY : w + v);
}
static void pay(uint32_t v)
{
   uint32_t w = wallet();
   set_wallet(w > v ? w - v : 0);
}

static void found(const uint32_t *list, int n)
{
   S.addr_count = n;
   memcpy(S.addr, list, n * sizeof(*list));
   S.phase = P_LICENCE;
   cursor = 0;
   free(candidates);
   candidates = NULL;
   candidate_count = scans = 0;
   say("WALLET FOUND.", "");
}

static void calibrate(void)
{
   uint32_t a, *hits, first[4];
   int n = 0, i;

   if (!typed) { say("ENTER THE CREDITS THE GAME SHOWS.", ""); return; }
   if (!candidates) {
      for (i = 0; i < 2; i++)
         if (peek(KNOWN[i]) == typed) { found(&KNOWN[i], 1); return; }
      for (a = 0; a <= ROGUE_RAM_SIZE - 4; a += 4)
         if (peek(a) == typed) n++;
      if (!(hits = malloc((n ? n : 1) * sizeof(*hits)))) { say("OUT OF MEMORY.", ""); return; }
      for (a = 0, i = 0; a <= ROGUE_RAM_SIZE - 4 && i < n; a += 4)
         if (peek(a) == typed) hits[i++] = a;
      candidates = hits;
   } else {
      for (i = 0; i < candidate_count; i++)
         if (peek(candidates[i]) == typed) candidates[n++] = candidates[i];
   }
   candidate_count = n;
   scans++;
   if (!n) {
      free(candidates);
      candidates = NULL;
      scans = 0;
      say("NO MATCH. CHECK THE NUMBER IN THE", "GT MODE MENU AND TRY AGAIN.");
   } else if (n == 1 || (scans >= 3 && n <= 4)) {
      memcpy(first, candidates, n * sizeof(*first));
      found(first, n);
   } else {
      set_note(0, "%d SPOTS. CHANGE YOUR CREDITS (BUY OR", n);
      set_note(1, "SELL), ENTER THE NEW AMOUNT AGAIN.");
   }
}

/* ---------------- run logic ---------------- */
static int rnd(int n)
{
   S.rng = (uint32_t)(((uint64_t)S.rng * 48271u) % 2147483647u);
   return S.rng % n;
}
static void shuffle(int *t, int n)
{
   int i;
   for (i = n - 1; i > 0; i--) {
      int j = rnd(i + 1), v = t[i];
      t[i] = t[j];
      t[j] = v;
   }
}
static int tier(void) { return PLANS[S.plan][S.floor - 1] % 10 - 1; }
static int boss(void) { return PLANS[S.plan][S.floor - 1] > 10; }
static int floors(void) { return PLAN_LEN[S.plan]; }

static void make_offer(offer_t *o, int event, int track, int curses)
{
   uint64_t bonus = BASE_BONUS[tier()] * (boss() ? 3 : 1);
   uint64_t div = 1;
   int i;
   for (i = 0; i < C_COUNT; i++)
      if (curses & (1 << i)) { bonus *= CURSES[i].mult10; div *= 10; }
   o->event = event;
   o->track = track;
   o->curses = curses;
   o->bonus = (uint32_t)((bonus / div + 50) / 100 * 100);
}

static void make_offers(void)
{
   int curse[C_COUNT], pairs[48], open[24], t = tier(), n = 0, no = 0, i, j, pick[3];

   for (i = 0; i < C_COUNT; i++) curse[i] = i;
   shuffle(curse, C_COUNT);
   if (boss()) {
      /* one race of the tier's big cup, with extra curses */
      const event_t *e = &EVENTS[t][BOSS_EVENT[t]];
      int track[6], count = 0, per = S.floor == floors() ? 3 : 2;
      while (count < 6 && e->tracks[count]) {
         track[count] = count;
         count++;
      }
      shuffle(track, count);
      for (i = 0; i < 3; i++) {
         int mask = 0;
         for (j = 0; j < per; j++) mask |= 1 << curse[i * per + j];
         make_offer(&S.offer[i], BOSS_EVENT[t], track[i % count], mask);
      }
      return;
   }
   for (i = 0; i < EVENT_COUNT[t]; i++)
      for (j = 0; j < 6 && EVENTS[t][i].tracks[j]; j++) {
         pairs[n++] = i * 8 + j;
         if (EVENTS[t][i].open) open[no++] = i * 8 + j;
      }
   /* one offer is always open to any car, so a run cannot soft-lock */
   pick[0] = open[rnd(no)];
   shuffle(pairs, n);
   for (i = 0, j = 1; i < n && j < 3; i++)
      if (pairs[i] != pick[0]) pick[j++] = pairs[i];
   shuffle(pick, 3);
   for (i = 0; i < 3; i++)
      make_offer(&S.offer[i], pick[i] / 8, pick[i] % 8, 1 << curse[i]);
}

static void to_draft(void)
{
   make_offers();
   S.phase = P_DRAFT;
   S.pick = S.wiped = 0;
   cursor = 0;
}

static void new_run(int d)
{
   memset(S.relic, 0, sizeof(S.relic));
   S.floor = 1;
   S.lives = DRIVERS[d].lives;
   set_wallet(DRIVERS[d].money);
   to_draft();
   set_note(0, "%s. TAKE A RACE, THEN BUY ITS CAR.", DRIVERS[d].name);
   set_note(1, "");
}

static void begin_drive(void)
{
   race_frames = 0;
   kick_left = 0;
   noise_state ^= frames * 2654435761u;
   if (!noise_state) noise_state = 1;
   next_kick = GRACE + noise() % 240;
}

static void start_race(void)
{
   S.phase = P_RACING;
   S.stake = menu_wallet;
   S.long_drive = S.forfeit = 0;
   begin_drive();
   cursor = 0;
   confirm_abandon = 0;
   if (menu) {
      menu = 0;
      wait_release = 1;
   }
   say(auto_on() ? "RACE IN PROGRESS." : "REPORT WHEN BACK IN THE GAME MENU.", "");
   save();
}

static uint32_t fee(void)
{
   if (!(S.offer[S.pick].curses & (1 << C_FEE)) || S.relic[RL_WAIVER]) return 0;
   return 1000 * (tier() + 1);
}

static void interest(void)
{
   if (S.relic[RL_BANK]) {
      uint32_t gain = wallet() / 20;
      add_money(gain > 2000 ? 2000 : gain);
   }
}

static void offer_relics(void)
{
   int pool[RL_COUNT], n = 0, i;
   for (i = 0; i < RL_COUNT; i++)
      if (!(RELICS[i].unique && S.relic[i])) pool[n++] = i;
   shuffle(pool, n);
   for (i = 0; i < 3; i++) S.relic_offer[i] = pool[i];
   S.phase = P_RELIC;
   cursor = 0;
}

/* place 1..6, or 7 when the race paid nothing */
static const char *const PLACES[8] = { "", "1ST", "2ND", "3RD", "4TH", "5TH", "6TH", "NO PRIZE" };

static void result(int place)
{
   offer_t o = S.offer[S.pick];
   uint32_t cost = fee();

   if (S.floor > S.best) S.best = S.floor;
   if (cost) pay(cost);          /* the game's own screens are gone by now */
   S.wiped = S.long_drive = S.forfeit = 0;
   cursor = 0;
   if (place == 1) {
      uint32_t bonus = (uint32_t)((uint64_t)o.bonus * (4 + S.relic[RL_SPONSOR]) / 4);
      add_money(bonus);
      interest();
      if (S.floor == floors()) {
         S.phase = P_VICTORY;
         set_note(0, "RUN COMPLETE WITH %u CREDITS.", (unsigned)wallet());
      } else {
         offer_relics();
         set_note(0, "1ST PLACE! BONUS +%u. TAKE A RELIC.", (unsigned)bonus);
      }
      set_note(1, "");
   } else if (place <= 3 && !boss()) {
      interest();
      S.floor++;
      to_draft();
      set_note(0, "%s PLACE: YOU SURVIVE.", PLACES[place]);
      set_note(1, "NO BONUS AND NO RELIC.");
   } else {
      uint32_t bill = wallet() / (S.relic[RL_INSURANCE] ? 10 : 5);
      int towed = S.relic[RL_TOW] > 0;
      pay(bill);
      if (towed) S.relic[RL_TOW]--;
      else S.lives--;
      if (S.lives <= 0) {
         set_wallet(0);
         S.phase = P_OVER;
         set_note(0, "%s. OUT OF LIVES ON FLOOR %d.", PLACES[place], (int)S.floor);
         set_note(1, "WALLET WIPED.");
      } else {
         to_draft();
         set_note(0, "%s: FAILED. REPAIR BILL %u.", PLACES[place], (unsigned)bill);
         set_note(1, "%s", towed ? "TOW TRUCK SAVED YOUR LIFE." : "YOU LOST A LIFE.");
      }
   }
   if (cost && !note[1][0]) set_note(1, "ENTRY FEE %u PAID.", (unsigned)cost);
}

/* ---------------- automatic race start and result ---------------- */
static void open_menu(void)
{
   menu = 1;
   cursor = 0;
   confirm_abandon = 0;
   wait_release = 0;
   lock_frames = 45;            /* so a button mashed at the game picks nothing */
}

static void finish(int place)
{
   result(place);
   open_menu();
   save();
}

/* back to the briefing, nothing lost */
static void not_counted(void)
{
   S.phase = P_BRIEFING;
   S.long_drive = S.forfeit = 0;
   open_menu();
   save();
}

static int payout_place(uint32_t now)
{
   const event_t *e = &EVENTS[tier()][S.offer[S.pick].event];
   uint32_t got;
   int i;

   if (now <= S.stake) return 0;
   got = now - S.stake;
   for (i = 0; i < 6; i++)
      if (got == e->pay[i] || (e->pole && got == e->pay[i] + e->pole))
         return i + 1;
   return 0;
}

/* back in GT mode with a race to judge */
static void settle(void)
{
   int place;

   if (menu_frames < 120 || steady < 60) return;    /* let the game settle */
   if (S.forfeit) { finish(7); return; }
   if ((place = payout_place(seen))) {
      finish(place);
   } else if (seen == S.stake && !S.long_drive) {
      say("TOO SHORT TO BE A RACE. NOT COUNTED.", "");
      not_counted();
   } else if (menu_frames >= PAY_TIMEOUT) {
      if (seen > S.stake) {
         set_note(0, "PAID %u: NOT FROM THIS EVENT.", (unsigned)(seen - S.stake));
         set_note(1, "NOT COUNTED. RACE THE ONE SHOWN BELOW.");
         not_counted();
      } else
         finish(7);
   }
}

static void race_tick(void)
{
   race_frames++;
   if (kick_left) kick_left--;
   if (race_frames >= next_kick) {
      kick_dir = noise() & 1 ? -1 : 1;
      kick_left = 14;
      next_kick = race_frames + 180 + noise() % 240;
   }
}

/* once a frame: notice races starting and ending */
static void watch(void)
{
   if (sig_stale) build_signatures();
   if (!auto_on()) {
      screen = last_screen = SCR_UNKNOWN;
      if (S.phase == P_RACING) race_tick();
      return;
   }
   screen = detect();
   if (screen == SCR_MENU) {
      if (last_screen != SCR_MENU) menu_frames = steady = 0;
      last_screen = SCR_MENU;
      menu_frames++;
      if (!S.addr_count) return;
      if (steady && wallet() == seen) steady++;
      else {
         seen = wallet();
         steady = 1;
      }
      if (S.phase == P_RACING) settle();
      else if (steady >= 10 && seen <= MAX_MONEY) {
         menu_wallet = seen;
         have_menu_wallet = 1;
      }
   } else if (screen == SCR_RACE) {
      if (last_screen == SCR_MENU) {
         if (S.phase == P_BRIEFING && have_menu_wallet)
            start_race();
         else if (S.phase == P_RACING) {
            /* driving again before the last race was paid: quitting counts */
            if (S.long_drive) S.forfeit = 1;
            begin_drive();
            save();
         }
      }
      last_screen = SCR_RACE;
      if (S.phase == P_RACING) {
         race_tick();
         if (race_frames >= SHORT_DRIVE && !S.long_drive) {
            S.long_drive = 1;
            save();
         }
      }
   } else if (screen)
      last_screen = screen;      /* title or Arcade Mode: not our race */
}

static void take_relic(int i)
{
   int id = S.relic_offer[i];
   if (id == RL_SPARE) S.lives++;
   else if (id == RL_CASH) add_money(5000);
   else if (RELICS[id].unique) S.relic[id] = 1;
   else S.relic[id]++;
   S.floor++;
   to_draft();
   set_note(0, "GOT %s.", RELICS[id].name);
   set_note(1, "");
}

/* ---------------- menu ---------------- */
enum { A_NONE, A_PLAN, A_RESEARCH, A_DRIVER, A_OFFER, A_REROLL, A_LOCK, A_RESULT, A_WIPE, A_RELIC, A_NEW, A_ABANDON,
       A_CLOSE, A_FORFEIT, A_AUTO };
typedef struct { char label[48]; int action, arg; } item_t;

static void add_item(item_t *it, int *n, int action, int arg, const char *fmt, ...)
{
   va_list ap;
   va_start(ap, fmt);
   vsnprintf(it[*n].label, sizeof(it[*n].label), fmt, ap);
   va_end(ap);
   it[*n].action = action;
   it[*n].arg = arg;
   (*n)++;
}

static int build_items(item_t *it)
{
   int n = 0, i;
   int can_wipe = S.relic[RL_WIPE] && !S.wiped && (S.offer[S.pick].curses & SCREEN_CURSES);

   switch (S.phase) {
   case P_LICENCE:
      add_item(it, &n, A_PLAN, 0, "LICENCE B: 6 FLOORS");
      add_item(it, &n, A_PLAN, 1, "B + A: 8 FLOORS");
      add_item(it, &n, A_PLAN, 2, "B + A + INT-A: 10 FLOORS");
      if (have_auto())
         add_item(it, &n, A_AUTO, 0, "AUTO RACE START: %s", S.manual ? "OFF" : "ON");
      add_item(it, &n, A_RESEARCH, 0, "SEARCH FOR THE WALLET AGAIN");
      break;
   case P_DRIVER:
      for (i = 0; i < 3; i++)
         add_item(it, &n, A_DRIVER, i, "%s: %u CR, %d LIVES", DRIVERS[i].name,
                  (unsigned)DRIVERS[i].money, DRIVERS[i].lives);
      break;
   case P_DRAFT:
      for (i = 0; i < 3; i++)
         add_item(it, &n, A_OFFER, i, "%s  +%u", EVENTS[tier()][S.offer[i].event].name,
                  (unsigned)S.offer[i].bonus);
      if (S.relic[RL_REROLL]) add_item(it, &n, A_REROLL, 0, "USE SCOUT REPORT (REROLL)");
      break;
   case P_BRIEFING:
      if (auto_on()) add_item(it, &n, A_CLOSE, 0, "CLOSE AND GO RACING");
      else add_item(it, &n, A_LOCK, 0, "LOCK IN (CURSES GO LIVE)");
      if (can_wipe) add_item(it, &n, A_WIPE, 0, "USE VISOR TEAR-OFF");
      /* a way out if this disc pays other prize money than expected */
      if (have_auto())
         add_item(it, &n, A_AUTO, 0, "AUTO RACE START: %s", S.manual ? "OFF" : "ON");
      break;
   case P_RACING:
      if (auto_on()) {
         add_item(it, &n, A_CLOSE, 0, "BACK TO THE GAME");
      } else {
         add_item(it, &n, A_RESULT, 1, "I FINISHED 1ST");
         add_item(it, &n, A_RESULT, 2, boss() ? "2ND OR 3RD (A LOSS HERE)" : "2ND OR 3RD");
         add_item(it, &n, A_RESULT, 4, "4TH OR WORSE, OR I QUIT");
      }
      if (can_wipe) add_item(it, &n, A_WIPE, 0, "USE VISOR TEAR-OFF");
      if (auto_on() && screen == SCR_MENU)
         add_item(it, &n, A_FORFEIT, 0, "NO PRIZE MONEY: COUNT AS FAILED");
      break;
   case P_RELIC:
      for (i = 0; i < 3; i++)
         add_item(it, &n, A_RELIC, i, "%s", RELICS[S.relic_offer[i]].name);
      break;
   case P_OVER:
   case P_VICTORY:
      add_item(it, &n, A_NEW, 0, "NEW RUN");
      break;
   }
   if (S.phase >= P_DRAFT && S.phase <= P_RELIC)
      add_item(it, &n, A_ABANDON, 0, confirm_abandon ? "REALLY ABANDON? PRESS A AGAIN" : "ABANDON RUN");
   return n;
}

static void say_briefing(void)
{
   if (auto_on())
      say("SET IT UP IN THE GAME AND DRIVE.", "THE CURSES START BY THEMSELVES.");
   else
      say("SET UP THIS RACE IN THE GAME,", "THEN LOCK IN. B CLOSES THIS MENU.");
}

static void activate(const item_t *it)
{
   if (it->action != A_ABANDON) confirm_abandon = 0;
   /* these change the credits, which are only in memory in GT mode */
   if ((it->action == A_DRIVER || it->action == A_RELIC || it->action == A_FORFEIT) && !in_gt_mode()) {
      say("DO THIS IN THE GT MODE MENUS.", "");
      return;
   }
   switch (it->action) {
   case A_PLAN:
      /* the seed comes from when the player pressed the button */
      S.rng = (frames * 2654435761u) % 2147483646u + 1;
      S.plan = it->arg;
      S.floor = 1;
      S.phase = P_DRIVER;
      cursor = 0;
      say("PICKING A DRIVER OVERWRITES CREDITS.", "LOAD YOUR CLEAN SAVESTATE FIRST.");
      break;
   case A_RESEARCH:
      S.addr_count = 0;
      S.phase = P_CALIBRATE;
      cursor = 0;
      say("", "");
      break;
   case A_DRIVER: new_run(it->arg); break;
   case A_OFFER:
      S.pick = it->arg;
      S.phase = P_BRIEFING;
      cursor = 0;
      say_briefing();
      break;
   case A_REROLL: S.relic[RL_REROLL]--; make_offers(); cursor = 0; break;
   case A_LOCK: start_race(); break;
   case A_CLOSE: menu = 0; wait_release = 1; break;
   case A_FORFEIT: finish(7); break;
   case A_AUTO:
      S.manual = !S.manual;
      if (S.phase == P_BRIEFING) say_briefing();
      break;
   case A_RESULT: result(it->arg); break;
   case A_WIPE: S.relic[RL_WIPE]--; S.wiped = 1; cursor = 0; break;
   case A_RELIC: take_relic(it->arg); break;
   case A_NEW: S.phase = P_LICENCE; S.floor = 1; cursor = 0; say("", ""); break;
   case A_ABANDON:
      if (!confirm_abandon) { confirm_abandon = 1; return; }
      confirm_abandon = 0;
      S.phase = P_LICENCE;
      S.floor = 1;
      cursor = 0;
      say("RUN ABANDONED.", "");
      break;
   }
   save();
}

/* the buttons the game gets while driving */
static uint16_t play_pad(uint16_t pad)
{
   int c;

   if (!cursed()) return pad;
   c = S.offer[S.pick].curses;
   if (c & (1 << C_CROSSED)) {
      uint16_t both = pad & (PAD_LEFT | PAD_RIGHT);
      if (both == PAD_LEFT || both == PAD_RIGHT)
         pad ^= PAD_LEFT | PAD_RIGHT;
   }
   if ((c & (1 << C_TWITCH)) && kick_left)
      pad = (pad & ~(PAD_LEFT | PAD_RIGHT)) | (kick_dir < 0 ? PAD_LEFT : PAD_RIGHT);
   if ((c & (1 << C_MISFIRE)) && misfiring())
      pad &= ~PAD_ACTION;
   return pad;
}

uint8_t rogue_stick(int stick, uint8_t value)
{
   int c;

   if (menu || !cursed()) return value;
   c = S.offer[S.pick].curses;
   if (stick == ROGUE_STICK_STEER) {
      if (c & (1 << C_CROSSED)) value = 255 - value;
      if ((c & (1 << C_TWITCH)) && kick_left) value = kick_dir < 0 ? 0 : 255;
   } else if (stick == ROGUE_STICK_PEDAL) {
      if ((c & (1 << C_MISFIRE)) && misfiring()) value = 128;
   }
   return value;
}

uint16_t rogue_input(uint8_t *ram, uint16_t pad)
{
   uint16_t pressed = pad & ~last_pad;
   item_t items[6];
   int n;

   RAM = ram;
   last_pad = pad;
   frames++;
   if (!RAM) return pad;
   watch();

   if (wait_release) {          /* do not leak menu presses into the game */
      if (pad) return 0;
      wait_release = 0;
   }
   if ((pad & PAD_SELECT) && (pressed & PAD_UP)) {
      menu = !menu;
      confirm_abandon = 0;
      cursor = 0;
      lock_frames = 0;
      if (!menu) wait_release = 1;
      return 0;
   }
   if (!menu) return play_pad(pad);
   if (lock_frames) {
      lock_frames--;
      return 0;
   }

   if (pressed & PAD_B) {
      menu = 0;
      confirm_abandon = 0;
      wait_release = 1;
      return 0;
   }
   if (S.phase == P_CALIBRATE) {
      uint32_t step = 1;
      int i, d;
      if ((pressed & PAD_START) && have_auto()) {
         S.manual = !S.manual;
         save();
      }
      for (i = 0; i < digit; i++) step *= 10;
      d = (typed / step) % 10;
      if ((pressed & PAD_LEFT) && digit < 8) digit++;
      if ((pressed & PAD_RIGHT) && digit > 0) digit--;
      if (pressed & PAD_UP) typed = d == 9 ? typed - 9 * step : typed + step;
      if (pressed & PAD_DOWN) typed = d == 0 ? typed + 9 * step : typed - step;
      if (pressed & PAD_A) {
         if (!in_gt_mode())
            say("OPEN GT (SIMULATION) MODE FIRST.", "");
         else {
            calibrate();
            if (S.phase != P_CALIBRATE) save();
         }
      }
      return 0;
   }
   n = build_items(items);
   if (!n) return 0;
   if (cursor >= n) cursor = n - 1;
   if (pressed & PAD_UP) { cursor = (cursor + n - 1) % n; confirm_abandon = 0; }
   if (pressed & PAD_DOWN) { cursor = (cursor + 1) % n; confirm_abandon = 0; }
   if (pressed & PAD_A) activate(&items[cursor]);
   return 0;
}

/* ---------------- drawing (320x240 layout, scaled to the picture) ---------------- */
static const uint8_t FONT[64][5] = { /* 5x7, ASCII 32..95, bit 0 on top */
   {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
   {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
   {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
   {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
   {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
   {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
   {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
   {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
   {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
   {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
   {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
   {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
   {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
   {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
   {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
   {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
};

static unsigned vw, vh;
static int deep;

/* colours are 0xRRGGBB; blend mixes half and half */
static void rect(int x, int y, int w, int h, uint32_t rgb, int blend)
{
   int x0 = x * (int)vw / 320, x1 = (x + w) * (int)vw / 320;
   int y0 = y * (int)vh / 240, y1 = (y + h) * (int)vh / 240;
   uint16_t c16 = ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
   int i, j;

   if (x1 <= x0) x1 = x0 + 1;
   if (y1 <= y0) y1 = y0 + 1;
   if (x0 < 0) x0 = 0;
   if (y0 < 0) y0 = 0;
   if (x1 > (int)vw) x1 = vw;
   if (y1 > (int)vh) y1 = vh;
   for (j = y0; j < y1; j++) {
      if (deep) {
         uint32_t *p = (uint32_t *)out_buf + j * vw;
         for (i = x0; i < x1; i++)
            p[i] = blend ? ((p[i] >> 1) & 0x7F7F7F) + ((rgb >> 1) & 0x7F7F7F) : rgb;
      } else {
         uint16_t *p = (uint16_t *)out_buf + j * vw;
         for (i = x0; i < x1; i++)
            p[i] = blend ? ((p[i] & 0xF7DE) >> 1) + ((c16 & 0xF7DE) >> 1) : c16;
      }
   }
}

static void text(int x, int y, uint32_t rgb, const char *fmt, ...)
{
   char line[80], *s;
   va_list ap;
   va_start(ap, fmt);
   vsnprintf(line, sizeof(line), fmt, ap);
   va_end(ap);
   for (s = line; *s && x < 315; s++, x += 6) {
      int c = *s, i, j;
      if (c >= 'a' && c <= 'z') c -= 32;
      if (c < 32 || c > 95) c = '?';
      for (i = 0; i < 5; i++)
         for (j = 0; j < 7; j++)
            if (FONT[c - 32][i] & (1 << j)) rect(x + i, y + j, 1, 1, rgb, 0);
   }
}

#define WHITE  0xFFFFFF
#define YELLOW 0xFFD23F
#define RED    0xFF8A7A
#define GREY   0xA8B0C0

static void draw_curses(void)
{
   int c = S.offer[S.pick].curses;
   if (c & (1 << C_MIRROR)) rect(90, 0, 140, 48, 0, 0);
   if (c & (1 << C_DASH))   rect(0, 182, 320, 58, 0, 0);
   if (c & (1 << C_TUNNEL)) { rect(0, 0, 58, 240, 0, 0); rect(262, 0, 58, 240, 0, 0); }
   if (c & (1 << C_FOG))    rect(0, 77, 320, 43, 0xC8C8C8, 1);
   if (c & (1 << C_ROOF))   rect(0, 0, 320, 72, 0, 0);
   if ((c & (1 << C_BLINK)) && blinking()) rect(0, 0, 320, 240, 0, 0);
}

static void draw_banner(void)
{
   int c = S.offer[S.pick].curses, i, n = 0, y = 31;
   for (i = 0; i < C_COUNT; i++) n += (c >> i) & 1;
   rect(58, 16, 204, 17 + 10 * n, 0, 0);
   text(115, 20, RED, "CURSES ARE LIVE");
   for (i = 0; i < C_COUNT; i++)
      if (c & (1 << i)) {
         text(64, y, WHITE, "%s", CURSES[i].name);
         y += 10;
      }
}

static void draw_offer(const offer_t *o, int y)
{
   const event_t *e = &EVENTS[tier()][o->event];
   int i;
   text(10, y, YELLOW, "%s", e->name);
   text(10, y + 10, WHITE, "ONE RACE: %s", e->tracks[o->track]);
   text(10, y + 20, WHITE, "CAR: %s", e->need);
   text(10, y + 30, WHITE, "WIN BONUS: %u  (GAME PAYS %u)", (unsigned)o->bonus, (unsigned)e->pay[0]);
   y += 40;
   for (i = 0; i < C_COUNT; i++)
      if (o->curses & (1 << i)) {
         text(10, y, RED, "%s: %s", CURSES[i].name, CURSES[i].text);
         y += 10;
      }
}

static void draw_menu(void)
{
   item_t items[6];
   int n, i, y;

   rect(0, 0, 320, 240, 0x000000, 1);
   rect(0, 0, 320, 240, 0x0B0D12, 1);
   text(10, 6, YELLOW, "GT1 ROGUELIKE");
   if (auto_on()) text(214, 6, GREY, "SEES: %s", SCREENS[screen]);
   if (S.phase >= P_DRAFT && S.phase <= P_RELIC)
      text(10, 18, WHITE, "FLOOR %d/%d%s  LIVES %d  CR %u", (int)S.floor, floors(),
           boss() ? " (BOSS)" : "", (int)S.lives,
           (unsigned)(in_gt_mode() ? wallet() : menu_wallet));
   text(10, 30, GREY, "%s", note[0]);
   text(10, 40, GREY, "%s", note[1]);

   if (S.phase == P_CALIBRATE) {
      char num[12];
      snprintf(num, sizeof(num), "%09u", (unsigned)typed);
      text(10, 60, WHITE, "IN GT MODE, ENTER YOUR CREDITS:");
      rect(10 + (8 - digit) * 12, 76, 10, 14, YELLOW, 0);
      for (i = 0; i < 9; i++) {
         char one[2] = { num[i], 0 };
         text(12 + i * 12, 80, i == 8 - digit ? 0 : WHITE, "%s", one);
      }
      text(10, 104, GREY, "LEFT/RIGHT: DIGIT   UP/DOWN: CHANGE");
      text(10, 116, GREY, "A: FIND MY WALLET   B: CLOSE");
      if (have_auto())
         text(10, 140, GREY, "AUTO RACE START: %s   (START: SWITCH)", S.manual ? "OFF" : "ON");
      else {
         text(10, 140, RED, "NO AUTO RACE START ON THIS DISC.");
         text(10, 154, GREY, "PROGRAMS: %.40s", disc_files);
         if (strlen(disc_files) > 40) text(10, 164, GREY, "%.50s", disc_files + 40);
      }
      return;
   }

   n = build_items(items);
   if (cursor >= n) cursor = n ? n - 1 : 0;
   for (i = 0, y = 56; i < n; i++, y += 12) {
      if (i == cursor) rect(6, y - 2, 308, 11, YELLOW, 0);
      text(10, y, i == cursor ? 0 : WHITE, "%s", items[i].label);
   }
   y += 8;
   if (S.phase == P_DRAFT && cursor < 3) draw_offer(&S.offer[cursor], y);
   else if (S.phase == P_BRIEFING || S.phase == P_RACING) draw_offer(&S.offer[S.pick], y);
   else if (S.phase == P_RELIC && cursor < 3) text(10, y, WHITE, "%s", RELICS[S.relic_offer[cursor]].text);
   else if (S.phase == P_OVER || S.phase == P_VICTORY) {
      text(10, y, WHITE, "BEST FLOOR: %d", (int)S.best);
      text(10, y + 10, WHITE, "LOAD YOUR CLEAN SAVESTATE TO START AGAIN.");
   }
   if (S.phase == P_BRIEFING && auto_on())
      text(10, 206, YELLOW, "YOUR NEXT DRIVE COUNTS: NO QUALIFY OR TEST.");
   if (S.relic[RL_SPONSOR] || S.relic[RL_TOW] || S.relic[RL_WIPE] || S.relic[RL_REROLL])
      text(10, 218, GREY, "SPONSOR %d  TOW %d  VISOR %d  SCOUT %d", (int)S.relic[RL_SPONSOR],
           (int)S.relic[RL_TOW], (int)S.relic[RL_WIPE], (int)S.relic[RL_REROLL]);
   text(10, 229, GREY, "UP/DOWN: MOVE  A: SELECT  B: CLOSE%s%s%s",
        S.relic[RL_INSURANCE] ? "  INS" : "", S.relic[RL_BANK] ? "  SAV" : "",
        S.relic[RL_WAIVER] ? "  FEE" : "");
}

const void *rogue_video(const void *frame, const void *buf, unsigned w, unsigned h,
                        size_t pitch, int xrgb8888, size_t *out_pitch)
{
   int racing = cursed() && !S.wiped;
   int hud = S.phase >= P_BRIEFING && S.phase <= P_RACING;
   int banner = cursed() && auto_on() && race_frames < GRACE;
   int strip = hud && auto_on() && screen == SCR_MENU;
   int over = S.phase == P_OVER;
   int hint = frames < 600;      /* first ten seconds */
   size_t bpp = xrgb8888 ? 4 : 2, need = (size_t)w * h * bpp;
   unsigned y;

   *out_pitch = pitch;
   if (!buf || !w || !h || !(menu || hud || over || hint)) {
      if (overlay_was_on && buf) {   /* repaint once so the overlay goes away */
         overlay_was_on = 0;
         return buf;
      }
      return frame;
   }
   if (need > out_size) {
      uint8_t *p = realloc(out_buf, need);
      if (!p) return frame;
      out_buf = p;
      out_size = need;
   }
   for (y = 0; y < h; y++)
      memcpy(out_buf + y * w * bpp, (const uint8_t *)buf + y * pitch, w * bpp);
   vw = w;
   vh = h;
   deep = xrgb8888;

   if (racing) draw_curses();
   if (menu)
      draw_menu();
   else {
      if (hud) {
         rect(2, 2, 74, 11, 0, 0);
         text(4, 4, YELLOW, "F%d/%d L%d", (int)S.floor, floors(), (int)S.lives);
      }
      if (banner) draw_banner();
      if (strip) {
         rect(0, 228, 320, 12, 0, 0);
         if (S.phase == P_RACING)
            text(4, 230, YELLOW, "WAITING FOR PRIZE MONEY...");
         else
            text(4, 230, YELLOW, "NEXT: %s - %s", EVENTS[tier()][S.offer[S.pick].event].name,
                 EVENTS[tier()][S.offer[S.pick].event].tracks[S.offer[S.pick].track]);
      }
      if (over) text(136, 116, RED, "RUN OVER");
      if (hint && !strip) text(70, 226, YELLOW, "SELECT + UP: ROGUELIKE MENU");
   }
   overlay_was_on = 1;
   *out_pitch = w * bpp;
   return out_buf;
}
