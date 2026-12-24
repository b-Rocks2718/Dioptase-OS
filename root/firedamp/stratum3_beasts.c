/* The creatures of the Drowned Cistern: leapers and pikes, jellies, crabs that
 * live in pots, drowned pump men, and the faces in the walls. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "grip.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "flow.h"
#include "game.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "sound.h"
#include "thing.h"
#include "stratum3.h"

/* Moves of the painted creatures, and parts that are left out of some. */
static int leaper_swims;
static int leaper_bites;
static int jelly_swims;
static int crab_walks;
static int crab_hides;
static int crab_snaps;
static int crab_pot;
static int crab_legs;
static int pump_walks;
static int pump_drips;
static int pump_throws;
static int pump_bucket;
static int face_rests;
static int face_spouts;
static int face_jaw;

void cistern_dress(void){
  leaper_swims = act_find("leaper-swims");
  leaper_bites = act_find("leaper-bites");
  jelly_swims = act_find("jelly-swims");
  crab_walks = act_find("crab-walks");
  crab_hides = act_find("crab-hides");
  crab_snaps = act_find("crab-snaps");
  crab_pot = skin_figure("crab-pot");
  crab_legs = skin_figure("crab-leg");
  pump_walks = act_find("pump-walks");
  pump_drips = act_find("pump-drips");
  pump_throws = act_find("pump-throws");
  pump_bucket = skin_figure("pump-bucket");
  face_rests = act_find("face-rests");
  face_spouts = act_find("face-spouts");
  face_jaw = skin_figure("face-jaw");
  skin_tone[C_WATER] = skin_mix(84, 176, 206, 0);
  skin_tone[C_SOFT] = skin_mix(206, 120, 104, 0);
  skin_tone[C_SOFT + 1] = skin_mix(236, 168, 140, 0);
  skin_tone[C_GLASS] = skin_mix(70, 116, 118, 0);
  skin_tone[C_FOAM] = skin_mix(176, 226, 226, 0);
  skin_tone[C_NOSE] = skin_mix(206, 112, 62, 0);
  skin_tone[C_NOSE + 1] = skin_mix(250, 206, 150, 0);
  skin_tone[C_BLOCK] = skin_mix(38, 72, 60, 0);
  skin_tone[C_BLOCK + 1] = skin_mix(54, 72, 52, 0);
  skin_tone[C_GLASS + 1] = skin_mix(200, 240, 236, 0);
}

/* ---- Water around them ---- */

int wet_at(int x, int y){
  int mat = CELL_MAT(world_at(x >> 8, y >> 8));
  return mat == WATER || mat == GLOW;
}

int water_top(int x, int y, int most){
  int cx = x >> 8;
  int cy = y >> 8;
  for (int i = 0; i < most; i++){
    int mat = CELL_MAT(world_at(cx, cy - i - 1));
    if (mat != WATER && mat != GLOW) return cy - i;
  }
  return cy - most;
}

void splash_at(int x, int y, int many, int speed){
  for (int i = 0; i < many; i++)
    spark_add(SPARK_DUST, x + num_spread(1400), y, num_spread(speed / 2), -num_random(speed), 16 + num_random(20), skin_mix(150, 210, 214, 0), 1 + (i % 3 == 0));
}

/* Those that swim push each other aside, so that no two are in the same place. */
#define APART 26                     /* 1/256 cells in a tick, each tick */
static void keep_apart(struct Beast* b, int gap){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (o == b || !o->kind || o->kind->flags & KIND_CALM) continue;
    int dx = b->x - o->x;
    int dy = b->y - o->y;
    if (num_abs(dx) > gap || num_abs(dy) > gap) continue;
    b->vx += dx > 0 || (dx == 0 && i & 1) ? APART : -APART;
    b->vy += dy > 0 ? APART / 2 : -APART / 2;
  }
}

/* Is another of its kind in the way of one that walks, closer than gap? Then it waits:
 * the room of KIND_ROOM is a little less, for those that come too close all the same. */
static int is_blocked(struct Beast* b, int gap){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (o == b || o->kind != b->kind) continue;
    int dx = o->x - b->x;
    int dy = o->y - b->y;
    if (num_abs(dx) > gap || num_abs(dy) > gap) continue;
    if ((-b->ny * (dx >> 4) + b->nx * (dy >> 4)) * b->facing > 0) return 1;
  }
  return 0;
}

/* ---- Leaper, and the pike it can grow into ---- */

/* It follows him under the surface, stands still below him, and leaps. Out of the
 * water it can do nothing but wait for more water.
 * With value 1 it never leaves the water, and it takes the brightest thing in there
 * for the best to eat: that is a burning log rather than Wick, unless he comes close.
 *   a: the row of the surface above it, b: ticks until it may attack again, or on dry
 *   land until it gives up, c: 256 for a leaper, more for a pike, d, f: where something
 *   burns, cells, 0 for nowhere */
#define LEAPER_SWIMS 0
#define LEAPER_LURKS 1
#define LEAPER_LEAPS 2
#define LEAPER_LIES 3
#define LEAPER_RUSHES 4              /* at him, through the water */
#define LURK_TICKS 28
#define LEAP_TICKS 27                /* until its teeth close, as in its move */
#define PIKE_SIZE 500
#define LEAPER_FLOPS 270             /* ticks on dry land until it has no strength left */

/* Both are the same creature; the larger one is a pike. */
static int is_pike(struct Beast* b){ return b->c > 256; }

/* Has it given up? Not in a fight behind bars, where somebody is looking for the last one. */
static int gasps(struct Beast* b){ return b->state == LEAPER_LIES && !b->b && !thing_left(); }

/* A leaper: for its first second it does not attack. */
static void leaper_begin(struct Beast* b){
  b->c = 256;
  b->b = 60;
}

/* A pike is almost twice as large, and takes its time. */
static void pike_begin(struct Beast* b){
  b->c = PIKE_SIZE;
  b->b = 90;
}

/* The direction in which its body lies, length 256: that in which it swims, unless it
 * is about to leap. */
static void lies_along(struct Beast* b, int* ax, int* ay){
  int l = num_length(b->vx, b->vy);
  *ax = b->facing * 256;
  *ay = 0;
  if (b->state == LEAPER_LURKS){
    *ax = b->facing * 233;
    *ay = -107;
  } else if (l > 120 && b->state != LEAPER_LIES){
    *ax = b->vx * 256 / l;
    *ay = b->vy * 256 / l;
  }
}

/* A pike is so long that it would reach into a wall with its head or its tail: it
 * slows down in front of one, and is pushed off along itself. */
#define PIKE_HALF 33                 /* cells, */
#define PIKE_YIELDS 3                /* and in a tick */
static void stay_clear(struct Beast* b){
  int ax;
  int ay;
  lies_along(b, &ax, &ay);
  int ahead = wet_at(b->x + ax * PIKE_HALF, b->y + ay * PIKE_HALF);
  if (!ahead && num_length(b->vx, b->vy) > 200){
    b->vx = b->vx * 3 / 4;
    b->vy = b->vy * 3 / 4;
  }
  if (ahead == wet_at(b->x - ax * PIKE_HALF, b->y - ay * PIKE_HALF)) return;
  b->x += (ahead ? ax : -ax) * PIKE_YIELDS;
  b->y += (ahead ? ay : -ay) * PIKE_YIELDS;
}

/* It can be hit from its head to its tail: three circles along it. */
static int leaper_touches(struct Beast* b, int x, int y, int r){
  int ax;
  int ay;
  int all = r + b->kind->radius;
  lies_along(b, &ax, &ay);
  for (int k = -12; k <= 12; k += 12){
    int dx = num_abs(b->x + (ax * k * b->c >> 8) - x);
    int dy = num_abs(b->y + (ay * k * b->c >> 8) - y);
    if (dx < all && dy < all && num_length(dx, dy) < all) return 1;
  }
  return 0;
}

/* Swim towards a place, but not out of the water. */
static void swim_to(struct Beast* b, int x, int y, int most, int gain){
  int deep = (b->a + (is_pike(b) ? 15 : 9)) << 8;
  int vx = num_clamp((x - b->x) / 18, -most, most);
  int vy = num_clamp((num_max(y, deep) - b->y) / 18, -most, most);
  if (vx && !wet_at(b->x + (vx > 0 ? 4200 : -4200), b->y)) vx = 0;
  beast_fly(b, vx, vy, gain, 1400);
  if (is_pike(b)) stay_clear(b);
  keep_apart(b, is_pike(b) ? 8000 : 5000);
  if (b->y < deep) b->y += num_min(deep - b->y, 220);
  if (num_abs(b->vx) > 60) b->facing = b->vx < 0 ? -1 : 1;
}

