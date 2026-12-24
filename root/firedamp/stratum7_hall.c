/* The last hall: a floor of black glass that shows whoever runs on it, eight
 * cold lamps on long chains, and the black sun outside. See stratum7_last.h.
 * Main process.
 *
 * Thing of the map that this file knows:
 *
 *   hall x y w n              the last hall: upper left corner, how wide it is, and the character, counted
 *                             from there, above which the shaft opens; all where he can be, without its walls
 */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "flame.h"
#include "game.h"
#include "sound.h"
#include "teach.h"
#include "thing.h"
#include "stratum7_last.h"

struct Last last;

/* On to another part of the fight, whose time begins now. */
void last_go(int stage){
  last.stage = stage;
  last.time = 0;
}

int hall_in(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  return last.x1 && x > last.x0 - 6 && x < last.x1 + 6 && y > last.top - 6 && y < last.floor + 6;
}

int hall_below(int y){ return (last.floor << 9) - y; }

/* ---- The lamps ---- */

/* Between the openings, cells from the left wall, and how far each hangs down. */
static int lamp_at[HALL_LAMPS] = {22, 96, 158, 226, 292, 470, 534, 604};
static int lamp_low[HALL_LAMPS] = {74, 58, 86, 66, 92, 88, 62, 80};
static int lamp_lit[HALL_LAMPS];     /* 0 .. 256 */
#define HANGS_REACH 16                /* blocks of light: eight of them, more would be too much work */
static int lamps_drunk;

void hall_drunk(int lamps){ lamps_drunk = lamps; }

void hall_lamp(int n, int* x, int* y){
  int swing = num_sin(play.time * 5 + n * 130) * lamp_low[n] / 48 + num_sin(play.time * 17 + n * 77) * (play.shake >> 6) / 4;
  *x = (last.x0 + lamp_at[n] << 8) + swing / 8;
  *y = last.top + lamp_low[n] << 8;
}

/* They go out from the outside inwards. */
static int lamp_is_drunk(int n){ return (n < 4 ? n * 2 : (7 - n) * 2 + 1) < lamps_drunk; }

/* Those that have been drunk go out, slowly and with a puff of dust; all of them burn again when the fight is lost. */
static void tick_lamps(void){
  for (int i = 0; i < HALL_LAMPS; i++){
    int goal = last.stage >= LAST_DAWN || lamp_is_drunk(i) ? 0 : 256;
    if (lamp_lit[i] > 0 && lamp_lit[i] <= 6 && !goal){
      int x;
      int y;
      hall_lamp(i, &x, &y);
      spark_burst(SPARK_DUST, x, y, 9, 260, 0, 40, 40, skin_mix(50, 60, 74, 0), 1);
    }
    lamp_lit[i] = num_toward(lamp_lit[i], goal, 6);
  }
}

/* One lamp on its chain, which sways, and more so when the hall shakes; and its light on the glass. */
static void draw_lamp(int n){
  int x;
  int y;
  hall_lamp(n, &x, &y);
  if (!game_near(x, y, HANGS_REACH * 3)) return;
  int from = last.x0 + lamp_at[n] << 8;
  int low = lamp_low[n];
  if (game_near(x, y, 90)){
    skin_open();
    for (int i = 0; i < low - 4; i += 3) skin_dot(from + (x - from) * i / low, last.top + i << 8, SKIN_IRON);
    /* A drop of glass in an iron claw. */
    skin_limb(x, y - 1300, 400, x, y + 100, 1120, C_INK + 3);
    skin_layer = 2;
    skin_ball(x, y - 1500, 640, SKIN_IRON);
    for (int side = -1; side <= 1; side += 2) for (int k = 0; k < 4; k++) skin_dot(x + side * (700 + k * 130), y - 1300 + k * 270, SKIN_IRON);
    if (lamp_lit[n]){
      skin_ball(x, y + 100, 760 * lamp_lit[n] >> 8, SKIN_FIRE(HUE_DAMP, 5));
      skin_layer = 3;
      skin_ball(x + 60, y, 460 * lamp_lit[n] >> 8, SKIN_FIRE(HUE_DAMP, 7));
    }
    skin_close(0);
  }
  if (!lamp_lit[n]) return;
  int waver = num_sin(play.time * 9 + n * 210) >> 7;
  fire_lamp(x, y, HANGS_REACH, HUE_DAMP, (900 + waver) * lamp_lit[n] >> 8);
  hall_shine(x, HUE_DAMP, lamp_lit[n] / 2);
}

/* ---- The black glass ---- */

#define RINGS 8

/* A ring that spreads on the black glass as if it were water. */
struct Ring {
  int x;                             /* cells */
  int age;
  int strong;                        /* 0: a free place */
};
static struct Ring rings[RINGS];
static int next_ring;

void hall_ring(int x, int strong){
  struct Ring* r = &rings[next_ring];
  next_ring = (next_ring + 1) % RINGS;
  r->x = x >> 8;
  r->age = 0;
  r->strong = strong;
}

