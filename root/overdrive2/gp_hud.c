/* What lies over the picture during a race (gp.h). Everything has its place, and none of it stands on the road between our
 * car and the next bend: the cassette deck upper left, a string of bulbs over the sky, lap, clock and plan upper right, the
 * place lower left, speed and overdrive lower right. What comes from behind is said at the lower edge, for that is where it
 * comes from. Large words, lap times and the hints of the first races come over the sky and go, one at a time.
 *
 * All of this runs in the parent when it fills the frame. What moves counts beats (g_beats), not pictures. */
#include "../crt/string.h"
#include "gp.h"
#include "gp_page.h"
#include "panel.h"
#include "plat.h"

/* A place of the world on the picture; 0: behind the eye. */
static int seen(struct Frame* f, int* p, int* x, int* y){
  struct Camera* c = &f->scene.cam;
  int d[3];
  d[0] = (p[0] - c->x) >> 8;
  d[1] = (p[1] - c->y) >> 8;
  d[2] = (p[2] - c->z) >> 8;
  int deep = 0, right = 0, up = 0;
  for (int k = 0; k < 3; ++k){
    if (fx_abs(d[k]) > 256 * 400) return 0;
    deep += d[k] * c->ahead[k] >> 14;
    right += d[k] * c->right[k] >> 14;
    up += d[k] * c->up[k] >> 14;
  }
  if (deep < 256) return 0;
  *x = VIEW_W / 2 + right * c->focal / deep;
  *y = VIEW_H / 2 - up * c->focal / deep;
  return deep;
}

/* The names of the two before us, small, over their cars. The farther one is left out where it would cross the nearer. */
static void names(struct Frame* f){
  int was_x = -400, was_y = 0;
  for (int i = g_racers[0].place - 2; i >= 0 && i >= g_racers[0].place - 3; --i){
    struct Racer* r = g_order[i];
    struct Driver* w = &g_drivers[r->who];
    int gap = gp_ahead(g_racers, r);
    int p[3], x, y;
    if (gap < M(6) || gap > M(75) || r->car->fall) continue;
    /* Over its roof, whichever way that looks: on a ceiling too. */
    for (int k = 0; k < 3; ++k) p[k] = (&r->car->lie.x)[k] + BYDIR(CM(240), r->car->lie.up[k]);
    if (!seen(f, p, &x, &y)) continue;
    int half = ink_width(ICON_NOTE, w->name) / 2;
    if (x < half + 4 || x > VIEW_W - half - 4 || y < 34 || y > 190) continue;
    if (fx_abs(x - was_x) < half + 24 && fx_abs(y - was_y) < 12) continue;
    was_x = x;
    was_y = y;
    int ink = (w->ink >> 1 & 0x777) + 0x777;       /* pale enough for a dark road */
    ink_text(f, ICON_NOTE, x - half, y - 12, w->name, ink, gap > M(55) ? (gap - M(55)) / M(2) : 0);
    hud_tinted(f, ICON_SIGN_DOWN, x - 3, y - 4, ink, gap > M(55) ? (gap - M(55)) / M(2) : 0);
  }
}

/* ---- Upper left ---- */

static char* item_names[ITEMS] = {"", "NITRO", "FLARE", "OIL CAN", "ROADWORKS", "TOW ROPE", "HORN", "BLACKOUT", "GHOST LAMP", "NIGHT BUS"};

/* The deck: both reels turn while a tape is in it, fast while it rattles and pictures of everything it could be run past.
 * Beside it waits the next one. An empty bay stays dark and small signs of life are left out: there is nothing to play. */