/* Its teeth are where it moves to, a bit before its middle. */
static void leaper_bite(struct Beast* b, int points){
  int reach = is_pike(b) ? 6200 : 2600;
  int l = num_length(b->vx, b->vy) + 1;
  beast_strike(b->x + b->vx * reach / l, b->y + b->vy * reach / l, is_pike(b) ? 4400 : 2000, points);
}

/* Is there something at a place (cells) that goes on burning, like wood? A flame alone
 * is no bait. */
static int burns_at(int x, int y){
  int mat = CELL_MAT(world_at(x, y));
  return mat == BURNING || mat == COKE;
}

/* Look for a fire under water, in a few places at a time. */
#define LURE_WIDE 230                /* cells to both sides */
#define LURE_HIGH 110
#define LURE_CLOSE 36                /* so close it sees that Wick is worth more */
#define PIKE_ROAMS 74000             /* 1/256 cells: it does not go further from its home */
static void look_for_lure(struct Beast* b){
  if (b->d && (burns_at(b->d, b->f) || b->age % 12)) return;
  int was_x = b->d;
  int was_y = b->f;
  b->d = 0;
  for (int i = 0; i < 14; i++){
    /* Where it was; or around Wick, who lights such things; or anywhere. */
    int near = was_x || (i & 1);
    int lx = (was_x ? was_x : near ? wick.x >> 8 : b->x >> 8) + num_spread(was_x ? 24 : near ? 90 : LURE_WIDE);
    int ly = (was_x ? was_y : near ? wick.y >> 8 : b->y >> 8) + num_spread(was_x ? 16 : near ? 60 : LURE_HIGH);
    if (!burns_at(lx, ly)) continue;
    b->d = lx;
    b->f = ly;
    return;
  }
}

/* What it does, state by state: in the air, on dry land, and in the water, where it
 * goes for the bait, swims below him, or attacks. */
static void leaper_think(struct Beast* b){
  int wet = wet_at(b->x, b->y);
  int size = b->c;
  if (b->b > 0) b->b--;
  if (wet && b->age % 4 == 0) b->a = water_top(b->x, b->y, 120);
  if (b->state == LEAPER_LEAPS){
    int fell = beast_fall(b, 1500, 1);
    if (b->timer > 12 && b->timer < 36) leaper_bite(b, is_pike(b) ? 16 : 11);
    if (b->timer % 3 == 0) spark_add(SPARK_DUST, b->x, b->y, b->vx / 4, b->vy / 4, 20, skin_mix(150, 210, 214, 0), 1);
    if (b->vy > 0 && wet_at(b->x, b->y)){
      splash_at(b->x, b->y, 12, 900);
      sound_play(SFX_SPLASH, num_max(20, 200 - b->far), 230);
      b->vx /= 2;
      b->vy /= 3;
      b->b = 70 + num_random(60);
      beast_go(b, LEAPER_SWIMS);
    } else if (fell && b->timer > 6){
      sound_play(SFX_SQUISH, num_max(20, 170 - b->far), 250);
      b->b = LEAPER_FLOPS;
      beast_go(b, LEAPER_LIES);
    }
    return;
  }
  if (b->state == LEAPER_LIES){
    if (wet){
      b->b = 50;
      beast_go(b, LEAPER_SWIMS);
      return;
    }
    int down = beast_fall(b, 1200, 1) || b->vy == 0;
    if (!down) return;
    b->vx = b->vx * 3 / 4;
    b->vy = 0;
    if (gasps(b)){
      b->sees = 0;                   /* nobody needs to mind it any more */
      return;
    }
    if (b->timer < 22 + (b->age & 15)) return;
    /* It flops, towards water if there is some close by. */
    int way = num_random(2) ? 1 : -1;
    for (int k = 1; k < 8; k++) for (int s = -1; s <= 1; s += 2) if (wet_at(b->x + s * k * 4096, b->y + 3000)) way = s;
    b->facing = way;
    b->vx = way * (150 + num_random(170));
    b->vy = -280 - num_random(260);
    b->y -= 300;
    b->timer = 0;
    if (b->far < 160) sound_play(SFX_SQUISH, 90, 330 + num_random(60));
    return;
  }
  if (!wet){
    /* The water has gone away under it. */
    b->vy = num_max(b->vy, 0);
    beast_go(b, LEAPER_LEAPS);
    b->timer = 40;
    return;
  }
  if (b->e && b->age % 2 == 0) look_for_lure(b);
  int lured = b->d && b->far > LURE_CLOSE;
  int dx = (lured ? b->d << 8 : wick.x) - b->x;
  int dy = (lured ? b->f << 8 : wick.y) - b->y;
  int near = b->far < 190 && !play.died && (!b->e || num_abs(wick.x - b->home_x) < PIKE_ROAMS);
  if (lured && b->state == LEAPER_SWIMS){
    /* Around it, and at it. */
    swim_to(b, (b->d << 8) + num_sin(b->age * 5) * 3, (b->f << 8) + num_cos(b->age * 5), 420, 24);
    if (b->b || num_length(num_clamp(dx, -30000, 30000), num_clamp(dy, -30000, 30000)) > 20000) return;
    beast_go(b, LEAPER_RUSHES);
  } else if (b->state == LEAPER_SWIMS){
    int swims = wick.wet > 4;
    if (near && swims && b->sees) swim_to(b, wick.x - b->facing * 9000, wick.y, 400, 26);
    else if (near && dy < 0) swim_to(b, wick.x + (num_sin(b->age * 7) << 2), (b->a + 16) << 8, 520, 30);
    else swim_to(b, b->home_x + num_sin(b->age * 2 + b->home_x) * 5, b->home_y, 260, 12);
    if (!near || b->b) return;
    if (swims && b->sees && b->far < 100){
      sound_play(SFX_WARN, 150, 330);
      beast_go(b, LEAPER_RUSHES);
    } else if (!b->e && !swims && b->sees && num_abs(dx) < 22000 && dy < 0 && dy > -26000 && b->y - (b->a << 8) < 8000){
      sound_play(SFX_WARN, 170, 300);
      beast_go(b, LEAPER_LURKS);
    }
  } else if (b->state == LEAPER_LURKS){
    /* Its fin shows, and the water boils. */
    swim_to(b, b->x + dx / 3, b->a << 8, 260, 40);
    if (dx) b->facing = dx < 0 ? -1 : 1;
    spark_add(SPARK_DUST, b->x + num_spread(1800), b->a << 8, num_spread(160), -120 - num_random(260), 14 + num_random(12), skin_mix(190, 236, 236, 0), 1 + (b->timer & 1));
    if (b->timer < LURK_TICKS * size / 300 + 4) return;
    beast_lob(b, 46, LEAP_TICKS, &b->vx, &b->vy);
    b->vx = num_clamp(b->vx, -1000, 1000);
    b->vy = num_clamp(b->vy, -1500, -560);
    b->facing = b->vx < 0 ? -1 : 1;
    b->y = (b->a - 2) << 8;
    splash_at(b->x, b->y, is_pike(b) ? 26 : 12, 1000);
    sound_play(SFX_SPLASH, 220, is_pike(b) ? 150 : 250);
    beast_go(b, LEAPER_LEAPS);
  } else {
    /* It draws back, and shoots forward. */
    if (b->timer < 20){
      swim_to(b, b->x - dx / 4, b->y - dy / 8, 200, 30);
      b->facing = dx < 0 ? -1 : 1;
    } else if (b->timer == 20){
      int l = num_length(num_clamp(dx, -30000, 30000), num_clamp(dy, -30000, 30000)) + 1;
      b->vx = num_clamp(dx, -30000, 30000) * 900 / l;
      b->vy = num_clamp(dy, -30000, 30000) * 900 / l;
      sound_play(SFX_DASH, 120, 200);
    } else if (b->timer < 38){
      beast_fly(b, b->vx, b->vy, 0, 1400);
      if (is_pike(b)) stay_clear(b);
      if (!wet_at(b->x, b->y)) b->y += 500;
      leaper_bite(b, is_pike(b) ? 16 : 10);
      if (b->timer % 2 == 0) spark_add(SPARK_GLINT, b->x, b->y, 0, -60, 16, skin_mix(120, 190, 200, 0), 1);
    } else {
      b->b = 90 + num_random(50);
      beast_go(b, LEAPER_SWIMS);
    }
  }
}

