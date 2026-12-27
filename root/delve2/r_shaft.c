/* The shaft: what happens only here (realm.h).
 *
 * The first ride goes down with the cage of the mine until the rope tears. Later the shaft is
 * the short way between the places: whoever comes out of one of them has opened its gate for
 * good. A gate with its bolt on this side opens to the sign: those of places one has been to,
 * and once the second ring is won those of the Sea and the Wood, so that nobody who has done
 * one of the two is cut off from the other. The cage can be brought back (BEFORE), and then it goes up and down (RISE, FALL). And
 * once, at the very end, one is lifted through all of it.
 *
 * The cage is five pieces that move together: the basket, and a side of bars for each quarter,
 * which stays shut unless a bridge ends there. The rope hangs down the whole shaft as it was
 * built; it is pushed up by as much as the cage hangs higher than its end. */
#include "realm.h"
#include "minds.h"
#include "figures.h"
#include "ending.h"

/* What is remembered in the words of this place. */
#define OWN_CAGE 0                   /* 1: it has been brought back */
#define OWN_STOP 1                   /* where it stands */

#define STOPS 4
static int stop_z[STOPS] = {M(-26), M(-50), M(-74), M(-98)};
/* Which sides of the cage lead to a bridge there: bits of east, north, west, south. */
static char stop_open[STOPS] = {8, 2, 5, 8};
#define ROPE_END M(-95)              /* where it was built */
#define BARS_UP 600                  /* units a side is lifted by, 2.35 m */

/* The landings, from above: their gates, what lies beyond, and how one comes in. */
#define LANDINGS 5
static char* landing_word[LANDINGS] = {"mine", "halls", "sea", "wood", "house"};
static int landing_z[LANDINGS] = {M(-26), M(-50), M(-74), M(-74), M(-98)};
static int landing_angle[LANDINGS] = {270, 90, 180, 0, 270};
static int landing_region[LANDINGS] = {REGION_MINE, REGION_HALLS, REGION_SEA, REGION_WOOD, REGION_HOUSE};
#define GATE_FAR CM(1435)            /* from the middle of the shaft */
#define ENTRY_FIRST 0                /* numbers of the entries: 2 .. 6 are the landings */
#define ENTRY_LAST 9

static int fresh;                    /* the player has just come in */
static int cage;                     /* pieces */
static int bars[4];
static int rope;
static int lid;
static int lamp[LANDINGS];           /* styles */
static int light_day;
static int gate[LANDINGS];           /* things */
static int bolt[LANDINGS];           /* pieces */
static int drawn[LANDINGS];          /* ticks since the bolt began to slide, 0: it lies across */
#define DRAWN 34                     /* then it is out of the way, and the gate opens */

static int cage_z;                   /* the floor of the basket, 16.16 m; it was built at 0 */
static int cage_v;
static int cage_there;               /* 0: nobody has brought it back yet */
static int coming;                   /* ticks since BEFORE was said to it */
static int side_up[4];               /* units each side is lifted */

#define QUIET 0
#define RIDE 1                       /* the first night */
#define HANGS 2
#define FALLS 3
#define RISES 4                      /* the last morning */
static int mode;
static int since;                    /* ticks in it */

static int style_named(char* a, char* b){
  char name[24];
  int n = 0;
  while (*a) name[n++] = *a++;
  while (*b) name[n++] = *b++;
  name[n] = 0;
  int l = region_light(name);
  return l < 0 ? 0 : g_region.lights[l].style;
}

/* Look up a thing whose name is the concatenation a + b, or return -1. */
static int thing_called(char* a, char* b){
  char name[24];
  int n = 0;
  while (*a) name[n++] = *a++;
  while (*b) name[n++] = *b++;
  name[n] = 0;
  return thing_named(name);
}

/* Look up a piece whose name is the concatenation a + b, or return -1. */
static int piece_called(char* a, char* b){
  char name[24];
  int n = 0;
  while (*a) name[n++] = *a++;
  while (*b) name[n++] = *b++;
  name[n] = 0;
  return region_piece(name);
}

/* ---- The gates ---- */