static void deck(struct Frame* f, struct Racer* r){
  static int had, had_at, rattled;
  if (g_prix.alone && !r->item) return;
  if (r->item != had || (rattled && !r->rattles)){
    had = r->item;
    had_at = g_beats;
  }
  rattled = r->rattles;
  int since = g_beats - had_at, full = r->item != 0;
  int jump = r->rattles ? (g_beats >> 1 & 1) : full && since < 6 ? 6 - since : 0;
  int x = 6, y = 6 + jump, turn = r->rattles ? g_beats : g_beats >> 3;
  hud_icon(f, full ? ICON_DECK_FULL : ICON_DECK_EMPTY, x, y, 0);
  for (int k = 0; k < 2; ++k) hud_icon(f, full ? ICON_REEL_0 + (turn & 3) : ICON_REEL_STILL, x + 3 + k * 43, y + 9, 0);
  if (full){
    int what = r->rattles ? 1 + (g_beats / 4 * 5) % 9 : r->item;
    hud_icon(f, ICON_ITEM_NITRO + what - 1, x + 19, y + 5 + (r->drags ? 2 : 0), 0);
    if (!r->rattles){
      if (r->many > 1){
        char text[4];
        text[0] = 'X';
        text[1] = (char)('0' + r->many);
        text[2] = 0;
        ink_text(f, ICON_NOTE, x + 41, y + 23, text, INK_GOLD, 0);
      }
      hud_icon(f, g_beats >> 4 & 1 ? ICON_KEY_F_DOWN : ICON_KEY_F, x - 2, y + 29, 0);
      if (since < 100) ink_text(f, ICON_NOTE, x + 15, y + 36 - jump, item_names[r->item], since < 14 && since & 4 ? INK_WHITE : INK_GOLD, 0);
    }
  }
  if (r->spare){
    hud_icon(f, ICON_POCKET, x + 64, 8, 0);
    hud_icon(f, ICON_LITTLE_NITRO + r->spare - 1, x + 68, 11, 0);
  }
}

/* Ten bulbs on a wire over the sky: one more for each that has been driven through. What a blow shakes off falls. */
#define WIRE_X 97
#define FALLS 40
#define ROPE_SAYS 60                 /* beats for which it says what a lamp more or less does */
static void bulbs(struct Frame* f, struct Racer* r){
  static short x[10] = {7, 19, 32, 44, 57, 69, 81, 94, 106, 119};
  static short y[10] = {4, 7, 9, 10, 10, 10, 10, 9, 7, 5};
  static int had, more_at, less_at, lost;
  if (r->bulbs > had) more_at = g_beats;
  else if (r->bulbs < had){
    less_at = g_beats;
    lost = had;
  }
  had = r->bulbs;
  hud_icon(f, ICON_WIRE, WIRE_X, 1, 0);
  if (g_prix.time > 60 && !g_prix.calls){
    if (g_beats - less_at >= 0 && g_beats - less_at < ROPE_SAYS && less_at) ink_middle(f, ICON_NOTE, 160, 23, "SLOWER", INK_BAD);
    else if (g_beats - more_at >= 0 && g_beats - more_at < ROPE_SAYS && more_at && !g_prix_save.races) ink_middle(f, ICON_NOTE, 160, 23, "FASTER", INK_GOOD);
  }
  for (int i = 0; i < BULBS_MOST; ++i){
    int at_x = WIRE_X + x[i] - 4, at_y = y[i];
    if (i < r->bulbs){
      int since = g_beats - more_at, fresh = i == r->bulbs - 1 && since < 18;
      if (fresh && since & 4) hud_tinted(f, ICON_BULB_0 + i % 5, at_x, at_y + 1, FLAT_FULL | 0xFFF, 0);
      else hud_icon(f, ICON_BULB_0 + i % 5, at_x, at_y + (fresh ? 1 : 0), 0);
      continue;
    }
    int since = g_beats - less_at;
    if (i < lost && since >= 0 && since < FALLS) hud_icon(f, ICON_BULB_0 + i % 5, at_x + (i % 3 - 1) * since / 3, at_y + since * since / 9, since > 28 ? since - 28 : 0);
  }
}

/* ---- Upper right ---- */

/* The plan is painted once a track: a dark road, a bright line on it, the start across it. */
static void paint_plan(void){
  int half = PLAN_SIDE / 2, x, y;
  fill_words((unsigned*)g_plan, 0xF000F000, PLAN_SIDE * PLAN_SIDE / 2);
  for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < g_lap.steps; ++i){
    struct Sample* p = &g_region.samples[g_steps[i].sample];
    lap_plan(p->x * 256, p->y * 256, &x, &y);
    x = fx_clamp(x + half, 2, PLAN_SIDE - 4);
    y = fx_clamp(y + half, 2, PLAN_SIDE - 4);
    unsigned short* at = g_plan + y * PLAN_SIDE + x;
    if (pass) at[0] = at[1] = at[PLAN_SIDE] = at[PLAN_SIDE + 1] = 0xFEE;
    else for (int k = -1; k <= 2; ++k) at[k - PLAN_SIDE] = at[k] = at[k + PLAN_SIDE] = at[k + 2 * PLAN_SIDE] = 0x422;
  }
  struct Sample* p = &g_region.samples[lap_step(0)->sample];
  lap_plan(p->x * 256, p->y * 256, &x, &y);
  unsigned short* at = g_plan + fx_clamp(y + half, 2, PLAN_SIDE - 4) * PLAN_SIDE + fx_clamp(x + half, 2, PLAN_SIDE - 4);
  for (int k = -1; k <= 2; ++k) at[k] = at[k + PLAN_SIDE] = 0x35F;
}

