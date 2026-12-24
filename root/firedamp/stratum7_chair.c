/* The corner beside the last hearth: a chair with an apron over its back, a
 * lantern, two cups, the end of the last speaking pipe, and a wall on which
 * somebody has counted the days. The lantern burns again as soon as it is day, and
 * then the chair can be sat on. Main process.
 *
 * Creature of the map that this file knows:
 *
 *   foe x y marl-chair        it stands on the floor below that place and looks to the right
 */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "beast.h"
#include "land.h"
#include "thing.h"
#include "fire.h"
#include "spark.h"
#include "flame.h"
#include "game.h"
#include "sound.h"
#include "stratum7.h"
#include "stratum7_last.h"

#define SEAT 13                      /* cells: the height of the seat, */
#define BACK 35                      /* and of the posts at its back */
#define LANTERN_AT -27               /* the lantern, from the middle of the chair */
#define PIPE_AT 19                   /* and the pipe */
#define SITS 260                     /* ticks: how long he stays in it */
static struct Kind* chair_kind;
static struct Beast* chair;          /* only there while its kind is this one: the place in the list may be somebody else's by now */
static int sitting;                  /* ticks since he jumped up, or 0 */
static int from_x;                   /* where he jumped from */
static int from_y;
static int lit;                      /* 0 .. 256: Marl's lantern */
static int hearth_x;                 /* 1/256 cells: the middle of the hearth's fire, 0 if there is none */
static int hearth_y;
static int burns;                    /* ticks since it was lit, or BURNT if that was before he came here */

#define TONGUE_LATER 11              /* ticks: the eight tongues of the last hearth come one after the other, */
#define RING_UP 64                   /* cells: the ring over the hearth, from its fire */
#define TONGUE_AWAY 640              /* 1/256 cells: half of what is between two of them */
#define BURNT 1000                   /* ticks after which nothing about its fire changes any more */
#define HIS_LAST 150                 /* after so many the keys do nothing any more: black bars close in, and the tale begins */
#define PLATE_LONG 260               /* which comes after these */
#define PLATE_ASIDE 30               /* cells: with the middle of the picture so far to the right of the hearth they stand on the
                                      * dark wall, and not on the bright sky beside it */

/* It stands on the floor, and looks at the hearth of this map. */
static void begin(struct Beast* b){
  chair = b;
  b->y = land_floor(b->x >> 8, b->y >> 8) << 8;
  lit = last.stage == LAST_DAY ? 256 : 0;
  sitting = 0;
  hearth_x = 0;
  burns = saved.lamps[play.stratum] & LIT_HEARTH ? BURNT : 0;
  for (int i = 0; i < land->things; i++){
    if (!thing_same(land->thing[i].kind, "hearth")) continue;
    hearth_x = land->thing[i].x << 8;
    hearth_y = b->y - (8 << 8);
  }
}

/* He jumps up, turns to the fire, and stays for a while. */
static void sit(struct Beast* b){
  sitting++;
  play.held = 1;
  int k = num_min(sitting, 24);
  int to_x = b->x + 300;
  int to_y = b->y - (SEAT + 5 << 8);
  if (sitting > SITS){
    k = 24 - num_min(sitting - SITS, 24);
    if (!k){
      sitting = 0;
      play.held = 0;
      return;
    }
  }
  wick.x = from_x + (to_x - from_x) / 24 * k;
  wick.y = from_y + (to_y - from_y) / 24 * k - (num_sin(k * TURN / 48) * 9 >> 4);
  wick.vx = 0;
  wick.vy = 0;
  if (k == 24){
    wick.mode = HERO_HOLDS;
    wick.nx = 0;
    wick.ny = -256;
    wick.run = 0;
    wick.facing = 1;
  }
  if (sitting == 24) sound_play(SFX_LAND, 60, 300);
  if (sitting == 60){
    sound_sting(STING_FOUND);
    game_note("Watch: Wick.");
  }
  if (sitting > 60 && sitting % 12 == 0) spark_fire(SPARK_EMBER, wick.x, wick.y - 1200, 1, 160, 0, -120, saved.hue);
}

