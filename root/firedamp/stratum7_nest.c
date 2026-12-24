/* The deepest place of all, where Marl found the egg. A drop of light falls into the
 * nest every now and then, of another colour every time, and each has its note. The
 * shell still lies there, and he still fits. Main process.
 *
 * Creature of the map that this file knows:
 *
 *   foe x y cradle            the nest, on the floor below that place; the drops fall from the ceiling above
 */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "beast.h"
#include "land.h"
#include "fire.h"
#include "spark.h"
#include "flame.h"
#include "game.h"
#include "sound.h"
#include "stratum7.h"

#define DRIP_EVERY 52                /* ticks from one drop to the next */
#define DRIP_FALLS 13                /* gravity, 1/256 cells a tick */
#define LEAPS 26                     /* ticks for his leap into the shell, and for the one out of it */
#define CURLS 64                     /* ticks in which he turns around in it */
#define LIES 420                     /* ticks he stays in it */
#define RING 6                       /* cells: how tightly he curls up */
#define RING_STEP 25                 /* and by which angle he goes on in a tick: a cell's length */
#define SHELL_WIDE 18                /* cells: half of what is left of it */
#define SHELL_HIGH 26
#define SHELL_DEEP 3                 /* it lies so far above the floor */

/* A tune of eight notes, by hue. */
static unsigned char tune[8] = {0, 4, 2, 7, 4, 5, 2, 3};

static int drip_y;                   /* 1/256 cells: where they come from */
static int drip_hue;                 /* of the one that falls; and its place, or 0 */
static int drip_at;
static int drip_fast;
static int lying;                    /* ticks since he leapt in, or 0 */
static int from_x;
static int from_y;
static int glow;                     /* 0 .. 256: how much of the last drop is still to be seen in it */
static struct Beast* nest;           /* the one there is, or NULL */

/* It lies on the floor; the drops come from the ceiling right above it. */
static void begin(struct Beast* b){
  b->y = land_floor(b->x >> 8, b->y >> 8) << 8;
  int y = (b->y >> 8) - 30;
  while (y > WORLD_RIM && !IS_FIRM(CELL_MAT(world_at(b->x >> 8, y)))) y--;
  drip_y = y + 3 << 8;
  drip_at = 0;
  lying = 0;
  glow = 0;
}

/* He goes round in the shell, his back to its wall, until his tail lies in front of
 * his nose, and sleeps like that. */
static void lie(struct Beast* b){
  lying++;
  play.held = 1;
  int turned = num_clamp(lying - LEAPS, 0, CURLS);
  int a = 768 - (CURLS - turned) * RING_STEP & TURN - 1;
  int x = b->x + (num_cos(a) * RING >> 4);
  int y = b->y - (SHELL_DEEP + 12 << 8) + (num_sin(a) * RING >> 4);
  int k = lying > LIES ? LEAPS - lying + LIES : lying;
  if (k <= 0){
    lying = 0;
    play.held = 0;
    return;
  }
  wick.vx = 0;
  wick.vy = 0;
  wick.run = 0;
  if (k < LEAPS){
    wick.x = from_x + (x - from_x) / LEAPS * k;
    wick.y = from_y + (y - from_y) / LEAPS * k - (num_sin(k * TURN / (2 * LEAPS)) * 20 >> 4);
    return;
  }
  wick.mode = HERO_HOLDS;
  wick.facing = 1;
  hero_follow(&wick, x, y, num_cos(a) >> 4, num_sin(a) >> 4);
  flame_gain(12);
  if (turned < CURLS) return;
  wick.blink = 7;
  if (lying == LEAPS + CURLS + 1){
    sound_sting(STING_FOUND);
    game_note("It still fits.");
  }
  if (lying % 5 == 0) spark_fire(SPARK_EMBER, b->x + num_spread(SHELL_WIDE << 8), b->y - (SHELL_HIGH << 8), 1, 200, 0, -160, lying / 5 % HUES);
}