/* On land they are easy prey; a pike has scales. */
#define PIKE_MOST 24
static int leaper_struck(struct Beast* b, int points, int hue, int x, int y){
  if (is_pike(b)) points = num_min(points, PIKE_MOST);
  return b->state == LEAPER_LIES ? points * 2 : points;
}

/* On dry land it can be looked at in peace. */
static char* leaper_use(struct Beast* b, int now){
  return b->state == LEAPER_LIES ? thing_tells(b, now, NULL, "All teeth, and on dry land. There is nobody here it could bite now.") : NULL;
}

/* It points where it moves, with its mouth open when it attacks. On dry land it wriggles, and at last only gasps, and is as
 * pale as something that does no harm. */
#define STRANDED_TINT (TONE(30, 24, 20) << 2)
static void leaper_draw(struct Beast* b){
  int left = b->facing < 0;
  int bites = b->state == LEAPER_LEAPS || b->state == LEAPER_RUSHES;
  int angle = 0;
  if (num_length(b->vx, b->vy) > 120 && b->state != LEAPER_LIES) angle = num_angle(b->vx, b->vy) - (left ? TURN / 2 : 0);
  if (b->state == LEAPER_LURKS) angle = left ? 70 : -70;
  if (b->state == LEAPER_LIES) angle = (left ? 1 : -1) * (gasps(b) ? num_sin(b->age * 14) / 300 : num_sin(b->timer * 60) / 60);
  int size = b->c;
  skin_open();
  if (b->state == LEAPER_LIES) skin_tint = STRANDED_TINT;
  if (b->state == LEAPER_LIES) act_draw(leaper_swims, gasps(b) ? b->age / 3 : b->age * 2, b->x, b->y, angle, left, size);
  else if (bites && b->timer < 46) act_draw(leaper_bites, b->state == LEAPER_RUSHES ? b->timer + 4 : b->timer, b->x, b->y, angle, left, size);
  else act_draw(leaper_swims, b->age, b->x, b->y, angle, left, size);
  skin_close(b->flash);
  if (is_pike(b)) fire_lamp(b->x + b->facing * 3000, b->y - 1500, 9, HUE_CRYOLITE, 300);
}

/* ---- Jelly ---- */

/* It drifts through the water like a slow heart, and what touches it, or comes
 * too close when it is full, gets a shock. Copper fire runs from it to everything
 * in the water around. Two small ones are left of a large one.
 *   a: ticks since its last shock, b: the row of the surface above it, c: its
 *   size, 256 for a large one, d: ticks until it passes green fire on */
#define JELLY_PASSES 5
#define JELLY_DRIFTS 0
#define JELLY_FILLS 1                /* it is about to shock */
#define JELLY_FILL_TICKS 40
#define JELLY_REACH 44               /* cells */
#define JELLY_SMALL 150
#define JELLY_MINDS 76               /* cells: one that is farther away is no fight, it only drifts */

/* A large one: the small ones come from jelly_dies. */
static void jelly_begin(struct Beast* b){
  b->c = 256;
}

/* Lightning in the water: harm for everything in it that is close. */
static void shock(struct Beast* b, int points, int reach){
  sound_play(SFX_ZAP, 230, 200 + num_random(60));
  for (int i = 0; i < 26; i++){
    int a = i * TURN / 26 + num_random(30);
    int r = num_random(reach << 8);
    int x = b->x + (num_cos(a) >> 4) * (r >> 4) / 16;
    int y = b->y + (num_sin(a) >> 4) * (r >> 4) / 16;
    if (wet_at(x, y)) spark_add(SPARK_GLINT, x, y, num_spread(200), num_spread(200), 8 + num_random(12), fire_tone(HUE_COPPER, 5 + (i & 1)), 2 + SPARK_ADD);
  }
  globes_shocked(b->x, b->y, 36000);
  if (wick.wet > 2 && beast_strike(b->x, b->y, reach << 8, points)) game_flash(50);
}

/* It passes the green fire on to all that swims, and other jellies do the same a
 * moment later. */
static void pass_on(struct Beast* b){
  b->a = 0;
  shock(b, 6, JELLY_REACH);
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (!o->kind || o == b || (o->kind->flags & KIND_CALM) || !wet_at(o->x, o->y)) continue;
    int dx = num_clamp(o->x - b->x, -30000, 30000);
    int dy = num_clamp(o->y - b->y, -30000, 30000);
    if (num_length(dx, dy) > 28000) continue;
    for (int k = 1; k < 8; k++) spark_add(SPARK_GLINT, b->x + dx * k / 8 + num_spread(700), b->y + dy * k / 8 + num_spread(700), 0, 0, 10 + num_random(8), fire_tone(HUE_COPPER, 6), 2 + SPARK_ADD);
    beast_harm(o, 12, HUE_COPPER, o->x, o->y, 0, 0);
  }
}

/* It rises with every beat, towards him if he swims close by, and sinks in between. If
 * he is too close it stops, fills itself for two thirds of a second, and shocks. */
static void jelly_think(struct Beast* b){
  int beat = b->age % 61;            /* its move: at 20 the bell closes */
  if (b->d && --b->d == 0) pass_on(b);
  int vx = 0;
  int vy = 46;
  if (b->far > JELLY_MINDS) b->sees = 0;
  if (b->state == JELLY_FILLS){
    beast_fly(b, 0, 0, 14, 1500);
    if (b->timer < JELLY_FILL_TICKS) return;
    shock(b, 10, JELLY_REACH * b->c >> 8);
    b->a = 0;
    beast_go(b, JELLY_DRIFTS);
    return;
  }
  b->a++;
  if (!wet_at(b->x, b->y)){
    /* On dry land it is a puddle with eyes for the water. */
    beast_fall(b, 1200, 1);
    b->vx = b->vx * 7 / 8;
    return;
  }
  int top = b->age % 5 == 0 || !b->b ? water_top(b->x, b->y, 60) : b->b;
  b->b = top;
  if (beat > 19 && beat < 34){
    vy = -300;
    vx = b->far < 150 && wick.wet > 2 ? num_clamp((wick.x - b->x) >> 5, -220, 220) : num_clamp((b->home_x - b->x) >> 5, -160, 160) + num_sin(b->home_y + b->age) / 40;
    if (b->far < 150 && wick.y > b->y && wick.wet > 2) vy = -60;
  } else if (b->y > b->home_y + 9000 && b->far > 60) vy = -90;
  if (b->y < (top + 14) << 8) vy = num_max(vy, 80);
  beast_fly(b, vx, vy, beat > 19 && beat < 34 ? 30 : 9, 1700);
  keep_apart(b, 5600);
  if (wick.wet > 2 && b->far < JELLY_REACH * b->c / 300 && b->a > 100 && b->sees){
    sound_play(SFX_WARN, 140, 420);
    beast_go(b, JELLY_FILLS);
  }
}

/* Green fire that falls into the water above it runs down to it. */
#define JELLY_WIDE 9500              /* 1/256 cells to both sides */
#define JELLY_DEEP 80                /* cells below the surface at most */
#define JELLY_BODY 3800              /* the bell and the first of its arms, which hang from there: */
#define JELLY_RISE 1800              /* so far above its middle, for a large one */
static int jelly_radius(struct Beast* b){ return JELLY_BODY * b->c >> 8; }

/* Its body, or the surface of the water above it: what may come of that is up to
 * jelly_struck. */
static int jelly_touches(struct Beast* b, int x, int y, int r){
  int dx = num_abs(b->x - x);
  int dy = num_abs(b->y - (JELLY_RISE * b->c >> 8) - y);
  int all = r + jelly_radius(b);
  if (dx < all && dy < all && num_length(dx, dy) < all) return 1;
  int top = b->b << 8;
  return dx < JELLY_WIDE && num_abs(y - top) < 1300 && b->y - top < JELLY_DEEP << 8 && b->y > top && r < 3000;
}

/* Through the surface only green fire gets to it. And that it passes on a moment
 * later, unless it has just done so. */