/* Whether the bolt of a gate is on the side of the shaft. */
static int gate_ours(int k){
  int both = SAVED_SEA | SAVED_WOOD;
  if (st.been >> landing_region[k] & 1) return 1;
  if (landing_region[k] == REGION_HOUSE) return (st.flags & both) == both;
  return (st.flags & SAVED_RING) && landing_region[k] != REGION_MINE;
}

/* It stays open for good, and what lies behind it can be entered. */
static void gate_open(int k){
  int way = thing_called("Way_", landing_word[k]);
  if (gate[k] >= 0 && items[gate[k]].state != 1) tell_all(thing_at(gate[k])->name, 1);
  if (way >= 0) thing_state(way, 1);
  piece_show(bolt[k], 0);
}

/* The bolts slide into the stone on their right. */
static void gates_tick(void){
  for (int k = 0; k < LANDINGS; ++k){
    if (!drawn[k] || drawn[k] > DRAWN) continue;
    drawn[k] += 1;
    int a = landing_angle[k] * 65536 / 360;
    int far = CM(6) * drawn[k];
    piece_shift(bolt[k], BYDIR(far, fx_sin(a)) >> 8, -BYDIR(far, fx_cos(a)) >> 8, 0);
    if (drawn[k] == DRAWN) gate_open(k);
  }
}

/* OPEN at a gate; 1 if its bolt can be drawn from here. */
static int gate_sign(int x, int y, int z){
  for (int k = 0; k < LANDINGS; ++k){
    if (gate[k] < 0 || items[gate[k]].state == 1 || drawn[k] || !gate_ours(k)) continue;
    if (fx_near_hypot(fx_near_hypot(items[gate[k]].x - x, items[gate[k]].y - y), items[gate[k]].z - z) > M(2)) continue;
    drawn[k] = 1;
    sound_at(SFX_DOOR_IRON_OPEN, items[gate[k]].x, items[gate[k]].y, items[gate[k]].z, 190);
    return 1;
  }
  return 0;
}

/* A bolt that can be drawn has a gleam on it that comes and goes. */
static void gates_draw(struct Frame* f){
  for (int k = 0; k < LANDINGS; ++k){
    if (gate[k] < 0 || items[gate[k]].state == 1 || drawn[k] || !gate_ours(k) || fx_abs(pl.m.z - landing_z[k]) > M(5)) continue;
    int a = landing_angle[k] * 65536 / 360;
    int at = (g_ticks * 2 + k * 40) % 200;
    if (at > 110) continue;
    int side = CM(at * 17 / 10 - 90);
    int out = GATE_FAR - CM(20);
    glow_add(f, BYDIR(out, fx_cos(a)) + BYDIR(side, fx_sin(a)), BYDIR(out, fx_sin(a)) - BYDIR(side, fx_cos(a)), landing_z[k] + CM(136), 14, 0x9BC, GLOW_ROUND, 0);
  }
}

/* ---- The cage ---- */

static void cage_pose(void){
  int z = cage_z >> 8;
  piece_shift(cage, 0, 0, z);
  for (int k = 0; k < 4; ++k) piece_shift(bars[k], 0, 0, z + side_up[k]);
  if (mode != FALLS) piece_shift(rope, 0, 0, (cage_z + M(3) - ROPE_END) >> 8);
}

/* Show or hide the shaft cage basket together with all four movable bar sides. */
static void cage_shown(int shown){
  piece_show(cage, shown);
  for (int k = 0; k < 4; ++k) piece_show(bars[k], shown);
}

/* Return 1 when the player stands inside the shaft cage footprint and height. */
static int in_cage(void){ return fx_abs(pl.m.x) < CM(118) && fx_abs(pl.m.y) < CM(118) && pl.m.z > cage_z - CM(30) && pl.m.z < cage_z + M(2); }

/* The sides that lead to a bridge go up when it stands there, all others are shut. */
static void sides_tick(int open){
  for (int k = 0; k < 4; ++k){
    int want = open >> k & 1 ? BARS_UP : 0;
    if (side_up[k] == want) continue;
    if (side_up[k] == 0) sound_at(SFX_DOOR_IRON_OPEN, 0, 0, cage_z, 150);
    side_up[k] = fx_toward(side_up[k], want, 16);
  }
}