/* The drops fall as long as he is near enough to hear them. When he lies in there they fall on him. */
static void think(struct Beast* b){
  nest = b;
  if (lying) lie(b);
  glow = num_max(glow - 4, 0);
  if (!game_near(b->x, b->y, 260)) return;
  if (!drip_at && b->age % DRIP_EVERY == 0){
    drip_hue = tune[b->age / DRIP_EVERY % 8];
    drip_at = drip_y;
    drip_fast = 0;
  }
  if (!drip_at) return;
  drip_fast += DRIP_FALLS;
  drip_at += drip_fast;
  if (b->age % 3 == 0) spark_add(SPARK_GLINT, b->x + num_spread(200), drip_at - 700, 0, 60, 22, fire_tone(drip_hue, 5), 1 + SPARK_ADD);
  int bottom = b->y - (SHELL_DEEP + (lying > LEAPS ? 20 : 4) << 8);
  if (drip_at < bottom) return;
  drip_at = 0;
  glow = 256;
  sound_play(SFX_BELL, num_max(170 - b->far / 3, 40), hue_note(drip_hue));
  spark_fire(SPARK_SPARK, b->x, bottom, 9, 560, 0, -300, drip_hue);
  spark_fire(SPARK_EMBER, b->x, bottom, 6, 240, 0, -160, drip_hue);
}

/* With E he leaps in. */
static char* use(struct Beast* b, int now){
  if (lying) return NULL;
  if (now){
    lying = 1;
    from_x = wick.x;
    from_y = wick.y;
    sound_play(SFX_LEAP, 130, 256);
  }
  return "E  curl up";
}

/* ---- Looks ---- */

#define STAVES 7
/* How far up each stave of the shell goes, 256 as far as it is widest: at the back
 * and in front, where one looks into it, and of the other half. */
static short back_rim[STAVES] = {244, 222, 256, 232, 252, 214, 240};
static short front_rim[STAVES] = {190, 158, 176, 142, 166, 186, 204};
static short other_rim[STAVES] = {256, 236, 250, 256, 228, 252, 240};

/* The hues in the order they have in a rainbow. */
static unsigned char bow[8] = {HUE_STRONTIUM, HUE_CARBON, HUE_SODIUM, HUE_COPPER, HUE_CRYOLITE, HUE_SULPHUR, HUE_POTASSIUM, HUE_MAGNESIUM};

/* A wall of the shell. It is made of staves that begin at its lower end (x, y) and
 * bend around to the rim; turned is how it lies. It is pale, and has every colour if
 * one holds it near a flame: a rainbow that wanders over it when the flame does.
 * bright is 1..6, or 0 if there is no flame near. With `inside` the colour of the
 * last drop is thrown on all of it. */
static void draw_wall(int x, int y, int turned, short* rim, int bright, int inside){
  int c = num_cos(turned);
  int s = num_sin(turned);
  int middle = 5 + (num_sin((wick.x - wick.y >> 4) + play.time * (lying > LEAPS ? 7 : 2)) * 9 >> 13);
  for (int i = 0; i < STAVES; i++){
    int side = (2 * i - STAVES + 1) * 256 / STAVES;
    int px = x;
    int py = y;
    int r = 320;
    for (int k = 1; k <= 4; k++){
      int a = rim[i] * k / 4;
      int wide = side * SHELL_WIDE * (num_sin(a) >> 4) >> 8;
      int high = SHELL_HIGH * (4096 - num_cos(a)) >> 4;
      int nx = x + (wide * c + high * s >> 12);
      int ny = y + (wide * s - high * c >> 12);
      int nr = 320 + (num_sin(a) * 400 >> 12);
      int level = bright - (i > 3) - (i > 5) + (i == 1 && k == 3);
      int band = i + k - middle + 4;
      int colour = inside ? SKIN_FIRE(drip_hue, 1 + (glow * 4 >> 8)) : level > 0 && band >= 0 && band < 8 ? SKIN_FIRE(bow[band], num_min(level, 6)) : i + k & 1 ? SKIN_BONE : C_PETAL + 7;
      skin_limb(px, py, r, nx, ny, nr, colour);
      px = nx;
      py = ny;
      r = nr;
    }
  }
}

/* A place in the nest: t runs from -256 at its left end to 256 at its right one. */
static int nest_x(int x, int t){ return x + t * 45; }

/* And its row: the rim is higher than the middle. */
static int nest_y(int y, int t){ return y - 300 - (t * t * 12 >> 8); }