static int jelly_struck(struct Beast* b, int points, int hue, int x, int y){
  int close = num_abs(b->y - y) < jelly_radius(b) + 3000;
  if (!close && hue != HUE_COPPER) return 0;
  if (hue == HUE_COPPER && b->a >= 20 && !b->d && wet_at(b->x, b->y)) b->d = JELLY_PASSES;
  return points;
}

/* Two small ones are left of a large one, and drift apart. */
static void jelly_dies(struct Beast* b){
  splash_at(b->x, b->y, 14, 500);
  sound_play(SFX_SQUISH, 230, 300);
  if (b->c < 256) return;
  for (int s = -1; s <= 1; s += 2){
    struct Beast* o = beast_spawn("jelly", b->x + s * 2600, b->y);
    if (!o) return;
    o->c = JELLY_SMALL;
    o->life = 12;
    o->most = 12;
    o->vx = s * 420;
    o->home_x = b->home_x + s * 9000;
    o->home_y = b->home_y;
  }
}

/* It swells and flickers before it shocks, and lies flat on dry land. */
static void jelly_draw(struct Beast* b){
  int fills = b->state == JELLY_FILLS;
  int size = b->c + (fills ? num_min(b->timer, 40) * 2 : 0);
  int dry = !wet_at(b->x, b->y) && b->vy == 0;
  skin_open();
  if (fills && b->timer & 2) skin_tint = TONE(6, 24, 18) << 2;
  if (dry) act_squash(330, 130);
  act_draw(jelly_swims, fills ? 12 : b->age, b->x, b->y, num_clamp(b->vx / 6, -90, 90), 0, size);
  skin_close(b->flash);
  fire_lamp(b->x, b->y, fills ? 20 : 13, fills ? HUE_COPPER : HUE_CRYOLITE, fills ? 500 + b->timer * 12 : 380 + (num_sin(b->age * 17) >> 6));
}

/* ---- Pot crab ---- */

/* Fire does little to its pot; what is hit on a wall or ceiling lets go, and from
 * high enough the pot breaks. Without it, it runs, until it is out of breath, and it does
 * not live long: nobody has to look for it under water before the bars go up. When he is
 * below it, it rattles and lets itself fall on him: whoever steps aside in time gets the
 * pot broken.
 *   a: what the pot still stands, or below 0 for how many ticks it has done without,
 *   b: how fast it was when it fell, d: it comes out of the air, and that first fall
 *   leaves the pot whole */
#define CRAB_WALKS 0
#define CRAB_SNAPS 1
#define CRAB_HIDES 2
#define CRAB_FALLS 3
#define CRAB_AIMS 4
#define CRAB_RIDE 1700
#define CRAB_WIDE 10400              /* how close it comes to another one, */
#define CRAB_NEAR 34                 /* and to Wick, cells: where its claw reaches him */
#define CRAB_DROPS 28                /* ticks: that long it rattles before */
#define CRAB_ABOVE 13                /* cells to either side in which he is below it */
#define POT_LIFE 34
#define POT_BREAKS 1150              /* speed: a fall of some five characters */
#define NAKED_RUNS 200               /* ticks without its pot until it is out of breath, */
#define NAKED_LASTS 460              /* and until it is dead */

/* With a whole pot, on the closest surface, above rather than below. */
static void crab_begin(struct Beast* b){
  b->a = POT_LIFE;
  int up = grip_ray(b->x, b->y, 0, -256, 60);
  int down = grip_ray(b->x, b->y, 0, 256, 60);
  if (up >= 0 && (down < 0 || up <= down)){
    b->y -= up - CRAB_RIDE;
    b->ny = 256;
  } else if (down >= 0) b->y += down - CRAB_RIDE;
  else b->d = 1;
}

/* Its pot falls to pieces. What is left has little life, and is dazed for a moment
 * before it runs. */
static void pot_breaks(struct Beast* b){
  b->a = 0;
  sound_play(SFX_GLASS, 230, 170);
  sound_play(SFX_CRUMBLE, 180, 330);
  for (int i = 0; i < 26; i++) spark_carry(b->x + num_spread(2600), b->y + b->ny * 8 + num_spread(1800), num_spread(500) + b->nx, -num_random(500), sim_fresh(RUBBLE, num_random(1 << 30)));
  b->life = num_min(b->life, 9);
  b->stun = 24;
  beast_go(b, CRAB_WALKS);
}

/* What it does, state by state. Whoever runs into its pot is hurt by that, and more by
 * one that falls. */
static void crab_think(struct Beast* b){
  int naked = b->a <= 0;
  if (naked && --b->a < -NAKED_LASTS){
    beast_harm(b, 9999, HUES, b->x, b->y, 0, 0);
    return;
  }
  if (naked) b->sees = 0;            /* that is no fight any more */
  int spent = b->a < -NAKED_RUNS;
  if (!naked && b->far < 40) beast_strike(b->x + b->nx * 7, b->y + b->ny * 7, 2900, b->state == CRAB_FALLS ? 13 : 8);
  if (b->state == CRAB_AIMS){
    if (b->timer % 5 == 0){
      sound_play(SFX_CLANG, num_max(20, 190 - b->far), 400 + b->timer * 5);
      spark_burst(SPARK_DUST, b->x, b->y - b->ny * 6, 2, 200, 0, 60, 30, skin_mix(130, 124, 110, 0), 1);
    }
    if (b->timer < CRAB_DROPS) return;
    b->b = 0;
    b->vx = 0;
    b->vy = 300;
    beast_go(b, CRAB_FALLS);
    return;
  }
  if (b->state == CRAB_FALLS){
    b->b = num_max(b->b, b->vy);
    if (!beast_fall(b, CRAB_RIDE, 1) || b->timer < 4) return;
    sound_play(SFX_LAND, num_max(20, 220 - b->far), 200);
    int breaks = b->b >= POT_BREAKS && !naked && !b->d;
    b->b = 0;
    b->d = 0;
    beast_go(b, CRAB_WALKS);
    if (breaks) pot_breaks(b);
    return;
  }
  if (b->state == CRAB_HIDES){
    if (b->timer > 60) beast_go(b, CRAB_WALKS);
    return;
  }
  if (b->state == CRAB_SNAPS){
    if (b->timer == 30){
      int tx = -b->ny * b->facing;
      int ty = b->nx * b->facing;
      sound_play(SFX_CLANG, 150, 420);
      beast_strike(b->x + tx * 30 + b->nx * 9, b->y + ty * 30 + b->ny * 9, 2900, 13);
    }
    if (b->timer > 49) beast_go(b, CRAB_WALKS);
    return;
  }
  /* A naked one runs away from him. */
  if (b->timer % 20 == 1){
    beast_toward(b);
    if (naked) b->facing = -b->facing;
  }
  if (!naked && b->ny > 200 && b->sees && b->timer > 50 && num_abs(wick.x - b->x) >> 8 < CRAB_ABOVE && wick.y > b->y + (44 << 8)){
    sound_play(SFX_WARN, 190, 250);
    beast_go(b, CRAB_AIMS);
    return;
  }
  /* It wants him where its claw reaches: from somebody closer than that it goes back a little. */
  int near = !naked && b->sees && b->far < CRAB_NEAR;
  int back = near && b->far < CRAB_NEAR - 8;
  int speed = naked ? 420 : b->sees && !back ? 250 : 150;
  if (back) b->facing = -b->facing;
  int stays = spent || b->far > 220 || (near && !back) || is_blocked(b, CRAB_WIDE);
  int holds = stays || beast_crawl(b, CRAB_RIDE, speed);
  if (back) b->facing = -b->facing;
  if (!holds){
    b->b = 0;
    beast_go(b, CRAB_FALLS);
    return;
  }
  if (!stays) b->c += speed;
  if (b->age % 14 == 0 && b->far < 120 && !spent) sound_play(SFX_SKITTER, 70, 230);
  if (b->age % 22 == 0 && spent) spark_add(SPARK_DUST, b->x + b->nx * 9, b->y + b->ny * 9, num_spread(60), -120, 26, skin_mix(170, 190, 180, 0), 1);
  if (!naked && b->sees && b->far < 50 && b->timer > 36){
    sound_play(SFX_WARN, 170, 250);
    beast_toward(b);
    beast_go(b, CRAB_SNAPS);
  }
}

/* Its pot takes most of it, and only strong blows and sodium wear that down. When it
 * walks on the floor it hides after a hit, anywhere else it falls. It always feels a
 * little: what does nothing at all sounds like that (spit.c). */
