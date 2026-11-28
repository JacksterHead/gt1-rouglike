/* GT1 roguelike layer for the PCSX ReARMed libretro core.
 * Menu: hold SELECT and press D-pad UP.  SPDX-License-Identifier: GPL-2.0-or-later */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rogue.h"

#define MAX_MONEY 999999999u
#define SAVE_MAGIC 0x31524754u /* "TGR1" */

/* libretro joypad bits */
#define PAD_B      (1 << 0)
#define PAD_SELECT (1 << 2)
#define PAD_UP     (1 << 4)
#define PAD_DOWN   (1 << 5)
#define PAD_LEFT   (1 << 6)
#define PAD_RIGHT  (1 << 7)
#define PAD_A      (1 << 8)

/* wallet addresses from published US cheat codes; other discs are searched */
static const uint32_t KNOWN[] = { 0x09B864, 0x09B8F4 };

/* ---------------- game data ---------------- */
typedef struct { const char *name, *need; int open; const char *tracks[6]; } event_t;

static const event_t EV1[] = {
   { "SUNDAY CUP", "ANY CAR", 1, { "AUTUMN RING MINI", "HIGH SPEED RING", "GRAND VALLEY EAST" } },
   { "FF CHALLENGE", "FRONT-WHEEL DRIVE", 0, { "DEEP FOREST (REV)", "GRAND VALLEY EAST", "SS ROUTE 11" } },
   { "FR CHALLENGE", "FRONT ENGINE, REAR DRIVE", 0, { "GRAND VALLEY EAST (REV)", "DEEP FOREST", "GRAND VALLEY (REV)" } },
   { "4WD CHALLENGE", "FOUR-WHEEL DRIVE", 0, { "TRIAL MOUNTAIN (REV)", "GRAND VALLEY", "SS ROUTE 5 (REV)" } },
   { "LIGHTWEIGHT BATTLE", "LIGHTWEIGHT CAR", 0, { "AUTUMN RING MINI (REV)", "CLUBMAN STAGE R5", "DEEP FOREST (REV)" } },
};
static const event_t EV2[] = {
   { "CLUBMAN CUP", "ANY CAR", 1, { "AUTUMN RING", "CLUBMAN STAGE R5", "TRIAL MOUNTAIN" } },
   { "GRAN TURISMO CUP", "ANY CAR", 1, { "GRAND VALLEY", "DEEP FOREST", "SS ROUTE 5", "TRIAL MOUNTAIN" } },
   { "MEGASPEED CUP", "ANY CAR", 1, { "HIGH SPEED RING", "TEST COURSE", "HIGH SPEED RING (REV)" } },
   { "US-JAPAN", "AMERICAN OR JAPANESE", 0, { "TRIAL MOUNTAIN (REV)", "SS ROUTE 5", "HIGH SPEED RING" } },
   { "UK-JAPAN", "BRITISH OR JAPANESE", 0, { "TRIAL MOUNTAIN (REV)", "SS ROUTE 5", "HIGH SPEED RING" } },
   { "UK-US", "BRITISH OR AMERICAN", 0, { "TRIAL MOUNTAIN (REV)", "SS ROUTE 5", "HIGH SPEED RING" } },
   { "NORMAL CAR SPEED", "UNTUNED CAR", 0, { "AUTUMN RING MINI (REV)", "GRAND VALLEY EAST (REV)", "SS ROUTE 11 (REV)" } },
};
static const event_t EV3[] = {
   { "GT WORLD CUP", "ANY CAR", 1, { "HIGH SPEED RING", "TRIAL MOUNTAIN", "GRAND VALLEY", "SS ROUTE 5", "DEEP FOREST", "SS ROUTE 11" } },
   { "HARD-TUNED CONTEST", "NO RACE-MOD/SPECIAL CARS", 0, { "HIGH SPEED RING (REV)", "GRAND VALLEY (REV)", "AUTUMN RING (REV)" } },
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
static const char *const MAKERS[6] = { "TOYOTA", "NISSAN", "HONDA", "MAZDA", "MITSUBISHI", "SUBARU" };

enum { C_MIRROR, C_DASH, C_TUNNEL, C_FOG, C_ROOF, C_CHASE, C_BUMPER, C_HANDB, C_NOPARTS, C_FEE, C_COUNT };
#define SCREEN_CURSES 0x1F
static const struct { const char *name, *text; int mult10; } CURSES[C_COUNT] = {
   { "SMASHED MIRROR", "TOP CENTRE BLACKED OUT", 12 },
   { "DEAD DASHBOARD", "BOTTOM BLACKED OUT", 15 },
   { "TUNNEL VISION", "SIDES BLACKED OUT", 16 },
   { "FOG BANK", "HAZE ON THE HORIZON", 18 },
   { "LOW ROOF", "TOP 30% BLACKED OUT", 17 },
   { "TV CONTRACT", "(HONOUR) CHASE CAMERA", 11 },
   { "HELMET CAM", "(HONOUR) IN-CAR CAMERA", 12 },
   { "CUT CABLE", "(HONOUR) NO HANDBRAKE", 11 },
   { "PARTS STRIKE", "(HONOUR) BUY NO PARTS", 14 },
   { "ENTRY FEE", "PAY 1000 X TIER TO START", 15 },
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
      if (o->event < 0 || o->event >= EVENT_COUNT[tier] || o->track < -1 || o->track > 5) return 0;
      if (o->track >= 0 && !EVENTS[tier][o->event].tracks[o->track]) return 0;
   }
   return 1;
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
   candidates = NULL;
   out_buf = NULL;
   out_size = 0;
   candidate_count = menu = 0;
   RAM = NULL;
}