void hall_jumps(int strength){
  game_shake(strength);
  if (!flame_shaken()) return;
  sound_play(SFX_LAND, 200, 256);
  teach_keys(KEYS_HOLD, HOLD_SHOWN);
}

/* They grow wider and fainter with every tick. */
static void draw_rings(void){
  for (int i = 0; i < RINGS; i++){
    struct Ring* r = &rings[i];
    if (!r->strong) continue;
    /* A circle on the floor, seen from the side. */
    int wide = 6 + r->age * 3 / 2;
    int faint = r->age + 40 - (r->strong >> 3);
    unsigned tone = shade_dimmed(fire_tone(HUE_DAMP, 7), faint);
    for (int k = 0; k < 24; k++){
      int a = k * TURN / 24 + r->age * 3;
      int x = r->x + (num_cos(a) * wide >> 12);
      if (x < last.x0 || x >= last.x1) continue;
      dark_dot(x, last.floor + 5 + (num_sin(a) * wide >> 15), tone);
      if (r->age > 10) dark_dot(r->x + (num_cos(a) * wide >> 13), last.floor + 5 + (num_sin(a) * wide >> 16), shade_dimmed(tone, 14));
    }
  }
}

void hall_shine(int x, int hue, int strong){
  x >>= 8;
  if (strong < 8 || x < last.x0 || x >= last.x1 || !game_near(x << 8, last.floor << 8, 40)) return;
  for (int k = 0; k < 15; k++){
    int row = last.floor + 2 + k * 4 + (num_sin(play.time * 5 + k * 210) >> 11);
    int sway = num_sin(play.time * 9 + k * 170 + x) * (k + 3) >> 13;
    unsigned tone = shade_dimmed(fire_tone(hue, 5), 56 + k * 4 - (strong >> 2));
    int wide = k < 4 ? 3 : k < 9 ? 2 : 1;
    for (int i = 0; i < wide; i++) dark_dot(x + sway + i * 2 - wide + (k & 1), row, tone);
  }
}

/* The glitter of the black sun's edge comes over the sea and on over the
 * floor. */
#define SUN_X 147                    /* the middle of the disc in the far view */
#define SUN_Y 122
#define SUN_R 33
static void draw_sunpath(void){
  if (last.stage == LAST_HEART || last.stage == LAST_BARE) return;
  int x = scene->view.x + num_clamp(SUN_X - scene->view.far_x, -400, 400);
  int day = last.stage >= LAST_DAWN;
  for (int k = 0; k < 34; k++){
    int row = last.floor + 3 + k * 2;
    int w = 12 + k / 2;
    int at = x + (num_sin(play.time * 3 + k * 377) * w >> 12);
    int beat = num_sin(play.time * 7 + k * 531);
    if (at < last.x0 || at >= last.x1) continue;
    /* By day the glass shows the sun itself, and only the brightest glints are seen on that. */
    if (day && (beat < 2600 || !dawn_bright())) continue;
    unsigned tone = shade_dimmed(fire_tone(day ? HUE_MAGNESIUM : HUE_DAMP, day ? 7 : 6), day ? 0 : 60 + (beat >> 8));
    dark_dot(at, row, tone);
    dark_dot(at + 1, row, tone);
    if (!day) dark_dot(at + 2, row, shade_dimmed(tone, 10));
  }
}

/* What the glass shows of Wick, as long as his reflection is where it
 * belongs. */
static struct Hero image;
static void draw_image(void){
  if (last.stage != LAST_NONE || play.died || !hall_in() || (wick.y >> 8) < last.floor - 110) return;
  hero_mirror_down(&image, &wick, last.floor << 8);
  dark_dress(&image);
  hero_draw(&image);
  fire_lamp(image.x, image.y, 16, HUE_DAMP, 900);
}

/* ---- Waves along the floor ---- */

#define WAVES 10
#define WAVE_SPEED 1100              /* 1/256 cells a tick */
#define WAVE_HIGH 20                 /* cells */

/* A wave of cold along the floor. */
struct Wave {
  int left;                          /* cells it still goes; 0: a free place */
  int x;                             /* 1/256 cells */
  int way;
  int points;
  int age;
};
static struct Wave waves[WAVES];

void hall_wave(int x, int way, int cells, int points){
  int k = 0;
  for (int i = 1; i < WAVES; i++) if (waves[i].left < waves[k].left) k = i;
  waves[k].left = cells;
  waves[k].x = x;
  waves[k].way = way;
  waves[k].points = points;
  waves[k].age = 0;
}

/* They run until they are spent or have reached a wall, and hurt whoever is not high enough above the floor. */
static void tick_waves(void){
  for (int i = 0; i < WAVES; i++){
    struct Wave* w = &waves[i];
    if (!w->left) continue;
    w->age++;
    w->x += w->way * WAVE_SPEED;
    w->left = num_max(w->left - (WAVE_SPEED >> 8), 0);
    if ((w->x >> 8) < last.x0 + 3 || (w->x >> 8) > last.x1 - 3) w->left = 0;
    if (num_abs(wick.x - w->x) < 2400 && (wick.y >> 8) > last.floor - WAVE_HIGH) flame_hurt(w->points, w->x - w->way * 2000, last.floor << 8);
    if (w->age % 2 == 0) spark_add(SPARK_GLINT, w->x + num_spread(900), (last.floor << 8) - num_random(4200), w->way * 200, -90, 18, fire_tone(HUE_DAMP, 5), 1 + SPARK_ADD);
  }
}