#define LANTERN_AT CM(88)
/* The lantern in a corner under its roof, where nobody has it straight above the eyes, and the
 * light it throws. */
static void cage_lantern(struct Frame* f){
  if (!cage_there) return;
  int z = cage_z + CM(182);
  struct FigureDraw* d = draw_figure(f, FIG_LANTERN, LANTERN_ON, 0, -LANTERN_AT, LANTERN_AT, z, g_ticks * 9, pl.zone);
  int flicker = (fx_sin(g_ticks * 900) >> 9) + (g_ticks % 47 < 3 ? -60 : 0);
  if (mode == FALLS) flicker -= fx_min(since * 9, 250);
  glim_add(f, -LANTERN_AT / 2, LANTERN_AT / 2, z + CM(16), M(15), 480 + flicker, 312 + flicker * 2 / 3, 134 + flicker / 3, pl.zone);
  if (d) d->light = 0x1FE7F9FE;
  glow_add(f, -LANTERN_AT, LANTERN_AT, z + CM(16), 60, 0x246, GLOW_ROUND, 0);
}

/* It goes to the next stop, with whoever stands in it. */
static void cage_tick(void){
  int* own = region_own();
  if (coming){
    /* Out of the depth, first the pieces, then all of it. */
    int to = stop_z[own[OWN_STOP]];
    coming += 1;
    cage_z = to - fx_mul(M(30), fx_div(fx_max(190 - coming, 0), 190));
    if (coming % 3 == 0 && coming < 200){
      int a = coming * 9000;
      spark_new(fx_cos(a) * 7, fx_sin(a) * 7, cage_z + (coming * 7919 & 0x1FFFF), -fx_cos(a) / 24, -fx_sin(a) / 24, 2400, 40, 9, 0xCC2, SPARK_FLOAT);
    }
    if (coming == 200){
      audio_effect(SFX_LIFT_STOP, 220);
      ring_burst(0, 0, cage_z + M(1), 0xDD2, 700);
      own[OWN_CAGE] = 1;
      coming = 0;
    }
    cage_pose();
    return;
  }
  if (!cage_there) return;
  int to = stop_z[own[OWN_STOP]];
  if (cage_z != to){
    int far = fx_abs(to - cage_z);
    int most = fx_clamp(far / 40 + 500, 500, 4800);
    cage_v = fx_min(cage_v + 60, most);
    cage_z = fx_toward(cage_z, to, cage_v);
    sides_tick(0);
    hum_at(HUM_WHEEL, 0, 0, cage_z, 200);
    if (cage_z == to){
      cage_v = 0;
      sound_at(SFX_LIFT_STOP, 0, 0, cage_z, 210);
    }
  } else sides_tick(stop_open[own[OWN_STOP]]);
  cage_pose();
}

/* One stop up or down; 1 if there is one. */
static int cage_send(int down){
  int* own = region_own();
  int to = own[OWN_STOP] + (down ? 1 : -1);
  if (!cage_there || coming || to < 0 || to >= STOPS) return 0;
  own[OWN_STOP] = to;
  sound_at(SFX_LIFT_START, 0, 0, cage_z, 220);
  return 1;
}

/* A sign on its way that passes the place where the cage ought to hang, or the cage itself:
 * there is nothing there that it could strike. */
static void signs_pass(void){
  for (int i = 0; i < SHOTS_MAX; ++i){
    struct Shot* s = &shots[i];
    if (s->kind != SHOT_SIGN || s->by != BY_PLAYER || fx_near_hypot(s->x, s->y) > CM(170)) continue;
    if (shaft_sign(s->sign, 0, 0, s->z)){
      flare(s->x, s->y, s->z, M(7), g_sign[s->sign].r, g_sign[s->sign].g, g_sign[s->sign].b, 40, s->zone);
      s->kind = 0;
    }
  }
}