/* Twigs of black glass, woven into a flat bowl. They take the layers from `layer` on. */
static void draw_twigs(int x, int y, int from, int to, int layer){
  for (int i = from; i < to; i++){
    int t0 = i * 149 % 410 - 256;
    int t2 = num_min(t0 + 100 + i * 37 % 70, 270);
    int t1 = (t0 + t2) / 2;
    int y0 = nest_y(y, t0) - i * 53 % 1300 + 350;
    int y1 = nest_y(y, t1) - i * 71 % 700 + 100;
    int y2 = nest_y(y, t2) - i * 97 % 1500 + 350;
    skin_layer = layer + (i - from) * 2;
    skin_limb(nest_x(x, t0), y0, 230, nest_x(x, t1), y1, 330, C_INK + 2);
    skin_limb(nest_x(x, t1), y1, 330, nest_x(x, t2), y2, 230, C_INK + 2);
    skin_layer++;
    skin_limb(nest_x(x, t0), y0 + 50, 130, nest_x(x, t1), y1 + 60, 220, C_INK);
    skin_limb(nest_x(x, t1), y1 + 60, 220, nest_x(x, t2), y2 + 50, 130, C_INK);
  }
}

/* How strongly the shell shimmers, 0 .. 5: more the closer he comes with his flame. */
static int brightness(struct Beast* b){ return lying > LEAPS ? 5 : num_clamp(6 - b->far / 20, 0, 5); }

/* The wall one looks over, and what lies in front of it. */
static void draw_near(struct Beast* b){
  skin_open();
  draw_wall(b->x, b->y - (SHELL_DEEP << 8), 0, front_rim, brightness(b), 0);
  draw_twigs(b->x, b->y, 14, 24, 2);
  skin_close(0);
}

/* The drops, the nest with an apron folded under it, and the back of the shell. Its front follows at once, or after
 * Wick when he lies in it (nest_front). */
static void draw(struct Beast* b){
  int x = b->x;
  int y = b->y;
  if (drip_at && game_near(x, drip_at, 10)){
    skin_open();
    skin_limb(x, drip_at, 420, x, drip_at - 500 - drip_fast / 2, 120, SKIN_FIRE(drip_hue, 5));
    skin_layer = 2;
    skin_ball(x, drip_at + 60, 260, SKIN_FIRE(drip_hue, 7));
    skin_close(0);
    fire_lamp(x, drip_at, 22, drip_hue, 900);
  }
  /* The next one gathers. */
  if (game_near(x, drip_y, 10)){
    int k = (b->age % DRIP_EVERY) * 6;
    int next = tune[(b->age / DRIP_EVERY + 1) % 8];
    skin_open();
    skin_ball(x, drip_y + k, 160 + k, SKIN_FIRE(next, 5));
    skin_close(0);
    fire_lamp(x, drip_y, 12, next, k * 3);
  }
  if (!game_near(x, y, 90)) return;
  skin_open();
  draw_twigs(x, y, 0, 14, 1);
  /* An apron, folded under it, one corner of which hangs over the stones. */
  skin_layer = 30;
  for (int i = 0; i < 5; i++) skin_limb(x - 4600 + i * 2100, y - 700 - (i * 7 % 3) * 170, 640, x - 3100 + i * 2100, y - 600, 700, C_CLOTH + (i & 1));
  skin_limb(x + 5200, y - 700, 560, x + 7600, y - 100, 420, C_CLOTH + 1);
  skin_layer = 31;
  draw_wall(x, y - (SHELL_DEEP << 8), 0, back_rim, num_max(brightness(b) - 2, 0), glow > 40);
  skin_layer = 32;
  draw_wall(x + (64 << 8), y - (15 << 8), 780, other_rim, num_max(brightness(b) - 1, 0), 0);
  skin_close(0);
  if (lying <= LEAPS / 2) draw_near(b);
  if (glow > 20) fire_lamp(x, y - (SHELL_HIGH / 2 << 8), 20 + glow / 10, drip_hue, glow * 5);
  else if (brightness(b)) fire_lamp(x, y - (SHELL_HIGH / 2 << 8), 16, tune[play.time >> 5 & 7], 60 * brightness(b));
}

/* What of the cradle stands before Wick while he lies in it. */
void nest_front(void){
  if (lying > LEAPS / 2 && nest && nest->kind) draw_near(nest);
}

/* Nothing that flies strikes it. */
static int never(struct Beast* b, int x, int y, int r){ return 0; }

/* The cradle as a kind of creature, so that key E finds it. */
void nest_init(void){
  struct Kind* k = beast_kind("cradle", 99, 2600, 0, think, draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_BOSS;
  k->begin = begin;
  k->use = use;
  k->touches = never;
  k->embers = 0;
  k->motes = 0;
}