#define PLAN_X 260
#define PLAN_Y 36
/* The plan, painted when another track is open, with everybody on it by place, the first over the others and we over all. */
static void plan(struct Frame* f){
  static int painted = NONE, steps;
  int x, y, half = PLAN_SIDE / 2;
  if (painted != g_lap.track || steps != g_lap.steps){
    painted = g_lap.track;
    steps = g_lap.steps;
    paint_plan();
  }
  if (f->flats < FLATS_MAX){
    struct Flat* t = &f->flat[f->flats++];
    t->kind = FLAT_PLAN;
    t->what = t->colour = t->fade = 0;
    t->x = PLAN_X;
    t->y = PLAN_Y;
    t->w = t->h = PLAN_SIDE;
  }
  for (int i = g_prix.many - 1; i >= 0; --i){
    struct Racer* r = g_order[i];
    if (r == g_racers) continue;
    lap_plan(r->car->lie.x, r->car->lie.y, &x, &y);
    hud_tinted(f, ICON_SIGN_CAR, PLAN_X + half - 1 + x, PLAN_Y + half - 1 + y, g_drivers[r->who].ink, 0);
  }
  lap_plan(me.car.lie.x, me.car.lie.y, &x, &y);
  hud_tinted(f, ICON_SIGN_US, PLAN_X + half - 3 + x, PLAN_Y + half - 3 + y, g_beats >> 3 & 1 ? INK_WHITE : INK_AMBER, 0);
}

/* Lap and clock in one hand; in a tour the stages in place of the laps. */
static void clock(struct Frame* f, struct Racer* r){
  char text[16];
  int last = !g_prix.tour && r->laps + 1 >= g_prix.laps && !r->done;
  char* end = number_text(text, g_prix.tour ? g_prix.leg + 1 : fx_min(r->laps + 1, g_prix.laps));
  *end++ = '/';
  number_text(end, g_prix.tour ? g_prix.tour : g_prix.laps);
  ink_right(f, ICON_SPORT, 316, 4, text, last ? INK_AMBER : INK_WHITE);
  ink_right(f, ICON_NOTE, 312 - ink_width(ICON_SPORT, text), 9, g_prix.tour ? "STAGE" : "LAP", INK_COOL);
  time_text(text, r->done ? r->done : g_prix.time);
  ink_right(f, ICON_SPORT, 316, 18, text, INK_WHITE);
  if (g_prix.alone && r->lap_best){
    time_text(text, r->lap_best);
    ink_right(f, ICON_NOTE, 314, 96, text, INK_GOOD);
    ink_right(f, ICON_NOTE, 268, 96, "BEST", INK_COOL);
  }
}

/* ---- Below ---- */

#define PLACE_HOLDS 8                /* beats that a new place has to last before it is shown */

/* The place. A gain climbs in from below and is green for a moment, a loss drops in from above in red. In a tour the
 * last two see red all the time: at the next pump their lamps go out. */