/* The stop whose bridge the player is nearest to. */
static int stop_near(void){
  int best = 0;
  for (int i = 1; i < STOPS; ++i) if (fx_abs(pl.m.z - stop_z[i]) < fx_abs(pl.m.z - stop_z[best])) best = i;
  return best;
}

/* ---- The first ride ---- */

static void ride_tick(void){
  since += 1;
  if (mode == RIDE){
    cage_v = fx_min(600 + since * 4, 2100);
    if (since > 500) cage_v = 2100 + (since - 500) * 4;
    cage_z -= cage_v;
    cage_pose();
    /* Tension builds as the cage drops faster: wind, wheel, and straining chain rise. */
    hum_at(HUM_SHAFT_WIND, pl.m.x, pl.m.y, pl.m.z, fx_min(55 + since / 4, 215));
    hum_at(HUM_WHEEL, 0, 0, cage_z, fx_min(100 + since / 5, 235));
    if (since % 150 == 90) audio_effect(SFX_CHAIN, fx_min(55 + since / 6, 155));
    if (cage_z < M(-20)){
      mode = HANGS;
      since = 0;
      g_quake = 24;
      audio_effect(SFX_CHAIN, 255);
      audio_effect(SFX_LIFT_STOP, 255);
    }
  } else if (mode == HANGS){
    /* It hangs by one rope. Strands part one by one as the wind holds its breath. */
    hum_at(HUM_SHAFT_WIND, pl.m.x, pl.m.y, pl.m.z, 120);
    if (since == 60 || since == 96 || since == 118){
      audio_effect(SFX_ROPE_STRAND, since == 60 ? 190 : since == 96 ? 225 : 255);
      cage_z -= 3200;
      g_quake = 10;
      cage_pose();
    }
    if (since == 134){
      mode = FALLS;
      since = 0;
      cage_v = 0;
      audio_effect(SFX_ROPE_SNAP, 255);
    }
  } else {
    cage_v = fx_min(cage_v + GRAVITY, 30000);
    cage_z -= cage_v;
    g_quake = fx_max(g_quake, 5);
    hum_at(HUM_SHAFT_WIND, pl.m.x, pl.m.y, pl.m.z, fx_min(170 + since * 2, 255));
    cage_pose();
    if (since == 62) game_faint(REGION_MINE);
  }
}

#define CUPS 64
/* The cup on the wall, over and over: they light up as the cage goes by, a few at first, and
 * further down so many that nobody could count them. */
static void cups_draw(struct Frame* f){
  for (int i = 0; i < CUPS; ++i){
    /* The deeper, the closer together. */
    int down = M(5) + fx_muldiv(M(19), 256 - (256 - i * 4) * (256 - i * 4) / 256, 256);
    int far = fx_abs(cage_z + M(1) + down);
    if (far > CM(420)) continue;
    int a = i * 25033 & ANGLE_MASK;
    int at[3];
    int right[3];
    int up[3];
    at[0] = BYDIR(CM(772), fx_cos(a));
    at[1] = BYDIR(CM(772), fx_sin(a));
    at[2] = -down;
    right[0] = fx_sin(a);
    right[1] = -fx_cos(a);
    right[2] = 0;
    up[0] = 0;
    up[1] = 0;
    up[2] = 16384;
    int k = 16 - far * 13 / CM(420);
    sign_draw(f, SIGN_WAKE, at, right, up, CM(34) + (i * 7919 & 15) * CM(3), 5 * 256, dimmed_colour(g_sign[SIGN_WAKE].colour, k), 0);
  }
}

/* ---- The way up, at the end ---- */

/* Matches MUSIC_END_ASCENT (50 bars * 3 beats * 800 ms = 120.0 s = 7200 ticks)
 * so the last solo string fades into silence as morning light fills the shaft. */
#define UP_TICKS 7200