/* By day Marl's lantern burns; and once the last hearth does, sparks rise from it in all eight hues. */
static void think(struct Beast* b){
  int goal = last.stage == LAST_DAY ? 256 : 0;
  if (goal && !lit) sound_play(SFX_REVIVE, 90, 200);
  lit = num_toward(lit, goal, 3);
  if (sitting) sit(b);
  if (!hearth_x || !(saved.lamps[play.stratum] & LIT_HEARTH)) return;
  burns++;
  if (burns < PLATE_LONG) game_watch(hearth_x + (PLATE_ASIDE << 8), -1);
  if (burns == HIS_LAST) play.held = 1;
  int i = burns % HUES;
  if (burns > i * TONGUE_LATER && game_near(hearth_x, hearth_y, 0)) spark_fire(SPARK_EMBER, hearth_x + (i * 2 - 7) * TONGUE_AWAY, hearth_y - 2600, 1, 380, 0, -420, i);
}

/* Is it there at the moment? */
static int stands(void){ return chair && chair->kind == chair_kind; }

#define SEAT_ENDS 14                 /* cells: from the middle of the chair to its right edge */
#define FIRE_WIDE 26                 /* the last hearth, from its middle, with what its fire shines on */
int chair_other(int x, int most){
  if (!stands()) return most;
  int left = chair->x + (LANTERN_AT - 4 << 8);
  int right = chair->x + (SEAT_ENDS << 8);
  int wide = x < left ? left - x : x > right ? x - right : 0;
  if (burns) wide = num_min(wide, num_abs(x - hearth_x) - (FIRE_WIDE << 8));
  return num_clamp(wide >> 8, 0, most);
}

/* With E he sits down in it, but not before it is day. */
static char* use(struct Beast* b, int now){
  if (last.stage != LAST_DAY || sitting) return NULL;
  if (now){
    sitting = 1;
    from_x = wick.x;
    from_y = wick.y;
    sound_play(SFX_LEAP, 130, 256);
  }
  return "E  sit down";
}

/* ---- What it looks like ---- */

/* It is seen a little from behind and above: what is on its far side lies so much
 * further to the right and higher. */
#define FAR_X 1900
#define FAR_Y -450
static void draw_chair(int x, int y){
  int sway = num_sin(play.time * 4) >> 5;
  int back = x - 3300;
  int front = x + 900;
  int top = y - (BACK << 8);
  int seat = y - (SEAT << 8);
  /* The far side. */
  skin_limb(front + FAR_X, y + FAR_Y, 290, front + FAR_X, seat + FAR_Y - 2300, 270, SKIN_LEATHER);
  skin_limb(back + FAR_X, y + FAR_Y, 300, back + FAR_X - 300, top + FAR_Y, 300, SKIN_LEATHER);
  skin_ball(back + FAR_X - 320, top + FAR_Y - 300, 480, SKIN_LEATHER);
  skin_limb(back + FAR_X, seat + FAR_Y - 2300, 260, front + FAR_X + 200, seat + FAR_Y - 2300, 290, SKIN_LEATHER);
  /* The seat, with a cushion on it. */
  skin_layer = 2;
  for (int i = 0; i < 3; i++) skin_limb(back + FAR_X * i / 2, seat + FAR_Y * i / 2, 380, front + FAR_X * i / 2 + 300, seat + FAR_Y * i / 2, 380, SKIN_LEATHER);
  skin_layer = 3;
  skin_limb(back + 1900, seat - 700, 560, front + 700, seat - 700, 560, C_CLOTH);
  /* The back: two rails, and what hangs over them. */
  skin_limb(back - 150, seat - 2300, 260, back + FAR_X - 150, seat + FAR_Y - 2300, 260, SKIN_LEATHER);
  skin_limb(back - 280, top + 500, 340, back + FAR_X - 280, top + FAR_Y + 500, 340, SKIN_LEATHER);
  skin_layer = 4;
  for (int i = 0; i < 5; i++){
    int at = back - 420 + i * (FAR_X + 200) / 4;
    int from = top + 350 + FAR_Y * i / 4;
    int down = seat - 900 + (i & 1) * 500 + FAR_Y * i / 4;
    skin_limb(at, from, 400, at + 120 + sway * (i + 1) / 2, down, 420, C_CLOTH + 2 + (i == 1 || i == 3));
  }
  /* A patch, and one of its two strings. */
  skin_layer = 5;
  skin_limb(back + 500, top + 2300, 420, back + 1000, top + 2150, 420, C_CLOTH + 1);
  skin_limb(back + FAR_X - 100, top + 100, 130, back + FAR_X + 500 + sway * 2, top + 2600, 110, C_CLOTH + 3);
  /* The near side: post with its knob, legs, the arm. */
  skin_layer = 6;
  skin_limb(back, y - 300, 330, back - 330, top, 330, SKIN_LEATHER);
  skin_ball(back - 360, top - 330, 540, SKIN_LEATHER);
  skin_limb(front, y - 300, 330, front, seat - 2300, 300, SKIN_LEATHER);
  skin_limb(back, seat - 2300, 280, front + 260, seat - 2300, 330, SKIN_LEATHER);
  skin_limb(back, y - 1500, 220, front, y - 1500, 220, SKIN_LEATHER);
}