static int crab_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->a <= 0) return points;
  int hard = points >= 14 || hue == HUE_SODIUM || hue >= HUES;
  if (hard) b->a -= points;
  if (points > 2 && b->state != CRAB_FALLS){
    /* On a wall, or upside down, it needs all its legs. */
    if (b->ny > -150){
      b->x += b->nx * 5;
      b->y += b->ny * 5;
      b->vx = b->nx;
      b->vy = 0;
      b->b = 0;
      beast_go(b, CRAB_FALLS);
    } else if (b->state != CRAB_HIDES) beast_go(b, CRAB_HIDES);
    if (!hard) sound_play(SFX_CLANG, 90, 380 + num_random(60));
  }
  if (b->a <= 0) pot_breaks(b);
  return hard ? 1 : (points + 3) / 5;
}

/* Its pot, or without one what was in it, both above what it walks on. */
static int crab_touches(struct Beast* b, int x, int y, int r){
  int has = b->a > 0;                /* its pot, which stands high above it */
  int dx = num_abs(b->x + b->nx * (has ? 10 : 7) - x);
  int dy = num_abs(b->y + b->ny * (has ? 10 : 7) - y);
  int all = r + (has ? 4000 : 2300);
  return dx < all && dy < all && num_length(dx, dy) < all;
}

/* It leans as its surface does, and rolls over when it falls. */
static void crab_draw(struct Beast* b){
  int falls = b->state == CRAB_FALLS;
  int angle = falls ? b->timer * 14 * b->facing : num_angle(b->nx, b->ny) - TURN * 3 / 4;
  int left = b->facing < 0;
  int x = b->x - (b->nx * CRAB_RIDE >> 8);
  int y = b->y - (b->ny * CRAB_RIDE >> 8);
  if (falls){
    x = b->x;
    y = b->y + 1700;
  }
  if (b->state == CRAB_AIMS) x += num_sin(b->timer * 260) >> 4;
  skin_open();
  if (b->a <= 0) act_swap(crab_pot, -1);
  if (b->state == CRAB_SNAPS) act_draw(crab_snaps, b->timer, x, y, angle, left, 256);
  else if (b->state == CRAB_HIDES || falls) act_draw(crab_hides, b->state == CRAB_HIDES && b->timer > 48 ? 60 - b->timer : b->timer, x, y, angle, left, 256);
  else act_draw(crab_walks, b->c >> 8, x, y, angle, left, 256);
  if (b->a <= 0){
    /* What it hides in there is not much. */
    skin_layer = 2;
    skin_ball(b->x + b->nx * 4, b->y + b->ny * 4, 1500, C_SOFT);
    skin_ball(b->x + b->nx * 7 - b->ny * 2 * b->facing, b->y + b->ny * 7 + b->nx * 2 * b->facing, 1000, C_SOFT + 1);
  }
  skin_close(b->flash);
}

/* ---- Drowned pump man ---- */

/* He goes where something burns and puts it out, and then he does it again. As long as there is water in his bucket he puts
 * out himself as well, and fire does little to him. When he has thrown it he burns like anybody else; he runs about with
 * that, and the next bucket is for himself. And with each third of his life his coat tears: he spills what he has, and
 * from then on water runs out of there.
 *   a: ticks until the water he has thrown is there, b: how far he has walked,
 *   c, d: where his fire is, cells, 0 for none, f: how large he is, 256 for a man */
#define PUMP_WALKS 0
#define PUMP_THROWS 1
#define PUMP_DRIPS 2
#define PUMP_FALLS 3
#define PUMP_RIDE 1500
#define PUMP_HIP 3364                /* from there to his hip */
#define PUMP_POST 23000              /* how far he goes from it */
#define PUMP_WIDE 13000              /* how close he comes to another one */
#define PUMP_TIPS 24                 /* tick of his move at which the water leaves the bucket */
#define PUMP_HIGH 62                 /* cells from his boots to the top of his helmet */
#define PUMP_SEEKS 144               /* cells: how far beside his place he looks for room for all of that */

#define PUMP_STEP 40                 /* and how much lower the floor may be there */
#define PUMP_SMALL 188               /* of 256: an apprentice, who fits under a roof three characters high */
#define PUMP_FETCHES 80              /* ticks until his bucket is full again */
#define PUMP_BURNS 130               /* ticks for which he burns after a hit */
#define PUMP_RUNS 430                /* 1/256 cells in a tick, when he does */
#define PUMP_TURNS 26                /* ticks to one side, and then to the other */

/* How far to one side there is room for all of him, from boots to helmet; PUMP_SEEKS
 * if there is none before the next wall or abyss. */
static int room_beside(struct Beast* b, int side){
  int from = (b->y >> 8) - 16;
  int most = land_floor(b->x >> 8, from) + PUMP_STEP;
  for (int off = 0; off < PUMP_SEEKS; off += 8){
    int x = b->x + (side * off << 8);
    int floor = land_floor(x >> 8, from);
    if (grip_firm(x, b->y) || floor > most) break;
    if (grip_ray(x, floor - 3 << 8, 0, -256, PUMP_HIGH) < 0) return off;
  }
  return PUMP_SEEKS;
}

/* He stands on the floor below his place on the map, or beside that, if his head would
 * be in the roof there: not every map has been made for somebody of his size. If there is
 * no room beside it either, this is an apprentice. */
static void pump_begin(struct Beast* b){
  int left = room_beside(b, -1);
  int right = room_beside(b, 1);
  b->f = num_min(left, right) < PUMP_SEEKS ? 256 : PUMP_SMALL;
  if (b->f == 256) b->x += left < right ? -left << 8 : right << 8;
  b->home_x = b->x;
  b->y = (land_floor(b->x >> 8, (b->y >> 8) - 16) << 8) - PUMP_RIDE;
}

/* The row, in 1/256 cells, of what is so far above the hip of a grown one. */
static int pump_row(struct Beast* b, int above){ return b->y + PUMP_RIDE - (PUMP_RIDE + PUMP_HIP + above) * b->f / 256; }

/* Something that burns near his post, looked for in a few places at a time. */
static void look_for_fire(struct Beast* b){
  if (b->c){
    int mat = CELL_MAT(world_at(b->c, b->d));
    if (mat == FLAME || mat == BURNING || mat == COKE) return;
    if (b->age % 16) return;
    b->c = 0;
  }
  if (candle_near(b->home_x, b->home_y, (PUMP_POST >> 8) + 40, &b->c, &b->d)) return;
  for (int i = 0; i < 14; i++){
    int x = (b->x >> 8) + num_spread(150);
    int y = (b->y >> 8) + 4 - num_random(70);
    int mat = CELL_MAT(world_at(x, y));
    if ((mat != BURNING && mat != COKE) || num_abs((x << 8) - b->home_x) > PUMP_POST + 8000) continue;
    b->c = x;
    b->d = y;
    return;
  }
}

/* Has he nothing left to put out a fire with? */
static int is_empty(struct Beast* b){ return b->state == PUMP_DRIPS || (b->state == PUMP_THROWS && b->timer >= PUMP_TIPS); }

/* How often his coat has torn when he has so much life left: at two thirds, and at one. */
static int tears(struct Beast* b, int life){ return life * 3 > b->most * 2 ? 0 : life * 3 > b->most ? 1 : 2; }

/* A step to where he faces. Returns 0 if he stays: somebody is in his way, or he has looked where he steps and does not
 * like it, or it is not flat there, and he turns round. He may have fallen then. */
static int pump_step(struct Beast* b, int speed){
  int was_x = b->x;
  int was_y = b->y;
  if (is_blocked(b, PUMP_WIDE) || grip_ray(b->x + b->facing * 2600, b->y, 0, 256, 20) < 0) return 0;
  if (!beast_crawl(b, PUMP_RIDE, speed)){
    beast_go(b, PUMP_FALLS);
    return 0;
  }
  if (b->ny > -170){
    b->x = was_x;
    b->y = was_y;
    b->nx = 0;
    b->ny = -256;
    b->facing = -b->facing;
    b->home_x = b->x;
    return 0;
  }
  b->b += speed;
  if (b->age % 24 == 0) sound_play(SFX_SQUISH, num_max(10, 110 - b->far), 130);
  return 1;
}