static void place(struct Frame* f, struct Racer* r){
  static int shown, next, next_at, at, up, then;
  if (g_beats < then || g_beats - then > 120 || g_prix.time < 30){
    shown = next = r->place;
    at = -1000;
  }
  then = g_beats;
  if (r->place != next){
    next = r->place;
    next_at = g_beats;
  } else if (next != shown && g_beats - next_at >= PLACE_HOLDS){
    up = next < shown ? 1 : -1;
    shown = next;
    at = g_beats;
  }
  int since = g_beats - at, icon = ICON_TALL_1 + fx_clamp(shown, 1, 12) - 1, y = 187 + up * fx_max(0, 7 - since) * 2;
  int danger = g_prix.tour && shown > g_prix.many - 2;
  if (since < 40 && up && since & 4) hud_tinted(f, icon, 4, y, up > 0 ? 0x8F6 : 0x34F, 0);
  else if (danger && g_beats & 16) hud_tinted(f, icon, 4, y, 0x34F, 0);
  else hud_icon(f, icon, 4, y, 0);
  if (g_prix.tour && !danger && g_prix.leg + 1 < g_prix.tour){
    /* How many of us the next pump lets pass. */
    char text[16];
    char* end = number_text(text, g_prix.many - 2);
    words_text(end, " GO ON");
    ink_text(f, ICON_NOTE, 8, 173, text, INK_GOOD, 0);
  }
  if (danger){
    pane_draw(f, 4, 170, 96, 13, GLASS_ALARM, INK_BAD, 1);
    hud_tinted(f, ICON_SIGN_PUMP, 9, 170, INK_BAD, 0);
    ink_text(f, ICON_NOTE, 23, 173, "LAST TWO OUT", g_beats & 8 ? INK_WHITE : INK_BAD, 0);
  }
}

/* Speed, the overdrive that is left, and the charge of a drift in the colour of its sparks. */
static void dash(struct Frame* f){
  static short sparks[4] = {0xDBB, 0xFB5, 0x3AF, 0xE6F};
  struct Car* c = &me.car;
  int speed = fx_abs(c->v) * 216 >> 16, burns = c->rushing || g_racers[0].push_beats > 0;
  ink_number(f, ICON_SPEED, 292, 184, speed, burns && g_beats & 4 ? INK_GOLD : INK_WHITE);
  ink_text(f, ICON_NOTE, 293, 199, "KM/H", INK_COOL, 0);
  hud_tinted(f, ICON_SIGN_CHARGE, 219, 211, c->rushing ? INK_WHITE : INK_AMBER, 0);
  gauge_draw(f, 229, 212, 84, 7, c->bar >> 8, 0, c->rushing ? g_beats & 4 ? 0xFFF : 0xE6F : INK_AMBER, 12);
  if (!c->slide) return;
  int stage = car_stage(c);
  gauge_draw(f, 229, 222, 84, 6, stage < STAGES ? c->charge * 256 / g_stage[stage] : 256, 0, stage == STAGES && g_beats & 4 ? 0xFFF : sparks[fx_min(stage + 1, STAGES)], 28);
}

/* A flare is on its way to us: where it comes from, how far it still is, and near the end the key that dodges it. */
static int warning(struct Frame* f){
  int near = flare_near(g_racers), roped = !near && rope_on_us();
  if (!near && !roped) return 0;
  int metres = near >> 16, pace = metres < 25 ? 3 : metres < 60 ? 6 : 11, lit = g_beats / pace & 1;
  static int rang;
  if (lit && g_beats / pace != rang){
    rang = g_beats / pace;
    audio_effect(SFX_GP_FLARE_WARN, 230);
  }
  char text[12];
  pane_draw(f, 103, 206, 106, 22, GLASS_ALARM, lit ? INK_WHITE : INK_BAD, 1);
  hud_icon(f, ICON_LITTLE_NITRO + (roped ? ITEM_ROPE : ITEM_FLARE) - 1, 111, 209, 0);
  if (metres < WARN_NEAR){
    hud_icon(f, lit ? ICON_KEY_Q_DOWN : ICON_KEY_Q, 130, 211, 0);
    hud_icon(f, lit ? ICON_KEY_E_DOWN : ICON_KEY_E, 145, 211, 0);
    ink_text(f, ICON_SPORT, 160, 209, "JUMP", lit ? INK_WHITE : INK_BAD, 0);
  } else {
    char* end = number_text(text, metres);
    *end++ = ' ';
    *end++ = 'M';
    *end = 0;
    ink_right(f, ICON_SPORT, 184, 209, text, INK_WHITE);
    hud_tinted(f, ICON_SIGN_BEHIND, 187, 210 - (g_beats >> 2 & 3), INK_BAD, 0);
  }
  return 1;
}

/* Whoever sits on our tail is not drawn where he would hide the road: a light in his colour at the lower edge says that he is
 * there, how near, and on which side. His name stands over it if nothing else has to be said down there. */