/* Who lies on the landings while one goes by. */
struct Sleeper {
  char landing;
  char fig;
  char move;
  short along;                       /* cm from the middle of the shaft towards the gate */
  short aside;
  short up;
  short yaw;                         /* degrees, 0 looks at the shaft */
};
#define SLEEPERS 16
static struct Sleeper sleeper[SLEEPERS] = {
  {4, FIG_GUEST, GUEST_SIT_UPRIGHT, 1000, 130, 0, 20},
  {4, FIG_GUEST, GUEST_BOW, 940, -120, 0, -12},
  {4, FIG_HORSE, HORSE_ASLEEP, 1190, 20, 0, 60},
  {2, FIG_FISH, FISH_DEAD, 900, 90, 10, 40},
  {2, FIG_FISH, FISH_DEAD, 980, -60, 10, 110},
  {2, FIG_FISH, FISH_FLOAT, 1050, 30, 60, -20},
  {3, FIG_MOON, MOON_DREAM, 960, -70, 190, 0},
  {3, FIG_TREE, TREE_SHUT, 1180, 90, 0, 0},
  {3, FIG_BIRD, BIRD_FOLD, 880, 80, 4, 30},
  {3, FIG_BIRD, BIRD_FOLD, 900, 40, 4, -60},
  {1, FIG_ANSWERER, ANSWERER_KNEEL, 950, 90, 0, 0},
  {1, FIG_SOLDIER, SOLDIER_OFF, 960, -110, 0, 0},
  {1, FIG_VERGER, VERGER_SIT, 1110, 20, 0, 10},
  {0, FIG_DOG, DOG_ASLEEP, 820, 60, 0, 70},
  {0, FIG_DOG, DOG_ASLEEP, 900, -80, 0, 160},
  {0, FIG_LAMPLIGHTER, LAMPLIGHTER_RAISE_HAND, 980, 40, 0, 0},
};

/* Draw the quiet figures positioned on each shaft landing within 22 m during the ascent. */
static void sleepers_draw(struct Frame* f){
  for (int i = 0; i < SLEEPERS; ++i){
    struct Sleeper* s = &sleeper[i];
    int z = landing_z[(int)s->landing];
    if (fx_abs(pl.m.z - z) > M(22)) continue;
    int a = landing_angle[(int)s->landing] * 65536 / 360;
    int c = fx_cos(a);
    int d = fx_sin(a);
    int out = CM(s->along);
    int side = CM(s->aside);
    int hand = s->fig == FIG_LAMPLIGHTER;
    int at = hand ? fx_max((pl.m.z - z + M(3)) / 1100, 0) : g_ticks + i * 30;
    int x = BYDIR(out, c) - BYDIR(side, d);
    int y = BYDIR(out, d) + BYDIR(side, c);
    draw_figure(f, s->fig, s->move, at, x, y, z + CM(s->up), a + ANGLE_HALF + s->yaw * 65536 / 360, region_zone(x, y, z + M(1), pl.zone, 0));
  }
}

/* The head turns by itself to whatever lies on the landing that is just going by, unless the
 * player looks somewhere else. */
static int turned_to;                /* the heading that this has left behind */
static int own_will;                 /* ticks for which the player looks about */

static void look_round(int z){
  if (fx_abs(fx_turn(turned_to, pl.yaw)) > 200) own_will = 300;
  if (own_will) own_will -= 1;
  else for (int i = 0; i < LANDINGS; ++i){
    int under = landing_z[i] - z;    /* how far it is still over one */
    /* The sea and the wood lie on one level, one behind the other. */
    int from = i == 3 ? CM(60) : M(11);
    int to = i == 2 ? CM(60) : -M(6);
    if (under > from || under < to) continue;
    int off = fx_turn(pl.yaw, landing_angle[i] * 65536 / 360);
    pl.yaw = (pl.yaw + fx_clamp(off / 40, -260, 260)) & ANGLE_MASK;
    pl.pitch += (fx_clamp(under / 90, -7000, 7000) - pl.pitch) / 50;
    break;
  }
  turned_to = pl.yaw;
}