/* With an empty bucket: he stands and drips, or runs to and fro if he burns, until there is water in it again. */
static void pump_fetches(struct Beast* b){
  b->e = 0;
  if (b->burning){
    if (b->timer % PUMP_TURNS == 1) b->facing = -b->facing;
    b->e = pump_step(b, PUMP_RUNS);
    if (b->state != PUMP_DRIPS) return;
  } else if (b->timer % 9 == 0) spark_add(SPARK_DUST, b->x + b->facing * 14 * b->f, pump_row(b, -1800), 0, 260, 14, skin_mix(130, 200, 210, 0), 1);
  if (b->timer <= PUMP_FETCHES) return;
  if (b->burning){
    /* The first one is for himself. */
    b->burning = 0;
    splash_at(b->x, pump_row(b, 9000), 24, 700);
    scene_edit(EDIT_POUR, b->x >> 8, pump_row(b, 6000) >> 8, 4, STEAM, 200);
    sound_play(SFX_SPLASH, num_max(30, 230 - b->far / 2), 260);
    b->timer = 0;
  } else beast_go(b, PUMP_WALKS);
}

/* What he does, state by state: he walks to what burns, or else towards Wick, empties
 * his bucket over it, and stands and drips. */
static void pump_think(struct Beast* b){
  int tx = b->c ? b->c << 8 : wick.x;
  int ty = b->c ? b->d << 8 : wick.y;
  int sees = b->c || (b->sees && !play.ember);
  int dx = tx - b->x;
  if (b->a && --b->a == 0) cistern_poured(b->c, b->d);
  if (b->state == PUMP_FALLS){
    if (beast_fall(b, PUMP_RIDE, 1) || b->vy == 0){
      b->nx = 0;
      b->ny = -256;
      beast_go(b, PUMP_WALKS);
    }
    return;
  }
  if (b->state == PUMP_THROWS){
    if (b->timer < PUMP_TIPS - 6 && sees) b->facing = dx < 0 ? -1 : 1;
    if (b->timer == PUMP_TIPS){
      /* A bucket full, in an arc. */
      int x = b->x + b->facing * 30 * b->f;
      int y = pump_row(b, 8 << 8);
      int ticks = num_clamp(num_abs(tx - x) / 620, 18, 46);
      int vx = num_clamp((tx - x) / ticks, -900, 900);
      int vy = num_clamp((ty - y) / ticks - 22 * ticks, -1200, 500);
      struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, x, y, vx, vy, 9, 200);
      s->mat = WATER;
      s->colour = C_WATER;
      s->size = 900;
      for (int i = 0; i < 60; i++) spark_carry(x + num_spread(900), y + num_spread(900), vx + num_spread(170), vy + num_spread(170), sim_fresh(WATER, num_random(1 << 30)));
      sound_play(SFX_SPLASH, num_max(30, 230 - b->far / 2), 300);
      b->a = b->c ? ticks : 0;
    }
    if (b->timer > 78){
      b->c = 0;
      beast_go(b, PUMP_DRIPS);
    }
    return;
  }
  if (b->state == PUMP_DRIPS){
    pump_fetches(b);
    return;
  }
  if (b->age % 3 == 0) look_for_fire(b);
  int walks = 1;
  int far = num_abs(dx) >> 8;
  if (sees && b->far < 260) b->facing = dx < 0 ? -1 : 1;
  else if (num_abs(b->x - b->home_x) > 60 << 8) b->facing = b->x > b->home_x ? -1 : 1;
  if (sees && far < (b->c ? 60 : 44)) walks = 0;
  /* For Wick alone he does not leave his post. */
  if (!b->c && num_abs(b->x - b->home_x) > PUMP_POST && (b->x > b->home_x) == (b->facing > 0)) walks = 0;
  b->e = walks && pump_step(b, b->c ? 260 : 170);
  if (b->state == PUMP_FALLS) return;
  int reach = b->c ? 130 : 105;
  if (sees && far < reach && ty > b->y - (110 << 8) && b->timer > 40){
    sound_play(SFX_WARN, 150, 190);
    beast_go(b, PUMP_THROWS);
  }
}

/* He is much taller than wide: all of him from his boots to his helmet. */
static int pump_touches(struct Beast* b, int x, int y, int r){
  int dx = x - b->x;
  int dy = y - b->y;
  return num_abs(dx - b->facing * 600) < r + 14 * b->f && dy < r + PUMP_RIDE && dy > -60 * b->f - r;
}

/* His coat tears: he spills his bucket, and does not know what to do first. */
static void coat_tears(struct Beast* b){
  splash_at(b->x + b->facing * 10 * b->f, pump_row(b, 0), 30, 1100);
  for (int i = 0; i < 26; i++) spark_carry(b->x + num_spread(2300), pump_row(b, num_random(5000)), num_spread(420), -num_random(500), sim_fresh(WATER, num_random(1 << 30)));
  sound_play(SFX_SPLASH, 256, 230);
  sound_play(SFX_CLANG, 160, 300);
  if (b->state != PUMP_FALLS) beast_go(b, PUMP_DRIPS);
}

/* With water in his bucket he is soaked through: steam rises, and only sodium and violet fire do him full harm. Without
 * any he burns, and is hurt half as much again. What burns on him already does neither. */
static int pump_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points <= 2) return points;
  if (is_empty(b)){
    points += points / 2;
    if (hue < HUES && hue != HUE_COPPER){
      b->burning = PUMP_BURNS;
      b->burn_hue = hue;
    }
  } else {
    if (hue != HUE_SODIUM && hue != HUE_POTASSIUM && hue < HUES) points = (points * 2 + 2) / 3;
    if (b->age % 3 == 0) scene_edit(EDIT_POUR, x >> 8, y >> 8, 1, STEAM, 160);
  }
  if (tears(b, b->life - points) > tears(b, b->life)) coat_tears(b);
  return points;
}

/* Where his coat has torn, in cells from his hip up and to where he faces, and how the water shoots out of there, 1/256
 * cells in a tick. */
static int tear_x[2] = {7, -8};
static int tear_y[2] = {19, 9};
static int tear_vx[2] = {300, -240};
static int tear_vy[2] = {-190, -110};
#define TEAR_RUNS 30                 /* ticks that it can be seen falling */
#define TEAR_GAP 3                   /* ticks from one drop to the next */

/* Drops that shoot out of a tear one after the other, long ones, with foam between them, and break on the ground. */
static void tear_draw(struct Beast* b, int i){
  int x = b->x + b->facing * tear_x[i] * b->f;
  int y = pump_row(b, tear_y[i] << 8);
  int vx = b->facing * tear_vx[i];
  for (int t = play.time % TEAR_GAP; t < TEAR_RUNS; t += TEAR_GAP){
    int dx = x + vx * t;
    int dy = y + tear_vy[i] * t + 22 * t * t;
    if (grip_firm(dx, dy)){
      splash_at(dx, dy - 700, 2, 600);
      return;
    }
    skin_limb(dx, dy, 330 - t * 5, dx + vx, dy + tear_vy[i] + 44 * t, 380 - t * 5, (play.time - t) / TEAR_GAP & 1 ? C_WATER : C_FOAM);
  }
}

/* What move he makes, and how far he is in it. */
static int pump_move(struct Beast* b, int* time){
  if (b->state == PUMP_THROWS){
    *time = b->timer;
    return pump_throws;
  }
  if (b->state != PUMP_FALLS && b->e){
    *time = b->b / b->f;
    return pump_walks;
  }
  *time = b->age;
  return pump_drips;
}

/* The water in his bucket, up to its rim: whoever sees that knows that he is not to be burnt now. Around the joint of its
 * handle it is turned like that. */
#define BUCKET_DOWN 6                   /* cells from the joint */
#define BUCKET_HALF 8
static void bucket_draw(struct Beast* b, int x, int y, int angle){
  int c = num_cos(angle) >> 4;
  int s = num_sin(angle) >> 4;
  for (int i = -BUCKET_HALF; i <= BUCKET_HALF; i += 2){
    int down = BUCKET_DOWN * 256 + (num_sin(b->age * 12 + i * 90) >> 5);
    skin_ball(x + ((i * c - (down * s >> 8)) * b->f >> 8), y + ((i * s + (down * c >> 8)) * b->f >> 8), 520 * b->f >> 8, i & 2 ? C_FOAM : C_WATER);
  }
}

/* Where flames stand on him when he burns: on both shoulders and on his helmet, 1/256 cells beside him and above his hip. */
static int blaze_x[3] = {-2300, 500, 2100};
static int blaze_y[3] = {5200, 9900, 4300};
static int blaze_size[3] = {780, 1050, 640};