static void tail(struct Frame* f, struct Racer* r, int alone){
  int near = gp_tailed();
  if (near < 16 || r->place >= g_prix.many) return;
  struct Racer* who = g_order[r->place];
  struct Driver* w = &g_drivers[who->who];
  int x = 160 + fx_clamp((who->side - r->side) * 11 / FIX_ONE, -48, 48), wide = 14 + near / 6;
  int ink = near > 200 && g_beats & 4 ? INK_WHITE : (w->ink >> 1 & 0x777) + 0x777;
  hud_box(f, x - wide / 2 - 1, 231, wide + 2, 5, 0x211, 0);
  hud_box(f, x - wide / 2, 232, wide, 4, ink, 0);
  if (!alone) return;
  ink_middle(f, ICON_NOTE, x, 221, w->name, ink);
}

/* Somebody's wake pulls us along. 1 if that is said. */
static int wake(struct Frame* f, struct Racer* r){
  if (r->draught < 14 || r->car->rushing) return 0;
  int full = r->draught >= 86;
  pane_draw(f, 118, 209, 84, 19, GLASS_DUSK, 0, 1);
  ink_middle(f, ICON_NOTE, 161, 211, "SLIPSTREAM", full ? INK_GOOD : INK_PALE);
  gauge_draw(f, 124, 221, 72, 4, r->draught * 256 / 90, 0, full ? 0x8F6 : INK_COOL, 0);
  return 1;
}

/* Over our car, for a little more than a second, a sentence of pictures: who, with what, whom. In red what has been done to
 * us, in green what we have done. */
static void blames(struct Frame* f){
  int ours = !g_blame[0].beats;
  struct Blame* b = &g_blame[ours];
  if (!b->beats) return;
  int us = g_racers[0].who, pale = (g_drivers[b->who == NONE ? 0 : b->who].ink >> 1 & 0x777) + 0x777;
  char* other = b->who == NONE ? b->name : g_drivers[b->who].name;
  if (!other) return;
  char some[12];
  if (b->many > 1){
    words_text(number_text(some, b->many), " CARS");
    other = some;
    pale = INK_WHITE;
  }
  if (b->who == NONE) pale = INK_WHITE;
  /* Our own oil. */
  if (!ours && b->who == us) other = "YOU", pale = INK_WHITE;
  char* first = ours ? "YOU" : other;
  char* last = ours ? other : "YOU";
  int since = BLAME_LONG - b->beats, a = ink_width(ICON_SPORT, first), z = ink_width(ICON_SPORT, last);
  int wide = a + z + 58, high = b->what ? 29 : 21, x = 160 - wide / 2, y = 84 - (b->beats < 8 ? 8 - b->beats : 0);
  if (!pane_opens(f, x, y, wide, high, ours ? GLASS_DUSK : GLASS_ALARM, ours ? INK_GOOD : since < 24 && since & 4 ? INK_WHITE : INK_BAD, 1, since)) return;
  ink_text(f, ICON_SPORT, x + 9, y + 5, first, ours ? INK_WHITE : pale, 0);
  if (b->what){
    /* The thing comes from the one and goes to the other. */
    hud_icon(f, ICON_LITTLE_NITRO + b->what - 1, x + a + 17 + fx_min(since, 12) / 2, y + 2, 0);
    ink_middle(f, ICON_NOTE, x + a + 28, y + 20, item_names[b->what], ours ? INK_GOOD : INK_PALE);
  } else hud_tinted(f, ICON_SIGN_RIGHT, x + a + 20 + fx_min(since, 12) / 2, y + 7, ours ? INK_GOOD : INK_BAD, 0);
  ink_text(f, ICON_SPORT, x + a + 47, y + 5, last, ours ? pale : INK_WHITE, 0);
}

/* What we have just let fall: for half a second it flies out of the deck and down behind the car, or away over the road. */
static void falls(struct Frame* f){
  int since = g_beats - g_let_go.at;
  if (since < 0 || since >= 30 || !g_let_go.what) return;
  int to_x = 148, to_y = g_let_go.ahead ? 104 : 196, k = since * 256 / 30;
  int x = 25 + (to_x - 25) * k / 256, y = 11 + (to_y - 11) * k / 256 - (k * (256 - k) >> 10);
  hud_icon(f, ICON_ITEM_NITRO + g_let_go.what - 1, x, y, since > 24 ? (since - 24) * 2 : 0);
}