/* Four blades one behind the other, the first the highest; they rise and sink again. */
static void draw_waves(void){
  for (int i = 0; i < WAVES; i++){
    struct Wave* w = &waves[i];
    if (!w->left || !game_near(w->x, last.floor << 8, 30)) continue;
    int y = last.floor << 8;
    int part = num_min(num_min(w->age * 40, 256), w->left * 6);
    skin_open();
    for (int k = 0; k < 4; k++){
      int high = (WAVE_HIGH * 256 - k * 1050) * part >> 8;
      int x = w->x - w->way * k * 1100;
      int lean = w->way * (700 - k * 100) + (num_sin(play.time * 40 + k * 300) >> 4);
      skin_layer = 1;
      skin_limb(x, y, 800 - k * 90, x + lean, y - high, 200, SKIN_FIRE(HUE_DAMP, 3));
      skin_layer = 2;
      skin_limb(x, y, 420, x + lean * 3 / 4, y - high * 2 / 3, 130, SKIN_FIRE(HUE_DAMP, 6));
    }
    skin_close(0);
    fire_lamp(w->x, y - 1800, 12, HUE_DAMP, 900 * part >> 8);
  }
}

/* ---- All of it ---- */

/* A new world, which has no such hall until its map says so; all lamps have their light. */
void hall_begin(void){
  last.x1 = 0;
  last.stage = LAST_NONE;
  last.time = 0;
  for (int i = 0; i < HALL_LAMPS; i++) lamp_lit[i] = 256;
  lamps_drunk = 0;
}

/* Reads the hall's size from its line of the map; returns 1 if that is what the thing is. */
int hall_thing(struct Thing* t, int number){
  if (!thing_same(t->kind, "hall")) return 0;
  last.x0 = t->x;
  last.x1 = t->x + (t->value << TILE_SHIFT);
  last.top = t->y;
  last.middle = t->x + (t->more << TILE_SHIFT) + TILE / 2;
  return 1;
}

/* Finds its floor once the world stands. Whoever has won already comes into it by day. */
void bright_hall_enter(void){
  if (!last.x1) return;
  last.floor = land_floor(last.middle, last.top + 100);
  if (!(saved.lamps[play.stratum] & LIT_BOSS)) return;
  last_go(LAST_DAY);
  dawn_stays();
}

/* He has rested, or been put out: before the dawn all of it begins anew, and from then on it is day. */
void hall_rest(void){
  if (last.stage < LAST_DAWN){
    last_go(LAST_NONE);
    dawn_far(0);
  } else if (last.stage == LAST_DAWN){
    /* He has gone back to a lamp while it dawned: when he wakes it is day. */
    last_go(LAST_DAY);
    dawn_stays();
  }
  lamps_drunk = 0;
  for (int i = 0; i < WAVES; i++) waves[i].left = 0;
  for (int i = 0; i < RINGS; i++) rings[i].strong = 0;
}

/* The far view of this hall is the one with the black sun in it, wherever that
 * is seen from elsewhere. */
#define FAR_X -233
#define FAR_Y -103
#define NOT_WIDE 30                  /* cells to either side of Wick in which the mirror shows something else than he is */
void bright_hall_tick(void){
  int below = last.x1 && (wick.y >> 8) > last.top - 8;
  play.far[0] = below ? FAR_X : 0;
  play.far[1] = below ? FAR_Y : 0;
  if (!last.x1) return;
  last.time++;
  tick_lamps();
  tick_waves();
  for (int i = 0; i < RINGS; i++) if (rings[i].strong && ++rings[i].age > 60) rings[i].strong = 0;
  if (hall_in() && (wick.did & DID_LAND) && wick.ny < -200) hall_ring(wick.x, 160);
}

/* Its floor is a mirror, wherever that is in the picture. */
void bright_hall_draw(void){
  if (!last.x1 || !game_near(num_clamp(scene->view.x + SCREEN_W / 2, last.x0, last.x1) << 8, last.floor << 8, 60)) return;
  scene->mirror = last.floor;
  scene->mirror_from = last.x0 - TILE;
  scene->mirror_to = last.x1 + TILE;
  /* By day it is his own picture again, but the fire in it is another's. */
  if (last.stage != LAST_DAWN && (wick.y >> 8) > last.floor - 40){
    scene->mirror_not = wick.x >> 8;
    scene->mirror_wide = last.stage == LAST_DAY ? chair_other(wick.x, NOT_WIDE) : NOT_WIDE;
  }
  scene->mirror_day = last.stage >= LAST_DAWN && dawn_bright();
  draw_sunpath();
  draw_image();
  draw_rings();
  for (int i = 0; i < HALL_LAMPS; i++) draw_lamp(i);
  draw_waves();
}