/* Step the 120-second shaft ascent: lift the player smoothly, dim passed landing lamps, and fade in daylight. */
static void rise_tick(void){
  since += 1;
  if (since == 1) turned_to = pl.yaw;
  int t = fx_min(since * 1000 / UP_TICKS, 1000);
  /* Slowly off the ground, then steadily. */
  int part = t < 80 ? t * t / 160 : t - 40;
  int z = M(-112) + CM(60) + fx_muldiv(M(114), part, 960);
  pl.m.x = fx_sin(since * 60) * 2;
  pl.m.y = fx_cos(since * 60) * 2;
  pl.m.z = z;
  pl.m.vx = 0;
  pl.m.vy = 0;
  pl.m.vz = 0;
  pl.safe = 60;
  look_round(z);
  if (since % 4 == 0){
    int a = since * 5003;
    spark_new(pl.m.x + fx_cos(a) * 9, pl.m.y + fx_sin(a) * 9, z - M(1), 0, 0, 1700, 60, 5, 0x4B2, SPARK_FLOAT);
  }
  /* Behind whoever goes up the lamps go out, once per landing. */
  for (int i = 0; i < LANDINGS; ++i){
    int over = (z - landing_z[i] - M(5)) >> 12;
    int was = g_style[lamp[i]];
    g_style[lamp[i]] = (unsigned char)fx_clamp(16 - over / 5, 0, 16);
    if (was == 16 && g_style[lamp[i]] < 16) sound_at(SFX_DARK_OUT, 0, 0, landing_z[i], 130);
  }
  g_style[light_day] = (unsigned char)fx_clamp((since - UP_TICKS * 2 / 3) * 16 / (UP_TICKS / 3), 0, 16);
  if (since == UP_TICKS - 40){
    g_fade_to = 0xFFF;
    g_fade_slow = 6;
    ending_dawns();
    game_travel(REGION_HOME, 1);
  }
}

/* ---- What realm.c calls ---- */

void shaft_begin(void){
  int* own = region_own();
  cage = region_piece("Cage");
  bars[0] = region_piece("BarsEast");
  bars[1] = region_piece("BarsNorth");
  bars[2] = region_piece("BarsWest");
  bars[3] = region_piece("BarsSouth");
  rope = region_piece("Rope");
  lid = region_piece("Lid");
  light_day = style_named("Day", "");
  for (int i = 0; i < LANDINGS; ++i){
    lamp[i] = style_named("Lamp_", landing_word[i]);
    g_style[lamp[i]] = 16;
    gate[i] = thing_called("Gate_", landing_word[i]);
    bolt[i] = piece_called("Bolt_", landing_word[i]);
    drawn[i] = 0;
    piece_show(bolt[i], gate_ours(i) && gate[i] >= 0 && items[gate[i]].state != 1);
  }
  g_style[light_day] = 0;
  for (int k = 0; k < 4; ++k) side_up[k] = 0;
  coming = 0;
  cage_v = 0;
  mode = QUIET;
  since = 0;
  fresh = 1;
  cage_there = own[OWN_CAGE];
  own[OWN_STOP] = fx_clamp(own[OWN_STOP], 0, STOPS - 1);
  cage_z = stop_z[own[OWN_STOP]];
  cage_shown(cage_there);
  if (cage_there) cage_pose();
  else piece_shift(rope, 0, 0, (M(-20) + M(3) - ROPE_END) >> 8);
}

/* How the player has come in, seen from where they stand. */
static void arrived(void){
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = thing_at(i);
    if (t->kind != THING_START || fx_near_hypot(FROM_UNITS(t->x) - pl.m.x, FROM_UNITS(t->y) - pl.m.y) > M(2) || fx_abs(FROM_UNITS(t->z) - pl.m.z) > M(3)) continue;
    int entry = t->p[0];
    if (entry == ENTRY_FIRST){
      mode = RIDE;
      cage_there = 1;
      cage_z = 0;
      cage_shown(1);
      cage_pose();
      audio_effect(SFX_LIFT_START, 200);
    } else if (entry == ENTRY_LAST){
      mode = RISES;
      g_staff.bare = 1;
      piece_show(rope, 0);
      piece_show(lid, 0);
      cage_shown(0);
      cage_there = 0;
      audio_music(MUSIC_END_ASCENT);
    } else if (entry >= 2 && entry < 2 + LANDINGS){
      /* The gate behind them stays open from now on. */
      gate_open(entry - 2);
      if (!region_own()[OWN_CAGE]) region_own()[OWN_STOP] = stop_near();
    }
    return;
  }
}