/* A miner's lantern with its foot at (x, y), and the flame in it as soon as it burns. */
static void draw_lantern(int x, int y){
  int swing = num_sin(play.time * 7) >> 7;
  skin_limb(x - 700, y - 350, 320, x + 700, y - 350, 320, SKIN_BRASS);
  skin_limb(x - 760, y - 600, 160, x - 600, y - 2700, 160, SKIN_BRASS);
  skin_limb(x + 760, y - 600, 160, x + 600, y - 2700, 160, SKIN_BRASS);
  skin_limb(x - 560, y - 2800, 330, x + 560, y - 2800, 330, SKIN_BRASS);
  skin_ball(x, y - 3300, 400, SKIN_BRASS);
  skin_limb(x - 500, y - 3500, 110, x, y - 4300, 110, SKIN_IRON);
  skin_limb(x + 500, y - 3500, 110, x, y - 4300, 110, SKIN_IRON);
  if (!lit) return;
  skin_layer = 2;
  skin_limb(x, y - 900, 560 * lit >> 8, x + swing, y - 1900, 240 * lit >> 8, SKIN_FIRE(HUE_CARBON, 5));
  skin_layer = 3;
  skin_ball(x, y - 1000, 360 * lit >> 8, SKIN_FIRE(HUE_SODIUM, 7));
}

/* The pipe comes out of the wall and bends down to where somebody's mouth would
 * be who sat in the chair. */
static void draw_pipe(int x, int y){
  skin_limb(x, y - (52 << 8), 480, x, y - (44 << 8), 480, SKIN_BRASS);
  skin_ball(x, y - (53 << 8), 760, SKIN_BRASS);
  skin_limb(x, y - (44 << 8), 480, x - 900, y - (38 << 8), 460, SKIN_BRASS);
  skin_layer = 2;
  skin_limb(x - 900, y - (38 << 8), 500, x - 2000, y - (36 << 8), 900, SKIN_BRASS);
  skin_layer = 3;
  skin_ball(x - 2250, y - (36 << 8) + 60, 620, SKIN_GLOOM + 1);
}

/* Four strokes and one across for every five days: in a sheet, since specks would show through whoever stands before
 * the wall. */
#define FIVES 11
static void draw_days(int x, int y){
  skin_open();
  for (int n = 0; n < FIVES; n++){
    int left = x + n % 4 * 15 + (n * 5 & 3);
    int top = y + n / 4 * 11 + (n * 7 & 1);
    int strokes = n == FIVES - 1 ? 2 : 4;
    for (int i = 0; i < strokes; i++) for (int k = 0; k < 6; k++) skin_dot((left + i * 3 << 8) + k * 26, top + k << 8, SKIN_BONE);
    if (strokes == 4) for (int k = 0; k < 12; k++) skin_dot(left - 1 + k << 8, (top + 5 << 8) - k * 100, SKIN_BONE);
  }
  skin_close(0);
}

/* A cup that stands at (x, y), its handle to the right. */
static void draw_cup(int x, int y, int tone){
  skin_limb(x, y - 260, 380, x, y - 900, 430, tone);
  skin_ball(x + 520, y - 600, 200, tone);
}