/* In the first races a key is shown where it is good for something: each of them twice, one at a time, over the sky. What
 * somebody has shown that he knows is not said any more: a cassette played, a drift let go at its last colour. */
static void hint(struct Frame* f){
  static int used[5];
  static int was, was_at;
  static int had, many, slid, knows; /* bits: 2 the cassette, 4 the drift */
  struct Racer* r = g_racers;
  int now = 0, edge = 0;               /* beats to the end of a ramp */
  char* what = NULL;
  int key = ICON_KEY_SPACE, down = ICON_KEY_SPACE_DOWN;
  if (had && ((!r->item && !r->rattles) || (r->item == had && r->many < many) || r->drags)) knows |= 2;
  had = r->item;
  many = r->many;
  if (slid == STAGES && !r->car->slide && !r->hit) knows |= 4;
  slid = r->car->slide ? car_stage(r->car) : 0;
  if (g_prix_save.races > 2 || g_prix.phase > GP_RACE || g_prix.shown) return;
  /* An edge comes only once and at its moment, so it is said before everything else. */
  if (g_prix.phase == GP_RACE && !r->car->air && !r->branch) for (int i = 0; i < g_lyings; ++i){
    int gap = lap_wrap(g_lying[i].at - r->at);
    if (g_lying[i].kind == LIES_RAMP && gap < M(44)) edge = fx_max((gap + g_lying[i].half) / fx_max(r->car->v, SPEED(10)), 1);
  }
  if (g_prix.phase == GP_COUNT){
    if (g_prix_save.races > 1) return;
    now = 1;
    key = ICON_KEY_W;
    down = ICON_KEY_W_DOWN;
    what = g_prix.beats < 180 ? "wait for the third lamp" : "now!";
  } else if (edge){
    now = 4;
    what = edge < 20 ? "now: a trick" : "at the edge: a trick";
  } else if (r->item && !r->rattles){
    now = 2;
    key = ICON_KEY_F;
    down = ICON_KEY_F_DOWN;
    what = "play it";
  } else if (r->car->slide){
    /* Only what is true: nothing in the air or on the wrong side of the bend; and to let go is right with the last colour, or
     * when the bend ends. */
    int left = 0;
    for (int k = 4; k < 44; k += STEP_M) left += lap_step(r->at + M(k))->bend;
    left *= r->car->slide * (r->branch ? 0 : 1);
    if (!r->car->air && left > 600) now = 3, what = slid == STAGES ? "let go!" : "hold it";
    else if (!r->car->air && left >= 0 && slid) now = 3, what = "let go!";
  } else if (!r->branch && !r->car->air){
    int bend = 0, lamps = 0;
    for (int k = 20; k < 60; k += STEP_M) bend += lap_step(r->at + M(k))->bend;
    for (int i = 0; i < g_lyings; ++i){
      struct Lying* l = &g_lying[i];
      int gap = lap_wrap(l->at - r->at);
      if (l->kind == LIES_BULB && !l->gone && gap < M(80)) lamps = 1;
    }
    if (lamps && !r->bulbs && g_prix_save.races < 1){
      now = 5;
      key = down = ICON_BULB_0 + 1;
      what = "lamps: a faster car";
    } else if (fx_abs(bend) > 1500){
      now = 3;
      what = "hold it through the bend";
    }
  }
  if (was != now){
    if (was) used[was - 1] += 1;
    was = now;
    was_at = g_beats;
  }
  if (!now || used[now - 1] > 1 || (now == 2 && knows & 2) || (now == 3 && knows & 4) || g_beats - was_at > 300) return;
  int wide = icon_width(key) + 20 + ink_width(ICON_NOTE, what), x = 160 - wide / 2, y = g_prix.phase == GP_COUNT ? 72 : 36;
  if (!pane_opens(f, x, y, wide, 19, edge && edge < 20 && edge & 4 ? 0x355 : GLASS_DUSK, INK_AMBER, 1, g_beats - was_at)) return;
  /* At an edge the key goes down on the picture in the moment for it, everywhere else to and fro. */
  hud_icon(f, (edge ? edge < 20 : g_beats >> 4 & 1) ? down : key, x + 8, y + (now == 5 ? 4 : 3), 0);
  ink_text(f, ICON_NOTE, x + icon_width(key) + 13, y + 6, what, INK_WHITE, 0);
}