/* There is still a light behind the window of his helmet. */
static void pump_draw(struct Beast* b){
  int left = b->facing < 0;
  int y = pump_row(b, 0);
  int time;
  int px;
  int py;
  int angle;
  int move = pump_move(b, &time);
  skin_open();
  act_draw(move, time, b->x, y, 0, left, b->f);
  skin_layer = 2;
  if (!is_empty(b) && act_where(move, time, b->x, y, 0, left, b->f, pump_bucket, &px, &py, &angle)) bucket_draw(b, px, py, angle);
  for (int i = tears(b, b->life) - 1; i >= 0; i--) tear_draw(b, i);
  skin_close(b->flash);
  fire_lamp(b->x + b->facing * 6 * b->f, pump_row(b, 9000), 10, HUE_CRYOLITE, 330);
  if (!b->burning) return;
  for (int i = 0; i < 3; i++)
    thing_flame(b->x + b->facing * blaze_x[i] + (num_sin(b->age * 31 + i * 300) >> 5), pump_row(b, blaze_y[i]), blaze_size[i] * b->f >> 8, b->burn_hue, i);
  fire_lamp(b->x, pump_row(b, 6000), 26, b->burn_hue, 900);
}

/* The coat was full of water, and nothing else. */
static void pump_dies(struct Beast* b){
  for (int i = 0; i < 70; i++) spark_carry(b->x + num_spread(2300), b->y - num_random(14000), num_spread(420), -num_random(500), sim_fresh(WATER, num_random(1 << 30)));
  splash_at(b->x, b->y - 6000, 20, 700);
  sound_play(SFX_SPLASH, 256, 200);
  sound_play(SFX_CLANG, 200, 230);
  sound_play(SFX_BEAST_DIES, 160, 180);
}

/* ---- Stone face ---- */

/* It is a part of the wall. In turns it is quiet, draws in water, and lets it
 * out; only then can its mouth be hit. value: 0 down, 1 to the right, 2 to the
 * left, 3 at him, and 8 times the number of its group: when one of a group has
 * lost its tongue, the others have nothing left to say. more: ticks it is late.
 * With value 4 it never spouts, but fire tickles its nose; then it sneezes, and
 * the wall that is `more` characters to the right of it falls in.
 *   a: rows from its mouth to where the water lands */
#define FACE_RESTS 0
#define FACE_SPOUTS 1
#define FACE_SILENT 2
#define FACE_SNEEZES 3
#define FACE_TICKLED 30              /* points of fire until it has to */
#define FACE_SNEEZE 74               /* ticks from then on */
#define FACE_REST_TICKS 105
#define FACE_OPENS 27                /* tick of its move */
#define FACE_FLOWS 74                /* ticks the water runs */
#define FACE_MOUTH 5200              /* from its middle down to its mouth */
static int face_asked;               /* since they came to life: he knows then how to silence them */

/* What the map says about it in one number is taken apart, and it begins as late as it
 * shall. */
static void face_begin(struct Beast* b){
  face_asked = 0;
  b->d = b->e >> 3;
  b->e &= 7;
  b->timer = -b->f;
  b->ny = -256;
}

/* Its jaw is gone, and with it all it had to say. */
static void face_silence(struct Beast* b){
  b->shown = 0;
  beast_go(b, FACE_SILENT);
  sound_play(SFX_CRUMBLE, 230, 200);
}

/* Its water, along its arc: is he in it? Then harm and push him. Where it lands it
 * becomes real. */
static void face_wets(struct Beast* b, int x, int y, int vx, int vy){
  for (int t = 3; t < 46; t += 3){
    int px = x + vx * t;
    int py = y + vy * t + 22 * t * t;
    if (grip_firm(px, py)){
      if (b->timer % 3 == 0) scene_edit(EDIT_POUR, (px >> 8) + num_spread(5), (py >> 8) - 5, 2, WATER, 120);
      return;
    }
    int dx = wick.x - px;
    int dy = wick.y - py;
    if (num_abs(dx) > 2800 || num_abs(dy) > 2800) continue;
    if (flame_hurt(9, px, py)) hero_throw(&wick, vx / 2, 500, 12);
    return;
  }
}

/* It tries not to, twice, and then it does. */
static void sneeze(struct Beast* b){
  int y = b->y + FACE_MOUTH;
  if (b->timer == 4 || b->timer == 34) sound_play(SFX_SLURP, 230, b->timer == 4 ? 330 : 400);
  if (b->timer != FACE_SNEEZE) return;
  int wall = b->x + (b->f << 12);
  sound_play(SFX_BLAST_BIG, 256, 330);
  sound_play(SFX_SPLASH, 256, 330);
  for (int i = 0; i < 60; i++) spark_carry(b->x + num_spread(1800), y + num_spread(500), 1100 + num_random(900), num_spread(300) - 160, sim_fresh(WATER, num_random(1 << 30)));
  for (int i = 0; i < 110; i++) spark_add(SPARK_DUST, b->x + num_spread(1600), y + num_spread(700), 900 + num_random(1300), num_spread(420) - 80, 20 + num_random(40), skin_mix(170, 226, 226, 0), 1 + num_random(3));
  for (int i = -1; i <= 1; i++) for (int k = -1; k <= 1; k += 2) spit_blast(wall + k * 2100, b->y + i * 3600, 20, 230, HUE_CARBON, 0);
  if (num_abs(wick.y - y) < 6000 && wick.x > b->x && wick.x < wall) hero_throw(&wick, 1500, -300, 20);
  game_shake(2400);
  b->a = 0;
  beast_go(b, FACE_RESTS);
}

/* It does not move. It rests, and then draws in water, opens its mouth, and lets it
 * out; one that aims does so as its mouth opens. */
static void face_think(struct Beast* b){
  b->x = b->home_x;
  b->y = b->home_y;
  b->vx = 0;
  b->vy = 0;
  /* It is as far away as its mouth. And a wall that spits is no fight, unless its water hits him: he may stand there,
   * look at it, and be shown the way. */
  b->far = num_length(num_clamp(wick.x - b->x, -200000, 200000) >> 4, num_clamp(wick.y - b->y - FACE_MOUTH, -200000, 200000) >> 4) >> 4;
  b->sees = 0;
  if (b->state == FACE_SNEEZES) sneeze(b);
  if (b->state == FACE_SILENT || b->e == 4) return;
  if (b->state == FACE_RESTS){
    b->shown = 0;
    if (b->timer < FACE_REST_TICKS || b->far > 260) return;
    if (b->far < 200) sound_play(SFX_SLURP, num_max(30, 200 - b->far), 170);
    beast_go(b, FACE_SPOUTS);
    return;
  }
  int t = b->timer - FACE_OPENS;
  int x = b->x;
  int y = b->y + FACE_MOUTH;
  if (t == 0){
    b->shown = 1;
    sound_play(SFX_VALVE, num_max(20, 230 - b->far), 300);
    if (b->e == 3){
      int ticks = 34;
      b->a = num_clamp((wick.x - x) / ticks, -900, 900);
      b->b = num_clamp((wick.y - y) / ticks - 22 * ticks, -900, 700);
    } else {
      b->a = b->e == 1 ? 760 : b->e == 2 ? -760 : 0;
      b->b = b->e ? -260 : 420;
    }
  }
  if (t >= 0 && t < FACE_FLOWS){
    for (int i = 0; i < 2; i++) spark_add(SPARK_DUST, x + num_spread(2400), y, b->a + num_spread(160), b->b + num_spread(160), 34, skin_mix(150, 216, 226, 0), 1 + i);
    face_wets(b, x, y, b->a, b->b);
  }
  if (t > FACE_FLOWS) b->shown = 0;
  if (t > FACE_FLOWS + 20) beast_go(b, FACE_RESTS);
}

/* Only the mouth is soft. */
static int face_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state == FACE_SILENT) return 0;
  if (b->e == 4){
    if (b->state != FACE_RESTS || hue >= HUES) return 0;
    b->a += points;
    b->life = b->most;               /* it feels that, but it only tickles */
    if (b->a >= FACE_TICKLED) beast_go(b, FACE_SNEEZES);
    return 1;
  }
  if (!b->shown){
    if (points > 2) sound_play(SFX_CLANG, 80, 200);
    return 0;
  }
  if (b->life > points) return points;
  int group = b->d;
  face_silence(b);
  spark_burst(SPARK_DUST, b->x, b->y + FACE_MOUTH, 24, 900, 0, 0, 40, skin_mix(120, 140, 130, 0), 2);
  mote_embers(b->x, b->y + FACE_MOUTH, 6);
  if (b->thing >= 0) thing_fell(b->thing);
  for (int i = 0; i < BEASTS && group; i++){
    struct Beast* o = &beasts[i];
    if (o->kind == b->kind && o != b && o->d == group && o->state != FACE_SILENT) face_silence(o);
  }
  return 0;
}