/* The last hearth burns in every colour at once. */
static void draw_hearth(void){
  if (!burns || !game_near(hearth_x, hearth_y, 60)) return;
  int all = num_clamp(burns - 90, 0, 60);
  skin_open();
  for (int i = 0; i < HUES; i++){
    int up = num_clamp(burns - i * TONGUE_LATER, 0, 40);
    if (!up) continue;
    int x = hearth_x + (i * 2 - 7) * TONGUE_AWAY;
    int high = (30 - num_abs(i * 2 - 7) * 2 << 8) + (num_sin(play.time * (17 + i) + i * 210) >> 2);
    int lean = num_sin(play.time * 11 + i * 170) >> 3;
    high = high * up / 40;
    /* It bends in the middle, and the tip goes the other way. */
    int bend = x + lean;
    int tip = x + (num_sin(play.time * 11 + i * 170 - 260) >> 3);
    skin_layer = 1;
    skin_limb(x, hearth_y, 1000, bend, hearth_y - high / 2, 760, SKIN_FIRE(i, 4));
    skin_limb(bend, hearth_y - high / 2, 760, tip, hearth_y - high, 200, SKIN_FIRE(i, 3));
    skin_layer = 2;
    skin_limb(x, hearth_y, 620, bend, hearth_y - high / 2, 400, SKIN_FIRE(i, 6));
    skin_ball(bend, hearth_y - high / 2 - 500, 330, SKIN_FIRE(i, 5));
  }
  if (all){
    skin_layer = 3;
    skin_limb(hearth_x - all * 40, hearth_y - 500, 500 + all * 6, hearth_x + all * 40, hearth_y - 500, 500 + all * 6, SKIN_FIRE(HUE_MAGNESIUM, 7));
    /* And the sun comes out in the ring above it. */
    skin_ball(hearth_x, hearth_y - (RING_UP << 8), all * 68, SKIN_FIRE(HUE_SODIUM, 5));
    skin_layer = 4;
    skin_ball(hearth_x, hearth_y - (RING_UP << 8), all * 58, SKIN_FIRE(HUE_MAGNESIUM, 7));
  }
  skin_close(0);
  fire_lamp(hearth_x, hearth_y - (22 << 8), 46, play.time / 10 % HUES, num_min(burns * 12, 1100));
  fire_lamp(hearth_x, hearth_y - (10 << 8), 48, HUE_MAGNESIUM, all * 24);
}

/* The hearth and the wall first, then what stands in front of it, the chair last of all. All of it is part of the room:
 * no creature may pass behind the marks on a wall, wherever in the list of creatures it is. */
void chair_draw(void){
  if (!stands()) return;
  draw_hearth();
  int x = chair->x;
  int y = chair->y;
  if (!game_near(x, y - (30 << 8), 70)) return;
  draw_days((x >> 8) - 32, (y >> 8) - 78);
  skin_open();
  draw_pipe(x + (PIPE_AT << 8), y);
  skin_close(0);
  /* A crate with a cup for Marl, and one for whoever comes. */
  skin_open();
  int crate = x + (LANTERN_AT + 11 << 8);
  skin_limb(crate - 900, y - 1900, 330, crate + 900, y - 1900, 330, SKIN_WOOD);
  skin_limb(crate - 900, y - 1100, 300, crate + 900, y - 1100, 300, SKIN_WOOD);
  skin_limb(crate - 900, y - 330, 330, crate + 900, y - 330, 330, SKIN_WOOD);
  skin_layer = 2;
  draw_cup(crate - 550, y - 2200, SKIN_BONE);
  draw_cup(crate + 600, y - 2200, C_CLOTH + 2);
  skin_close(0);
  skin_open();
  draw_lantern(x + (LANTERN_AT << 8), y);
  skin_close(0);
  skin_open();
  draw_chair(x, y);
  skin_close(0);
  if (lit){
    int waver = num_sin(play.time * 21) + num_sin(play.time * 34) >> 7;
    fire_lamp(x + (LANTERN_AT << 8), y - 2600, 44, HUE_CARBON, (900 + waver) * lit >> 8);
  }
}

/* It has been drawn with the room already, see chair_draw. */
static void no_draw(struct Beast* b){}

/* Nothing that flies strikes it. */
static int never(struct Beast* b, int x, int y, int r){ return 0; }

/* Marl's chair as a kind of creature, so that key E finds it; nothing that flies does. */
void chair_init(void){
  struct Kind* k = chair_kind = beast_kind("marl-chair", 99, 2400, 0, think, no_draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_BOSS;
  k->begin = begin;
  k->use = use;
  k->touches = never;
  k->embers = 0;
  k->motes = 0;
}