/* ---- Over the sky ---- */

/* The lamps of the start: three go on one after the other, then all are green and the row flies up. */
static void start_lamps(struct Frame* f){
  int lit = g_prix.phase == GP_COUNT ? g_prix.beats / COUNT_BEATS : g_prix.beats < 60 ? 4 : 0;
  if (!lit && g_prix.phase != GP_COUNT) return;
  int y = g_prix.phase == GP_COUNT ? 40 : 40 - fx_max(g_prix.beats - 24, 0) * 3;
  if (y < -30) return;
  pane_draw(f, 116, y - 4, 84, 28, GLASS_DUSK, lit > 3 ? INK_GOOD : INK_AMBER, 1);
  for (int i = 0; i < 3; ++i) hud_icon(f, lit > 3 ? ICON_START_GREEN : i < lit ? ICON_START_RED : ICON_START_DARK, 126 + i * 24, y, 0);
}

/* A large word: it comes in from the right, stands, and leaves to the left. `left`: beats that it still has, of `whole`. */
static void word(struct Frame* f, int icon, int y, int left, int whole){
  int since = whole - left, x = 160 - icon_width(icon) / 2;
  x += 256 - ease_in(since, 12);
  if (left < 10) x -= (10 - left) * (10 - left) * 4;
  hud_icon(f, icon, x, y, 0);
}

/* The time of the lap that has just been finished, and whether it was our best. 1 while it stands there. */
static int lap_time(struct Frame* f, struct Racer* r){
  static int laps, began, at = -1000, took, then;
  if (g_beats - then > 60 || g_beats < then) laps = r->laps;       /* another race */
  then = g_beats;
  if (r->laps != laps){
    took = r->laps > laps && laps >= 0 && r->laps ? g_prix.time - began : 0;
    if (took) at = g_beats;
    laps = r->laps;
    began = g_prix.time;
  }
  int since = g_beats - at;
  if (since < 0 || since > 130 || !took || r->done || g_prix.tour) return 0;
  char text[16];
  int best = took <= r->lap_best && r->laps > 1;
  if (!pane_opens(f, 116, 40, 88, best ? 28 : 18, GLASS_DUSK, best ? INK_GOOD : INK_COOL, 1, since)) return 1;
  time_text(text, took);
  ink_middle(f, ICON_SPORT, 162, 42, text, best ? INK_GOOD : INK_WHITE);
  if (best) ink_middle(f, ICON_NOTE, 161, 57, "BEST LAP", INK_GOOD);
  return 1;
}

/* Air that flies past while something pushes us: most at the beginning. */
static void rushes(struct Frame* f, struct Racer* r){
  static int began, was;
  int burns = r->car->rushing || r->push_beats > 0 || r->bus;
  if (burns && !was) began = g_beats;
  was = burns;
  if (!burns) return;
  int fresh = g_beats - began < 16;
  for (int k = 0; k < 12; ++k){
    if (k % 6 == 3 || (!fresh && k & 1)) continue;
    int far = 96 + (g_beats * 11 + k * 29) % 72, a = k * ANGLE_TURN / 12;
    hud_tinted(f, ICON_STREAK_0 + k, 142 + (fx_cos(a) * far >> 13) * 3 / 4, 100 + (fx_sin(a) * far >> 14), fresh ? FLAT_FULL | 0xFFF : FLAT_FULL | 0xEDB, 0);
  }
}

/* We have got past a pump. The two who had to stay there are seen once more: their lamps go out. */
static void through(struct Frame* f, int left, int whole){
  int since = whole - left;
  word(f, ICON_SAY_BIG_THROUGH, 24, left, whole);
  if (left < 10 || !pane_opens(f, 86, 60, 148, 36, GLASS_DUSK, INK_BAD, 1, since - 12)) return;
  for (int i = 0; i < 2; ++i){
    struct Driver* w = &g_drivers[g_prix.stays[i]];
    int out = since > 44 + i * 18, flickers = !out && since > 34 + i * 18 && since & 2;
    hud_tinted(f, ICON_SIGN_PUMP, 100, 63 + i * 16, out || flickers ? 0x544 : INK_AMBER, 0);
    if (!out && !flickers) hud_tinted(f, ICON_SIGN_DOT, 114, 66 + i * 16, INK_GOLD, 0);
    ink_text(f, ICON_SPORT, 126, 63 + i * 16, w->name, out ? 0x766 : (w->ink >> 1 & 0x777) + 0x777, 0);
  }
}