/* What one sees who looks at it. It offers that also while it spits, but once is enough for all of them. */
static char* face_use(struct Beast* b, int now){
  int state = b->state;
  int nose = b->e == 4;
  int stands = nose && IS_FIRM(CELL_MAT(world_at((b->x >> 8) + b->f * TILE, b->y >> 8)));      /* what it sneezes at */
  char* s = !nose ? "It spits out what the lake gives it, and nobody has asked it whether it wants to." :
            stands ? "A face with a nose. It looks like somebody who has not sneezed for a hundred years." :
            "It has sneezed, and looks a hundred years younger.";
  if (now && !nose) face_asked = 1;
  b->state = state == FACE_SILENT || (nose ? !stands : face_asked);
  s = thing_tells(b, now, s, state == FACE_SILENT ? "It has nothing left to say." : s);
  b->state = state;
  return s;
}

/* Its mouth can be hit while it is open, and the nose of the one that sneezes always. */
static int face_touches(struct Beast* b, int x, int y, int r){
  int dx = num_abs(x - b->x);
  int dy = num_abs(y - b->y);
  return (b->shown || b->e == 4) && dx < r + 5600 && dy < r + 7400;
}

#define GUSH_GAP 700                 /* 1/256 cells between two balls */
#define GUSH_CLEAR 12                /* ticks until a thick one has left the water it comes from */
void gush(int x, int y, int vx, int vy, int r, int first, int last){
  int seed = play.time;
  int px = x;
  int py = y;
  int base = skin_layer;
  int gap = num_max(GUSH_GAP, r * 7 / 8);
  for (int t = 1; t < first; t++){
    int nx = x + vx * t;
    int ny = y + vy * t + 22 * t * t;
    int dx = nx - px;
    int dy = ny - py;
    if (t > 2 && (grip_firm(nx, ny) || (r > GUSH_THIN && t > GUSH_CLEAR && wet_at(nx, ny)))){
      splash_at(nx, ny - 500, r > GUSH_THIN ? 4 : 2, r > GUSH_THIN ? 1300 : 800);
      return;
    }
    int n = num_max(num_abs(dx), num_abs(dy)) / gap + 1;
    for (int i = 0; i < n && t >= last; i++){
      int bx = px + dx * i / n;
      int by = py + dy * i / n;
      int phase = t * 60 - seed * 90 + i * 40;
      int sway = num_sin(phase) >> 6;
      skin_layer = base;
      skin_ball(bx + sway, by, r > GUSH_THIN ? r * num_min(t + 1, 6) / 6 - t * 9 : r + t * 18, C_WATER);
      if (r > GUSH_THIN || ((t + i - seed) & 1)) continue;
      skin_layer = base + 1;
      skin_ball(bx - sway * 3, by, 260 + t * 7, C_FOAM);
    }
    px = nx;
    py = ny;
  }
}

/* The move of its mouth, the nose of the one that sneezes, and its water. */
static void face_draw(struct Beast* b){
  int time = b->age;
  int move = face_rests;
  if (b->state == FACE_SPOUTS){
    /* Its mouth stays open for as long as the water runs. */
    move = face_spouts;
    time = b->timer < 40 ? b->timer : b->timer < FACE_FLOWS + 14 ? 40 : b->timer - FACE_FLOWS + 26;
  }
  int shakes = b->state == FACE_SPOUTS && b->timer > 8 && b->timer < FACE_OPENS ? 5 : 0;
  if (b->state == FACE_SNEEZES){
    /* Its mouth opens and shuts again, opens wider, and is wide open. */
    move = face_spouts;
    time = b->timer < 34 ? num_max(0, 24 - num_abs(b->timer - 16)) : b->timer - 34;
    shakes = b->timer > 40 ? 9 : 4;
  }
  skin_open();
  if (b->state == FACE_SILENT) act_swap(face_jaw, -1);
  act_draw(move, time, b->x, b->y, shakes ? num_spread(shakes) : 0, 0, 256);
  if (b->e == 4){
    /* The mason's joke. */
    int swells = b->state == FACE_SNEEZES ? b->timer * 9 + num_spread(90) : b->a * 8;
    int x = b->x;
    int y = b->y + 600;
    skin_layer = 40;
    skin_ball(x, y, 2300 + swells, SKIN_LEATHER);
    skin_layer = 41;
    skin_ball(x, y - 100, 2000 + swells, C_NOSE);
    skin_ball(x - 1200, y + 1100, 1000 + swells / 2, C_NOSE);
    skin_ball(x + 1200, y + 1100, 1000 + swells / 2, C_NOSE);
    skin_layer = 42;
    skin_ball(x - 700, y - 900 - swells / 3, 620 + swells / 4, C_NOSE + 1);
    skin_ball(x - 900, y + 1400 + swells / 4, 420 + swells / 5, SKIN_COAL);
    skin_ball(x + 900, y + 1400 + swells / 4, 420 + swells / 5, SKIN_COAL);
  }
  int t = b->timer - FACE_OPENS;
  if (b->state == FACE_SPOUTS && t > 0){
    skin_layer = 50;
    gush(b->x, b->y + FACE_MOUTH, b->a, b->b, GUSH_THIN, num_min(t, 46), num_max(0, t - FACE_FLOWS));
  }
  skin_close(b->flash);
}

/* ---- */

void cistern_beasts(void){
  struct Kind* k;
  k = beast_kind("leaper", 20, 1900, 0, leaper_think, leaper_draw);
  k->flags = KIND_SWIMS | KIND_WET;
  k->begin = leaper_begin;
  k->struck = leaper_struck;
  k->touches = leaper_touches;
  k->weak = 1 << HUE_SODIUM;
  k->use = leaper_use;
  k->embers = 3;
  k->line = "A leaper, all teeth. It stops below you before it jumps. Burn it while it is in the air.";
  k = beast_kind("pike", 260, 3600, 0, leaper_think, leaper_draw);
  k->voice = 180;
  k->flags = KIND_SWIMS | KIND_WET;
  k->begin = pike_begin;
  k->struck = leaper_struck;
  k->use = leaper_use;
  k->touches = leaper_touches;
  k->weak = 1 << HUE_SODIUM;
  k->embers = 24;
  k->motes = 4;
  k = beast_kind("jelly", 30, 2600, 0, jelly_think, jelly_draw);
  k->flags = KIND_SWIMS | KIND_WET | KIND_FLIES;
  k->begin = jelly_begin;
  k->struck = jelly_struck;
  k->touches = jelly_touches;
  k->dies = jelly_dies;
  k->top = 26;
  k->embers = 3;
  k = beast_kind("crab", 60, 2600, 8, crab_think, crab_draw);
  k->flags = KIND_ROOM;
  k->room = 5200;
  k->line = "A crab in a pot. Above you it rattles before it drops: step aside, and the fall breaks the pot.";
  k->begin = crab_begin;
  k->struck = crab_struck;
  k->touches = crab_touches;
  k->top = 26;
  k->embers = 7;
  k->motes = 2;
  k = beast_kind("pump", 66, 2400, 0, pump_think, pump_draw);
  k->flags = KIND_WET | KIND_ROOM;
  k->room = 6400;
  k->begin = pump_begin;
  k->struck = pump_struck;
  k->touches = pump_touches;
  k->dies = pump_dies;
  k->top = 68;
  k->line = "A diver. He puts out whatever burns, and himself as well. When he has thrown his bucket he cannot: burn him then.";
  k->weak = 1 << HUE_SODIUM;
  k->embers = 9;
  k->motes = 2;
  k = beast_kind("face", 40, 4000, 0, face_think, face_draw);
  k->flags = KIND_HIDDEN | KIND_WET;
  k->begin = face_begin;
  k->struck = face_struck;
  k->touches = face_touches;
  k->use = face_use;
  k->top = 38;
  k->weak = 1 << HUE_SODIUM;
}