int rogue_menu_open(void) { return menu; }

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
      int final = S.floor == floors();
      for (i = 0; i < 3; i++)
         make_offer(&S.offer[i], BOSS_EVENT[t], -1,
                    final ? (1 << curse[i * 2]) | (1 << curse[i * 2 + 1]) : 1 << curse[i]);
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
   int maker;
   memset(S.relic, 0, sizeof(S.relic));
   S.floor = 1;
   S.lives = DRIVERS[d].lives;
   maker = rnd(6);
   set_wallet(DRIVERS[d].money);
   to_draft();
   set_note(0, "%s. FIRST CAR: A USED %s", DRIVERS[d].name, MAKERS[maker]);
   set_note(1, "(ANY USED CAR IF YOU CANNOT AFFORD ONE).");
}

static void start_race(void)
{
   S.phase = P_RACING;
   cursor = 0;
   menu = 0;
   wait_release = 1;
   say("REPORT WHEN BACK IN THE GAME MENU.", "");
   if ((S.offer[S.pick].curses & (1 << C_FEE)) && !S.relic[RL_WAIVER]) {
      pay(1000 * (tier() + 1));
      set_note(1, "ENTRY FEE PAID: %d.", 1000 * (tier() + 1));
   }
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

static void result(int place)
{
   offer_t o = S.offer[S.pick];

   if (S.floor > S.best) S.best = S.floor;
   S.wiped = 0;
   cursor = 0;
   if (place == 1) {
      uint32_t bonus = (uint32_t)((uint64_t)o.bonus * (4 + S.relic[RL_SPONSOR]) / 4);
      add_money(bonus);
      interest();
      if (S.floor == floors()) {
         S.phase = P_VICTORY;
         set_note(0, "RUN COMPLETE WITH %u CREDITS.", (unsigned)wallet());
         set_note(1, "");
      } else {
         offer_relics();
         set_note(0, "WIN BONUS +%u. TAKE ONE RELIC.", (unsigned)bonus);
         set_note(1, "");
      }
   } else if (place == 2 && !boss()) {
      interest();
      S.floor++;
      to_draft();
      say("PODIUM. YOU SURVIVE, BUT NO BONUS", "AND NO RELIC.");
   } else {
      uint32_t bill = wallet() / (S.relic[RL_INSURANCE] ? 10 : 5);
      int towed = S.relic[RL_TOW] > 0;
      pay(bill);
      if (towed) S.relic[RL_TOW]--;
      else S.lives--;
      if (S.lives <= 0) {
         set_wallet(0);
         S.phase = P_OVER;
         set_note(0, "OUT OF LIVES ON FLOOR %d.", (int)S.floor);
         set_note(1, "WALLET WIPED.");
      } else {
         to_draft();
         set_note(0, "FAILED. REPAIR BILL %u.", (unsigned)bill);
         set_note(1, "%s", towed ? "TOW TRUCK SAVED YOUR LIFE." : "YOU LOST A LIFE.");
      }
   }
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
enum { A_NONE, A_PLAN, A_RESEARCH, A_DRIVER, A_OFFER, A_REROLL, A_LOCK, A_RESULT, A_WIPE, A_RELIC, A_NEW, A_ABANDON };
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
   switch (S.phase) {
   case P_LICENCE:
      add_item(it, &n, A_PLAN, 0, "LICENCE B: 6 FLOORS");
      add_item(it, &n, A_PLAN, 1, "B + A: 8 FLOORS");
      add_item(it, &n, A_PLAN, 2, "B + A + INT-A: 10 FLOORS");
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
      add_item(it, &n, A_LOCK, 0, "LOCK IN (CURSES GO LIVE)");
      break;
   case P_RACING:
      add_item(it, &n, A_RESULT, 1, "I FINISHED 1ST");
      add_item(it, &n, A_RESULT, 2, boss() ? "2ND OR 3RD (A LOSS HERE)" : "2ND OR 3RD");
      add_item(it, &n, A_RESULT, 4, "4TH OR WORSE, OR I QUIT");
      if (S.relic[RL_WIPE] && !S.wiped && (S.offer[S.pick].curses & SCREEN_CURSES))
         add_item(it, &n, A_WIPE, 0, "USE VISOR TEAR-OFF");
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

static void activate(const item_t *it)
{
   if (it->action != A_ABANDON) confirm_abandon = 0;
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
      say("SET UP THIS RACE IN THE GAME,", "THEN LOCK IN. B CLOSES THIS MENU.");
      break;
   case A_REROLL: S.relic[RL_REROLL]--; make_offers(); cursor = 0; break;
   case A_LOCK: start_race(); break;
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

uint16_t rogue_input(uint8_t *ram, uint16_t pad)
{
   uint16_t pressed = pad & ~last_pad;
   item_t items[6];
   int n;

   RAM = ram;
   last_pad = pad;
   frames++;
   if (!RAM) return pad;

   if (wait_release) {          /* do not leak menu presses into the game */
      if (pad) return 0;
      wait_release = 0;
   }
   if ((pad & PAD_SELECT) && (pressed & PAD_UP)) {
      menu = !menu;
      confirm_abandon = 0;
      cursor = 0;
      if (!menu) wait_release = 1;
      return 0;
   }
   if (!menu) return pad;

   if (pressed & PAD_B) {
      menu = 0;
      confirm_abandon = 0;
      wait_release = 1;
      return 0;
   }
   if (S.phase == P_CALIBRATE) {
      uint32_t step = 1;
      int i, d;
      for (i = 0; i < digit; i++) step *= 10;
      d = (typed / step) % 10;
      if ((pressed & PAD_LEFT) && digit < 8) digit++;
      if ((pressed & PAD_RIGHT) && digit > 0) digit--;
      if (pressed & PAD_UP) typed = d == 9 ? typed - 9 * step : typed + step;
      if (pressed & PAD_DOWN) typed = d == 0 ? typed + 9 * step : typed - step;
      if (pressed & PAD_A) {
         calibrate();
         if (S.phase != P_CALIBRATE) save();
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
}

static void draw_offer(const offer_t *o, int y)
{
   const event_t *e = &EVENTS[tier()][o->event];
   int i;
   text(10, y, YELLOW, "%s", e->name);
   text(10, y + 10, WHITE, "TRACK: %s", o->track < 0 ? "FULL CHAMPIONSHIP" : e->tracks[o->track]);
   text(10, y + 20, WHITE, "CAR: %s", e->need);
   text(10, y + 30, WHITE, "WIN BONUS: %u", (unsigned)o->bonus);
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
   if (S.phase >= P_DRAFT && S.phase <= P_RELIC)
      text(10, 18, WHITE, "FLOOR %d/%d%s  LIVES %d  CR %u", (int)S.floor, floors(),
           boss() ? " (BOSS)" : "", (int)S.lives, (unsigned)wallet());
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
   int racing = S.phase == P_RACING && !S.wiped;
   int hud = S.phase >= P_BRIEFING && S.phase <= P_RACING;
   int over = S.phase == P_OVER;
   int hint = frames < 600;      /* first ten seconds */
   size_t bpp = xrgb8888 ? 4 : 2, need = (size_t)w * h * bpp;
   unsigned y;

   *out_pitch = pitch;
   if (!buf || !w || !h || !(menu || racing || hud || over || hint)) {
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
      if (over) text(136, 116, RED, "RUN OVER");
      if (hint) text(70, 226, YELLOW, "SELECT + UP: ROGUELIKE MENU");
   }
   overlay_was_on = 1;
   *out_pitch = w * bpp;
   return out_buf;
}