/* A large word if there is one, else the time of a lap that has just ended, else a hint. */
static void calls(struct Frame* f, struct Racer* r){
  static int call, whole;
  if (g_prix.call != call || g_prix.calls > whole){
    call = g_prix.call;
    whole = g_prix.calls;
  }
  if (!g_prix.calls){
    whole = 0;
    if (!lap_time(f, r)) hint(f);
    return;
  }
  int left = g_prix.calls;
  if (call == CALL_LAST) word(f, ICON_SAY_BIG_LAST, 20, left, whole);
  else if (call == CALL_GO) word(f, ICON_SAY_BIG_GO, 62, left, whole);
  else if (call == CALL_OUT) through(f, left, whole);
  else if (call == CALL_WRONG){
    if (g_beats >> 3 & 1) hud_icon(f, ICON_SAY_BIG_WRONG, 160 - icon_width(ICON_SAY_BIG_WRONG) / 2, 44, 0);
  } else lap_time(f, r);
}

/* We are over the line: the place leaves its corner and stands large in the middle; paper falls for the first three. */
static void finish(struct Frame* f, struct Racer* r){
  /* In a tour the place is the one at the pump: whoever stays there is not in, whoever is still behind him. */
  int at = g_prix.tour ? g_prix.place : r->place, lost = g_prix.tour && at > 1;
  int b = g_prix.beats, k = ease_in(b - 8, 24), in = at < 4 && !g_prix.alone && !lost;
  if (in) confetti_draw(f, b, 60);
  int say = lost ? ICON_SAY_BIG_OUT : at == 1 && !g_prix.alone ? ICON_SAY_BIG_WINNER : ICON_SAY_BIG_FINISH;
  hud_icon(f, say, 160 - icon_width(say) / 2 + 256 - ease_in(b, 14), 18, 0);
  char text[16];
  time_text(text, r->done);
  if (!g_prix.alone){
    int icon = ICON_TALL_1 + fx_clamp(at, 1, 12) - 1;
    hud_icon(f, icon, 4 + (156 - icon_width(icon) / 2) * k / 256, 187 - 135 * k / 256, 0);
  }
  if (b > 30 && !lost && pane_opens(f, 112, 102, 96, 18, GLASS_DUSK, INK_GOLD, 1, b - 30)) ink_middle(f, ICON_SPORT, 162, 104, text, INK_WHITE);
}

void gp_hud(struct Frame* f){
  struct Racer* r = g_racers;
  if (g_prix.phase == GP_OVER && r->done){
    if (!prix_page()) finish(f, r);
    return;
  }
  if (g_prix.phase == GP_GRID && g_prix.beats > 16){
    /* While the eye goes round the grid: where we are. */
    char* name = g_tracks[g_lap.track].name;
    pane_draw(f, 0, 196, ink_width(ICON_SPORT, name) + 34, 21, GLASS_DUSK, INK_AMBER, 1);
    ink_text(f, ICON_SPORT, 16, 201, name, INK_WHITE, 0);
  }
  if (g_prix.phase == GP_GRID || me.scene == 3) return;
  rushes(f, r);
  names(f);
  if (!g_prix.alone){
    bulbs(f, r);
    place(f, r);
  }
  deck(f, r);
  clock(f, r);
  plan(f);
  dash(f);
  start_lamps(f);
  calls(f, r);
  if (g_prix.landed){
    --g_prix.landed;
    /* Under our own car, for over it stand the names of those before us. */
    ink_middle(f, ICON_SPORT, 160, 172 + fx_min(g_prix.landed, 10), "TRICK", g_beats & 4 ? INK_WHITE : INK_GOOD);
  }
  int said = warning(f) || wake(f, r);
  tail(f, r, !said);
  falls(f);
  blames(f);
}