/* Resolve initial entry mode on first tick, then step ascent, first-ride fall, or normal shaft operation. */
void shaft_tick(void){
  if (fresh){
    fresh = 0;
    arrived();
  }
  if (mode == RISES){
    rise_tick();
    return;
  }
  if (mode != QUIET){
    ride_tick();
    return;
  }
  hum_at(HUM_SHAFT_WIND, pl.m.x, pl.m.y, pl.m.z, 130);
  signs_pass();
  gates_tick();
  cage_tick();
}

/* Submit ascent lights and figures, descent wall signs, the cage lantern, bolt glints, and the BEFORE shimmer. */
void shaft_draw(struct Frame* f){
  f->scene.sky = 560;
  if (mode == RISES){
    /* What carries one gives a little light. */
    int k = fx_min(since / 3, 100);
    glim_add(f, pl.m.x, pl.m.y, pl.m.z + M(1), M(15), 200 * k / 100, 290 * k / 100, 215 * k / 100, pl.zone);
    sleepers_draw(f);
  }
  if (mode == RIDE || mode == HANGS || mode == FALLS) cups_draw(f);
  cage_lantern(f);
  if (mode == QUIET) gates_draw(f);
  if (mode == QUIET && !cage_there && !coming){
    /* Where it used to hang the air shimmers in a spiral. */
    int at[3];
    at[0] = 0;
    at[1] = 0;
    at[2] = stop_z[stop_near()] + CM(140);
    if (fx_abs(pl.m.z - at[2]) < M(6)) sign_draw(f, SIGN_BEFORE, at, g_eye_right, g_eye_up, CM(80), (g_ticks * 5) % 1800, dimmed_colour(g_sign[SIGN_BEFORE].colour, 3 + (fx_sin(g_ticks * 200) >> 13)), 0);
  }
}

/* Answer signs in the quiet shaft: OPEN draws unlocked bolts, BEFORE recalls the cage, RISE/FALL move stops. */
int shaft_sign(int sign, int x, int y, int z){
  if (mode != QUIET) return 0;
  if (sign == SIGN_OPEN && gate_sign(x, y, z)) return 1;
  if (fx_near_hypot(x, y) > M(3)) return 0;
  if (!cage_there && !coming && sign == SIGN_BEFORE && fx_abs(z - stop_z[stop_near()]) < M(5)){
    region_own()[OWN_STOP] = stop_near();
    coming = 1;
    cage_there = 1;
    cage_z = stop_z[stop_near()] - M(30);
    cage_shown(1);
    cage_pose();
    audio_effect(SFX_BEFORE_MEND, 255);
    audio_moment(MOMENT_SECRET, 0);
    return 1;
  }
  if (cage_there && fx_abs(z - cage_z) < M(4) && (sign == SIGN_RISE || sign == SIGN_FALL)) return cage_send(sign == SIGN_FALL);
  return 0;
}

/* Allow RISE and FALL cast on oneself inside the cage to send it up or down one landing; suppress signs during rides. */
int shaft_self(int sign){
  if (mode != QUIET) return 1;
  if ((sign == SIGN_RISE || sign == SIGN_FALL) && in_cage()) return cage_send(sign == SIGN_FALL);
  return 0;
}

/* The landing of the place that comes next: of the Sea and the Wood the one that is not done. */
int shaft_goal(int* x, int* y, int* z){
  int k = 4;
  if (!(st.flags & SAVED_RING)) k = st.been >> REGION_HALLS & 1 ? 1 : 0;
  else if (!(st.flags & SAVED_SEA)) k = 2;
  else if (!(st.flags & SAVED_WOOD)) k = 3;
  int a = landing_angle[k] * 65536 / 360;
  *x = BYDIR(GATE_FAR - CM(75), fx_cos(a));
  *y = BYDIR(GATE_FAR - CM(75), fx_sin(a));
  *z = landing_z[k];
  return mode == QUIET;
}

/* Unused realm signal hook for the shaft (gates and cage are driven directly by shaft_sign and entry). */
void shaft_signal(int name, int on){
  (void)name;
  (void)on;
}
