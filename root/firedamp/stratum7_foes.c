/* Those who live in the Damp: gloomlings that drink light, arms that reach out of
 * the pools, eyes whose look is dark, masks with something behind them that
 * cannot decide what to be, and the mouth. See stratum7.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "spit.h"
#include "flame.h"
#include "mote.h"
#include "flow.h"
#include "input.h"
#include "game.h"
#include "sound.h"
#include "thing.h"
#include "deep.h"
#include "stratum7.h"

/* Moves and parts of what is painted. */
static int reach_gropes;
static int reach_grabs;
static int watch_shut;
static int watch_opens;
static int watch_stares;
static int watch_blinks;
static int part_calm;
static int part_glad;
static int part_lost;
static int part_tooth;

/* Begin to draw something made of the dark: no lamp makes it bright. */
#define DARK_MOST 54                 /* skin_most */
static void open_dark(void){
  skin_open();
  skin_most = DARK_MOST;
}

/* What flies out of them when they are hit: drops of the dark. */
static void bleed(int x, int y, int count, int speed){
  spark_burst(SPARK_DUST, x, y, count, speed, 0, -80, 34, skin_mix(20, 34, 48, 0), 2);
  spark_burst(SPARK_GLINT, x, y, count / 3, speed / 2, 0, -40, 20, fire_tone(HUE_DAMP, 5), 1 + SPARK_ADD);
}

/* A splinter of bone, of what breaks when a mask or the mouth dies. It is loose, like
 * rubble: bone itself stays wherever it is put, also in mid-air and between two bars. */
static void splinter(int x, int y, int vx, int vy){
  spark_carry(x, y, vx, vy, CELL(RUBBLE, CELL_COL(land_cell(BONE, x >> 5, y >> 5))));
}

/* The dark that bursts when one of them dies, and what of the fire it had drunk
 * comes back. */
#define DROP 6                       /* the size of a gloomling: larger ones do not only pop, they groan */
static void burst(struct Beast* b, int size, int drunk, int hue){
  bleed(b->x, b->y, 10 + size * 2, 900);
  scene_edit(EDIT_POUR, b->x >> 8, b->y >> 8, 1 + size / 6, GLOOM, 80);
  if (size <= DROP) sound_play(SFX_SMALL_DIES, 200, 330 + num_random(28));
  else {
    sound_play(SFX_SQUISH, 200, 300 - size * 4);
    sound_play(SFX_BEAST_DIES, 170, 330 - size * 6);
  }
  if (!drunk) return;
  spark_fire(SPARK_SPARK, b->x, b->y, 16, 900, 0, -100, hue);
  spark_fire(SPARK_EMBER, b->x, b->y, 12, 500, 0, -120, hue);
  mote_add(MOTE_FLAME, b->x, b->y, num_min(1 + drunk / 40, 5));
}

/* ---- Gloomling: a drop of the dark with ears, on its way to the nearest light ----
 *
 * a: the light it wants (light_near), b: how much it has drunk, c: in which hue */

#define LING_CRAWLS 0
#define LING_CROUCHES 1
#define LING_LEAPS 2
#define LING_DRINKS 3
#define LING_RIDE 1000
#define LING_SMELLS 240              /* cells from which it finds a light */
#define LING_LEAP 70                 /* and from which it leaps at one */
#define LING_CROUCH 19               /* ticks */
#define LING_HEAD 1400               /* 1/256 cells: how large its head is for fire */

/* Where it wants to go: a light, or him if there is none. Returns whether it is
 * a light. */
static int ling_goal(struct Beast* b, int* x, int* y){
  int hue;
  if (b->a && light_where(b->a, x, y, &hue)) return 1;
  b->a = 0;
  *x = wick.x;
  *y = wick.y;
  return 0;
}

/* Is another one in its way? Of two that meet the one with the higher number waits, so that
 * they come one behind the other. */
#define LING_LONG 3400               /* 1/256 cells */
static int ling_waits(struct Beast* b){
  int me = beast_number(b);
  for (int i = 0; i < me; i++){
    struct Beast* o = &beasts[i];
    int dx = o->x - b->x;
    int dy = o->y - b->y;
    if (o->kind != b->kind || num_abs(dx) > LING_LONG || num_abs(dy) > LING_LONG) continue;
    if ((dy * b->nx - dx * b->ny) * b->facing > 0) return 1;
  }
  return 0;
}

/* It crawls to the nearest light, ducks, leaps and drinks; with no light anywhere it wants the one that Wick
 * carries. */
static void ling_think(struct Beast* b){
  int gx;
  int gy;
  /* beast.c leaves that to those who know for themselves where they can be hit. */
  if (b->far < 40) beast_strike(b->x, b->y, b->kind->radius, b->kind->touch);
  int light = ling_goal(b, &gx, &gy);
  if (b->state != LING_DRINKS && b->age % 15 == 0){
    b->a = light_near(b->x, b->y, LING_SMELLS);
    light = ling_goal(b, &gx, &gy);
  }
  int dx = num_clamp(gx - b->x, -30000, 30000);
  int dy = num_clamp(gy - b->y, -30000, 30000);
  int far = num_length(dx, dy) >> 8;
  if (b->state == LING_CRAWLS){
    if (b->timer % 12 == 1){
      if (light){
        int along = (dx >> 4) * -b->ny + (dy >> 4) * b->nx;
        if (num_abs(along) > 40000 || b->timer % 60 == 1) b->facing = along < 0 ? -1 : 1;
      } else beast_toward(b);
    }
    if (!beast_crawl(b, LING_RIDE, ling_waits(b) ? 0 : light ? 330 : b->sees ? 250 : 120)){
      beast_go(b, LING_LEAPS);
      return;
    }
    if (b->timer % 9 == 0 && b->far < 120) sound_play(SFX_STEP, 40, 420);
    /* When crawling has brought it no nearer for a while it leaps from farther off. */
    int reach = (light ? LING_LEAP : 62) + (b->timer > 110 ? 80 : 0);
    if (b->timer > 26 && far < reach && far > 6 && (light || b->sees)){
      sound_play(SFX_CHIRP, light ? 90 : 150, 380 + num_random(60));
      beast_go(b, LING_CROUCHES);
    }
  } else if (b->state == LING_CROUCHES){
    if (b->timer < LING_CROUCH) return;
    int ticks = num_clamp(far / 3 + 8, 12, 42);
    b->vx = num_clamp(dx / ticks, -1100, 1100);
    b->vy = num_clamp(dy / ticks - 23 * ticks, -1300, 900);
    b->x += b->nx * 4;
    b->y += b->ny * 4;
    beast_go(b, LING_LEAPS);
  } else if (b->state == LING_LEAPS){
    if (light && far < 11){
      sound_play(SFX_SLURP, 170, 330);
      beast_go(b, LING_DRINKS);
      return;
    }
    if (beast_fall(b, LING_RIDE - 100, 1) && b->timer > 3){
      sound_play(SFX_SQUISH, 60, 380);
      beast_go(b, LING_CRAWLS);
    }
  } else {
    /* It hangs on the glass with all it has, and swallows. */
    int hue;
    if (!light){
      b->vx = num_spread(300);
      b->vy = -300;
      beast_go(b, LING_LEAPS);
      return;
    }
    light_where(b->a, &gx, &gy, &hue);
    int a = (num_sin(b->age * 5) >> 5) + 200 + beast_number(b) * 330;          /* each on a side of its own */
    b->x += (gx + num_cos(a) * 2 / 3 - b->x) / 6;
    b->y += (gy + num_sin(a) / 2 - b->y) / 6;
    b->nx = 0;
    b->ny = -256;
    b->c = hue;
    b->b = num_min(b->b + 1, 240);
    light_drink(b->a, 1);
    if (b->timer % 34 == 0) sound_play(SFX_SLURP, 90, 300 + b->b);
    if (b->timer % 4 == 0) spark_add(SPARK_GLINT, gx + num_spread(1600), gy + num_spread(1600), (b->x - gx) / 12, (b->y - gy) / 12, 12, fire_tone(hue, 5), 1 + SPARK_ADD);
  }
}

/* Being hit makes it let go of the glass, but not of what it has drunk. */
static int ling_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points > 2) bleed(b->x, b->y, 5, 600);
  /* White light is the end of anything so small. */
  if (hue == HUE_MAGNESIUM) return points > 2 ? 99 : points;
  if (b->state == LING_DRINKS && points > 2){
    b->a = 0;
    b->vx = num_spread(500);
    b->vy = -400;
    beast_go(b, LING_LEAPS);
  }
  return points;
}

/* The fire in it is free again, in the colour of the light it came from. */
static void ling_dies(struct Beast* b){ burst(b, DROP, b->b, b->c); }

/* A place on it: `ahead` along the way it looks and `up` away from the ground. */
static int at_x(struct Beast* b, int ahead, int up){ return b->x + ((-b->ny * b->facing * (ahead >> 2) + b->nx * (up >> 2)) >> 6); }

/* See at_x. */
static int at_y(struct Beast* b, int ahead, int up){ return b->y + ((b->nx * b->facing * (ahead >> 2) + b->ny * (up >> 2)) >> 6); }

/* Is a circle in its body, or in its head? That is what one sees of it, and aims at. */
static int ling_touches(struct Beast* b, int x, int y, int r){
  int ahead = b->state == LING_LEAPS ? 2300 : 1600;
  int all = b->kind->radius + r;
  int dx = b->x - x >> 4;
  int dy = b->y - y >> 4;
  if (num_abs(dx) > 1000 || num_abs(dy) > 1000) return 0;
  if (dx * dx + dy * dy < (all >> 4) * (all >> 4)) return 1;
  all = LING_HEAD + r;
  dx = at_x(b, ahead, 1500) - x >> 4;
  dy = at_y(b, ahead, 1500) - y >> 4;
  return dx * dx + dy * dy < (all >> 4) * (all >> 4) ? 2 : 0;
}

/* One round of its shape; more makes it larger all around: once for the cold
 * edge, once for the dark inside. */
static void ling_shape(struct Beast* b, int more, int colour, int low){
  int walk = b->state == LING_CRAWLS ? b->age * 60 : 0;
  int sway = num_sin(b->age * 11) >> 3;
  int long_ = b->state == LING_LEAPS ? 700 : 0;
  skin_ball(at_x(b, -900 - long_ / 2, 150 - low), at_y(b, -900 - long_ / 2, 150 - low), 1000 + more, colour);
  skin_ball(at_x(b, 300, 420 - low), at_y(b, 300, 420 - low), 1080 + more, colour);
  skin_ball(at_x(b, 1500 + long_, 1300 - low), at_y(b, 1500 + long_, 1300 - low), 980 + more, colour);
  /* Ears, longer than itself, that lie back when it leaps. */
  int back = b->state == LING_LEAPS ? 1900 : b->state == LING_CROUCHES ? 1300 : 300;
  for (int i = 0; i < 2; i++)
    skin_limb(at_x(b, 1200 + i * 700 + long_, 1900 - low), at_y(b, 1200 + i * 700 + long_, 1900 - low), 400 + more,
              at_x(b, 900 + i * 900 - back + sway + long_, 4100 - back / 2 - low), at_y(b, 900 + i * 900 - back + sway + long_, 4100 - back / 2 - low), 130 + more / 2, colour);
  /* A tail like a brushstroke. */
  int tx = at_x(b, -1700 - long_, 200 - low);
  int ty = at_y(b, -1700 - long_, 200 - low);
  int ux = at_x(b, -3000 - long_ * 2, 900 + sway - low);
  int uy = at_y(b, -3000 - long_ * 2, 900 + sway - low);
  skin_limb(tx, ty, 620 + more, ux, uy, 330 + more, colour);
  skin_limb(ux, uy, 330 + more, at_x(b, -3700 - long_ * 2, 2100 + sway * 2 - low), at_y(b, -3700 - long_ * 2, 2100 + sway * 2 - low), 120 + more / 2, colour);
  if (more) return;
  for (int i = 0; i < 4; i++){
    int a = walk + i * TURN / 4;
    int step = num_sin(a) >> 3;
    int lift = num_max(num_cos(a) >> 4, 0);
    int root = -1000 + i * 800;
    skin_limb(at_x(b, root, 0 - low), at_y(b, root, 0 - low), 330, at_x(b, root + step, -900 + lift), at_y(b, root + step, -900 + lift), 220, colour);
  }
}

/* The more it has drunk, the more light comes through it, and that is how one finds it in the dark. */
static void ling_draw(struct Beast* b){
  int low = b->state == LING_CROUCHES ? num_min(b->timer * 40, 500) : 0;
  open_dark();
  ling_shape(b, 190, C_INK + 2, low);
  skin_layer = 2;
  ling_shape(b, 0, C_INK, low);
  if (b->b){
    /* What it has drunk shines through. */
    int r = 300 + b->b * 5 / 2;
    skin_layer = 3;
    skin_ball(at_x(b, -300, 300 - low), at_y(b, -300, 300 - low), r, SKIN_FIRE(b->c, 3));
    skin_ball(at_x(b, -300, 300 - low), at_y(b, -300, 300 - low), r * 5 / 8, SKIN_FIRE(b->c, 5));
    fire_lamp(b->x, b->y, 9 + b->b / 24, b->c, 260 + b->b * 2);
  }
  /* Two eyes, shut with pleasure while it drinks. */
  if (b->state != LING_DRINKS && b->age % 150 > 6){
    skin_layer = 4;
    for (int i = 0; i < 2; i++){
      int ex = at_x(b, 1300 + i * 900 + (b->state == LING_LEAPS ? 700 : 0), 1500 - low);
      int ey = at_y(b, 1300 + i * 900 + (b->state == LING_LEAPS ? 700 : 0), 1500 - low);
      skin_ball(ex, ey, b->state == LING_CROUCHES ? 420 : 340, SKIN_FIRE(HUE_DAMP, 5));
      skin_ball(ex + b->facing * 60, ey, 190, SKIN_FIRE(HUE_DAMP, 7));
    }
  }
  skin_close(b->flash);
}

/* ---- An arm out of the pool ----
 *
 * Its place is the hand; it is rooted in the gloom below home. a, b: where it
 * grabs; c: keys pressed to get free; d: a key was down */

#define ARM_HIDES 0
#define ARM_RISES 1
#define ARM_GROPES 2
#define ARM_WARNS 3
#define ARM_GRABS 4
#define ARM_HOLDS 5
#define ARM_SINKS 6
#define ARM_REACH 124                /* cells from its root */
#define ARM_WARN 28                  /* ticks, as painted in reach-grabs */
#define ARM_GRAB 14
#define ARM_JOINTS 14

/* Where it comes out: the surface of the gloom at home, or 0 if there is none. */
static int arm_root(struct Beast* b){
  int top = dark_surface(b->home_x >> 8, (b->home_y >> 8) - 40, 120);
  return top < 0 ? 0 : top << 8;
}

/* A light left burning beside its pool keeps it down, and so does the train while it goes by above; and a floor: it
 * takes no notice of anybody in a room below. */
#define ARM_SHUNS 58                 /* cells */
#define ARM_DEEP 40

/* He is to see the hand before he comes into its reach. */
#define ARM_FEELS 200                /* cells: it comes up when he is that near, */
#define ARM_LOSES 236                /* and gives up when he is farther away */
#define ARM_LOOKS 60                 /* ticks for which it feels its way after him before it may grab */

/* What a hand does he sees before one can do it to him: until then they close on nothing, short of where he is. */
#define SHORT_BY 58                  /* cells */
static int seen_grab;

/* The hand goes a part of the way to a place, but no more than so much in a tick. */
static void arm_toward(struct Beast* b, int x, int y, int part, int most){
  b->x += num_clamp((x - b->x) / part, -most, most);
  b->y += num_clamp((y - b->y) / part, -most, most);
}

/* At first there is nothing of it above the pool. */
static void arm_begin(struct Beast* b){ b->y = b->home_y + 4000; }

/* Where it is going to grab: a little ahead of him, or short of there if he has never seen one do it. */
static void arm_aims(struct Beast* b, int root){
  b->a = wick.x + wick.vx * 6;
  b->b = wick.y + wick.vy * 3;
  if (seen_grab) return;
  int dx = num_clamp(b->a - b->home_x, -60000, 60000) >> 8;
  int dy = num_clamp(b->b - root, -60000, 60000) >> 8;
  int far = num_max(num_length(dx, dy), 1);
  int part = num_max(far - SHORT_BY, 0) * 256 / far;
  b->a = b->home_x + dx * part;
  b->b = root + dy * part;
}

/* It comes up when he is near and no light burns there, feels its way after him, draws back, grabs, and pulls him
 * down as long as he lets it. */
static void arm_think(struct Beast* b){
  int root = arm_root(b);
  int rx = b->home_x;
  int dx = num_clamp(wick.x - rx, -60000, 60000) >> 8;
  int dy = num_clamp(wick.y - root, -60000, 60000) >> 8;
  int near = num_length(dx, dy);
  int down = root && (dy > ARM_DEEP || light_near(rx, root, ARM_SHUNS) || rooms_train_shines(rx >> 8, root >> 8));
  b->shown = b->state != ARM_HIDES;
  if (!root || (down && b->state != ARM_HOLDS && b->state != ARM_HIDES && b->state != ARM_SINKS)){
    if (b->state != ARM_HIDES){
      sound_play(SFX_SLURP, 120, 190);
      beast_go(b, ARM_SINKS);
    }
    if (!root) return;
  }
  if (b->state == ARM_HIDES){
    b->x = rx;
    b->y = root + 3000;
    if (b->timer < 70 || down || near > ARM_FEELS || play.died) return;
    sound_play(SFX_SLURP, 190, 160);
    bleed(rx, root, 8, 500);
    beast_go(b, ARM_RISES);
  } else if (b->state == ARM_RISES){
    arm_toward(b, rx + dx * 60, root - (54 << 8), 14, 700);
    if (b->timer > 40) beast_go(b, ARM_GROPES);
  } else if (b->state == ARM_GROPES){
    /* Slowly after him, a little to one side of where he is. */
    int far = num_max(near, 1);
    int go = num_min(near, ARM_REACH - 34);
    int sway = num_sin(b->age * 9) * 2;
    arm_toward(b, rx + dx * go / far * 256 + sway, root + dy * go / far * 256 - 3000 + (num_cos(b->age * 7) >> 1), 26, 420);
    /* As long as he cannot see it, it only feels its way. */
    if (!game_near(b->x, b->y, -8)) b->timer = num_min(b->timer, ARM_LOOKS / 2);
    if (near > ARM_LOSES || play.died) beast_go(b, ARM_SINKS);
    else if (b->timer > ARM_LOOKS && near < ARM_REACH && b->far < 92){
      sound_play(SFX_WARN, 170, 230);
      beast_go(b, ARM_WARNS);
    }
  } else if (b->state == ARM_WARNS){
    b->x -= (wick.x > b->x ? 1 : -1) * 40;
    if (b->timer == ARM_WARN - 8) arm_aims(b, root);
    if (b->timer >= ARM_WARN){
      sound_play(SFX_WHOOSH, 190, 200);
      beast_go(b, ARM_GRABS);
    }
  } else if (b->state == ARM_GRABS){
    int tx = num_clamp((b->a - rx) >> 8, -ARM_REACH - 16, ARM_REACH + 16);
    int ty = num_clamp((b->b - root) >> 8, -ARM_REACH - 16, 20);
    arm_toward(b, rx + (tx << 8), root + (ty << 8), 3, 2600);
    if (b->timer == ARM_GRAB) sound_play(SFX_SQUISH, 150, 260);
    if (seen_grab && b->far < 15 && flame_hurt(9, b->x, b->y)){
      b->c = 0;
      b->d = 1;
      sound_play(SFX_SQUISH, 230, 170);
      beast_go(b, ARM_HOLDS);
    } else if (b->timer > ARM_GRAB + 16){
      seen_grab |= game_near(b->x, b->y, -8);
      beast_go(b, ARM_GROPES);
    }
  } else if (b->state == ARM_HOLDS){
    /* Down with him, unless he fights: every press of leap or dash loosens it. */
    arm_toward(b, rx, root + 1500, 40, 330);
    hero_throw(&wick, (b->x - wick.x) / 3, (b->y - wick.y) / 3, 4);
    flame_drinks(5);
    int key = input_held[' '] | input_held['v'] | input_held['j'] | input_held['l'];
    if (key && !b->d){
      /* It is torn along with him, and its fingers slip: that helps, and one sees and hears it. */
      b->c++;
      b->x += wick.x > rx ? 1500 : -1500;
      b->y -= 1500;
      bleed(b->x, b->y, 9, 900);
      game_shake(700);
      sound_play(SFX_SQUISH, 200, 200 + b->c * 70);
    }
    b->d = key;
    if (b->timer % 6 == 0) bleed(wick.x, wick.y, 2, 300);
    if (b->c >= 3 || b->timer > 110 || play.died){
      if (!play.died) hero_throw(&wick, wick.x > rx ? 500 : -500, -1100, 8);
      sound_play(SFX_LEAP, 220, 220);
      beast_go(b, ARM_SINKS);
    }
  } else {
    arm_toward(b, rx, root + 4000, 12, 900);
    if (b->timer > 60) beast_go(b, ARM_HIDES);
  }
}

/* One good hit, or any at all while it holds him, sends it back into its pool. */
static int arm_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state == ARM_HIDES) return 0;
  if (points < 3) return points;
  bleed(x, y, 6, 700);
  if (b->state == ARM_HOLDS || points > 18){
    if (b->state == ARM_HOLDS) hero_throw(&wick, wick.x > b->home_x ? 400 : -400, -700, 6);
    beast_go(b, ARM_SINKS);
  }
  return points;
}

/* The middle of joint k of its arm, 0 at the root, ARM_JOINTS at the hand: a
 * line between the two that sways in a bow and a wave, and is nearly straight
 * when it strikes. */
static void arm_joint(struct Beast* b, int k, int* x, int* y){
  int rx = b->home_x;
  int ry = arm_root(b) + 900;
  int t = k * 256 / ARM_JOINTS;
  int dx = b->x - rx;
  int dy = b->y - ry;
  int len = num_max(num_length(dx >> 8, dy >> 8), 1);
  int bow = b->state == ARM_GRABS ? 3 : 12 + (num_sin(b->age * 6 + b->home_x) >> 9);
  int wave = b->state == ARM_GRABS ? 1 : num_cos(b->age * 5) >> 9;
  int off = num_sin(k * TURN / 2 / ARM_JOINTS) * bow + num_sin(k * TURN / ARM_JOINTS) * wave >> 12;
  if (dx < 0) off = -off;
  *x = rx + dx / 256 * t - dy / len * off;
  *y = ry + dy / 256 * t + dx / len * off;
}

/* Its hand, or one of the thicker places along it. */
static int arm_touches(struct Beast* b, int x, int y, int r){
  int jx;
  int jy;
  if (b->state == ARM_HIDES) return 0;
  if (num_abs(x - b->x) < 2900 + r && num_abs(y - b->y) < 2500 + r) return 1;
  for (int k = 3; k < ARM_JOINTS; k += 2){
    arm_joint(b, k, &jx, &jy);
    if (num_abs(x - jx) < 1300 + r && num_abs(y - jy) < 1300 + r) return 2;
  }
  return 0;
}

/* Knotted like a root, with the painted hand at its end. Before it grabs there is a light in the palm. */
static void arm_draw(struct Beast* b){
  int x0;
  int y0;
  int x1;
  int y1;
  if (b->state == ARM_HIDES || !arm_root(b)) return;
  open_dark();
  for (int pass = 0; pass < 2; pass++){
    skin_layer = pass + 1;
    arm_joint(b, 0, &x0, &y0);
    for (int k = 1; k <= ARM_JOINTS; k++){
      arm_joint(b, k, &x1, &y1);
      /* Thick where it comes out of the pool, thin at the wrist, with knots in it. */
      int r = 560 + (ARM_JOINTS - k) * (ARM_JOINTS - k) * 6 + (k % 4 == 2) * 220 + (pass ? 0 : 200);
      skin_limb(x0, y0, r + 90, x1, y1, r, pass ? SKIN_GLOOM : C_INK + 2);
      if (pass && k % 4 == 2) skin_ball(x1 + 150, y1 - 250, 260, SKIN_FIRE(HUE_DAMP, 2));
      x0 = x1;
      y0 = y1;
    }
  }
  skin_layer = 3;
  arm_joint(b, ARM_JOINTS - 2, &x0, &y0);
  int a = num_angle(b->x - x0 >> 4, b->y - y0 >> 4);
  int time = b->state == ARM_WARNS ? b->timer : b->state == ARM_GRABS ? ARM_WARN + num_min(b->timer, 6) : b->state == ARM_HOLDS ? 40 : 0;
  if (time) act_draw(reach_grabs, time, b->x, b->y, a, 0, 256);
  else act_draw(reach_gropes, b->age, b->x, b->y, a, 0, 256);
  skin_close(b->flash);
  if (b->state == ARM_WARNS) fire_lamp(b->x, b->y, 12, HUE_DAMP, 500);
}

/* All of it falls apart, and whoever it held is free. */
static void arm_dies(struct Beast* b){
  int x;
  int y;
  for (int k = 0; k <= ARM_JOINTS; k++){
    arm_joint(b, k, &x, &y);
    bleed(x, y, 4, 500);
  }
  if (b->state == ARM_HOLDS) hero_throw(&wick, 0, -600, 4);
  burst(b, 12, 40, HUE_CARBON);
}

/* ---- An eye whose look is dark ----
 *
 * a: the angle of its look; b: how far it reaches now, cells; c: it is painted the
 * other way round; d: ticks since it has seen him; e, from the map: the way it
 * looks at rest, sixteenths of a turn; f: its number among those of the trial */

static int friends;                  /* it is day, and they only look after him */
#define EYE_SHUT 0
#define EYE_OPENS 1
#define EYE_STARES 2
#define EYE_DAZZLED 3
#define EYE_SHUTS 4
#define EYE_RANGE 250                /* cells */
#define EYE_TURNS 4                  /* how fast its look follows him, of 1024 a tick */
#define EYE_WIDE 8                   /* cells to either side of the middle of its look */
#define EYE_DRAINS 9                 /* sixteenths of a point a tick */
#define EYE_SIPS 3                   /* the same in the deep shaft, */
#define EYE_TIRES 150                /* and after so many ticks it has to shut there */
#define EYE_LIFE 280
#define EYE_FRAIL 170                /* its life in the deep shaft */
#define EYE_DAZZLE 170               /* ticks */

#define EYES 32
#define EYE_GIVES 24                 /* bits of flame that it lets go at most when it bursts */
#define MOTE_WORTH 64                /* sixteenths of a point in each of them, see mote.c */

static struct Kind* watcher;
static int eyes_out;                 /* a bit for each that is dead */
static int eye_holds[EYES];          /* what each of them has drunk out of him, sixteenths of a point */

int foes_eyes_out(void){ return eyes_out; }

/* In the deep shaft it hangs in the middle of a room, and whoever comes there may have neither white nor deep blue
 * fire: it looks all around, but it drinks more slowly, has to rest now and then, and is not so hard to put out. */
static int at_large(void){ return deep_floor > 0; }

/* Once the colour that they kept is back they have nothing to look at any more, and sleep. */
static int asleep(void){ return !friends && !at_large() && hue_is_back(HUE_SULPHUR); }

/* It leans out of the wall in the direction in which it looks. */
static void eye_begin(struct Beast* b){
  b->a = b->e * TURN / 16;
  b->nx = num_cos(b->a) >> 4;
  b->ny = num_sin(b->a) >> 4;
  b->c = b->e == 8;
}

/* How far to the side of its look a place is, and how far along: cells. */
static int beside_look(struct Beast* b, int x, int y, int* along){
  int c = num_cos(b->a) >> 4;
  int s = num_sin(b->a) >> 4;
  int dx = num_clamp(x - b->x >> 4, -8000, 8000);
  int dy = num_clamp(y - b->y >> 4, -8000, 8000);
  *along = dx * c + dy * s >> 12;
  return num_abs(dx * s - dy * c) >> 12;
}

/* Fire was wasted on it. In the room where they watch it glares in the colour of the one that is not. */
static void glares(struct Beast* b){ if (!at_large()) damp_refuses(b->x, b->y, HUE_MAGNESIUM); }

/* What its look falls on: it drinks fire in the air and lights that burn, and is
 * at an end there. */
static void eye_looks(struct Beast* b){
  int along;
  int x;
  int y;
  int hue;
  int end = grip_ray(b->x + num_cos(b->a) / 2, b->y + num_sin(b->a) / 2, num_cos(b->a) >> 4, num_sin(b->a) >> 4, EYE_RANGE);
  end = end < 0 ? EYE_RANGE : (end >> 8) + 8;
  int light = light_near(b->x + num_cos(b->a) * 6, b->y + num_sin(b->a) * 6, 100);
  if (light && light_where(light, &x, &y, &hue) && beside_look(b, x, y, &along) < EYE_WIDE + 6 && along > 0 && along < end){
    end = along;
    light_drink(light, 2);
  }
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side != SPIT_OURS || s->way == FLY_CREEP || s->way == FLY_ORBIT || s->way == FLY_STICK || s->hue == HUE_MAGNESIUM) continue;
    if (beside_look(b, s->x, s->y, &along) > EYE_WIDE || along < 12 || along > end) continue;
    /* A bomb is too much for one gulp: it only gets smaller. */
    if (s->way == FLY_BOMB && b->age % 24) continue;
    spark_burst(SPARK_DUST, s->x, s->y, 5, 260, 0, 0, 24, skin_mix(40, 44, 56, 0), 1);
    s->side = 0;
    glares(b);
  }
  b->b = num_toward(b->b, end, 9);
  if (play.died || beside_look(b, wick.x, wick.y, &along) > EYE_WIDE + 3 || along < 0 || along > b->b) return;
  if (play.safe == 0){
    flame_drinks(at_large() ? EYE_SIPS : EYE_DRAINS);
    eye_holds[b->f & 31] += at_large() ? EYE_SIPS : EYE_DRAINS;
  }
  if (b->age % 3 == 0) spark_add(SPARK_GLINT, wick.x + num_spread(1200), wick.y + num_spread(1200), -(num_cos(b->a) * along >> 9), -(num_sin(b->a) * along >> 9), 30, fire_tone(saved.hue, 5), 1 + SPARK_ADD);
  if (b->age % 26 == 0) sound_play(SFX_SLURP, 170, 220);
}

/* It opens for whoever it can see, follows slowly, and has to be dazzled before anything harms it. */
static void eye_think(struct Beast* b){
  int dx = num_clamp(wick.x - b->x, -30000, 30000);
  int dy = num_clamp(wick.y - b->y, -30000, 30000);
  int seen = b->sees && b->far < EYE_RANGE - 20;
  int goal = seen ? num_angle(dx, dy) : b->e * TURN / 16;
  int off = num_turn(b->a, goal);
  if (at_large() && num_abs(num_cos(b->a)) > 1000) b->c = num_cos(b->a) < 0;
  if (b->state == EYE_SHUT){
    b->b = 0;
    if (seen && b->timer > 30 && !asleep()){
      sound_play(SFX_CROAK, 150, 130);
      beast_go(b, EYE_OPENS);
    }
  } else if (b->state == EYE_OPENS){
    b->a = b->a + num_clamp(off, -EYE_TURNS, EYE_TURNS) & (TURN - 1);
    if (b->timer > 52){
      sound_play(SFX_ROAR, 90, 420);
      beast_go(b, EYE_STARES);
    }
  } else if (b->state == EYE_STARES){
    /* It does not turn towards the wall behind it. */
    if (at_large() || num_abs(num_turn(b->e * TURN / 16, goal)) < TURN / 4 + 20) b->a = b->a + num_clamp(off, -EYE_TURNS, EYE_TURNS) & (TURN - 1);
    if (friends) b->b = 0;
    else {
      eye_looks(b);
      sound_loop(LOOP_GLOOM, num_max(230 - b->far, 0));
    }
    if (seen) b->d = 0;
    else if (++b->d > 260) beast_go(b, EYE_SHUTS);
    if (at_large() && b->timer > EYE_TIRES) beast_go(b, EYE_SHUTS);
  } else if (b->state == EYE_DAZZLED){
    b->b = 0;
    if (b->timer % 5 == 0) spark_add(SPARK_GLINT, b->x + num_spread(4000), b->y + num_spread(2600), 0, -40, 20, fire_tone(HUE_MAGNESIUM, 6), 1 + SPARK_ADD);
    if (b->timer > EYE_DAZZLE) beast_go(b, EYE_STARES);
  } else {
    b->b = 0;
    if (b->timer > 30) beast_go(b, EYE_SHUT);
  }
}

#define HINT_GAZE 29

/* What a blow is worth that does not go in. */
static int lids(struct Beast* b, int points, int loud, int pitch){
  sound_play(SFX_CLANG, loud, pitch);
  glares(b);
  return points / (at_large() ? 2 : 5);
}

/* Its lids are iron when they are shut. White fire dazzles it, and deep blue fire goes in at any time. */
static int eye_struck(struct Beast* b, int points, int hue, int x, int y){
  if (friends || asleep()) return 0;
  if (points < 3) return points;
  if (hue == HUE_MAGNESIUM && b->state != EYE_DAZZLED){
    sound_play(SFX_BEAST_HURT, 220, 150);
    damp_learnt(HINT_GAZE);
    beast_go(b, EYE_DAZZLED);
    return points;
  }
  if (b->state == EYE_SHUT || b->state == EYE_SHUTS){
    /* Shut lids are like iron, but it wants to know who that was. */
    if (b->timer > 20) beast_go(b, EYE_OPENS);
    return lids(b, points, 120, 380);
  }
  bleed(x, y, 6, 600);
  if (b->state == EYE_DAZZLED || hue == HUE_SULPHUR || (at_large() && b->state == EYE_OPENS)) return points;
  /* The lids are hard, and in front of the eye fire goes out. */
  return lids(b, points, 90, 420);
}

/* Its look: not a light but a lack of it, with a cold edge, wider the farther. */
static void eye_beam(struct Beast* b){
  int c = num_cos(b->a);
  int s = num_sin(b->a);
  int far = b->b;
  if (far < 14) return;
  int x0 = b->x + c * 5 / 8;
  int y0 = b->y + s * 5 / 8;
  int x1 = b->x + (c >> 4) * far;
  int y1 = b->y + (s >> 4) * far;
  int waver = num_sin(b->age * 23) >> 5;
  open_dark();
  skin_limb(x0, y0, 900, x1, y1, EYE_WIDE * 256 + 260 + waver, C_INK + 1);
  skin_layer = 2;
  skin_limb(x0, y0, 700, x1, y1, EYE_WIDE * 256 + waver, SKIN_GLOOM);
  /* Rings of what it swallows run towards it. */
  skin_layer = 3;
  for (int i = 0; i < 6; i++){
    int at = far * ((i * 43 - b->age * 3) & 255) >> 8;
    int wide = 700 + (EYE_WIDE * 256 - 700) * at / far;
    int mx = b->x + (c >> 4) * at;
    int my = b->y + (s >> 4) * at;
    if (at < 14) continue;
    skin_limb(mx - (s * wide >> 12), my + (c * wide >> 12), 150, mx + (s * wide >> 12), my - (c * wide >> 12), 150, SKIN_FIRE(HUE_DAMP, 1));
  }
  skin_close(0);
}

/* The knot of the dark that it sits in, its look, and the painted eye in front of both. */
static void eye_draw(struct Beast* b){
  int hurt = b->flash * 26;
  if (b->state == EYE_STARES) eye_beam(b);
  open_dark();
  /* It sits in a knot of the dark that holds on to the wall. */
  for (int i = 0; i < 9; i++){
    int a = i * TURN / 9 + 40;
    int r = 6500 + (num_sin(b->age * 5 + i * 200) >> 3);
    skin_limb(b->x + num_cos(a), b->y + num_sin(a) * 3 / 4, 1500, b->x + (num_cos(a) * (r >> 4) >> 8), b->y + (num_sin(a) * (r >> 4) >> 8) * 7 / 8, 500, i & 1 ? C_INK : C_INK + 1);
  }
  skin_close(b->flash);
  skin_open();
  int tilt = num_clamp(num_turn(b->c ? TURN / 2 : 0, b->a), -60, 60);
  if (b->state == EYE_SHUT) act_draw(watch_shut, b->age, b->x, b->y, 0, b->c, 256);
  else if (b->state == EYE_OPENS) act_draw(watch_opens, b->timer, b->x, b->y, 0, b->c, 256);
  else if (b->state == EYE_SHUTS) act_draw(watch_opens, 50 - b->timer * 50 / 30, b->x, b->y, 0, b->c, 256);
  else if (b->state == EYE_DAZZLED) act_draw(watch_blinks, b->timer % 26, b->x + num_spread(130 + hurt), b->y + num_spread(hurt + 1), tilt / 2, b->c, 256);
  else act_draw(watch_stares, b->age, b->x + num_spread(hurt + 1), b->y + num_spread(hurt + 1), tilt / 2, b->c, 256);
  skin_close(b->state == EYE_DAZZLED ? num_max(8, b->flash) : b->flash);
  if (b->state != EYE_SHUT) fire_lamp(b->x + num_cos(b->a) * 3 / 2, b->y + num_sin(b->a) * 3 / 2, 14, b->state == EYE_DAZZLED ? HUE_MAGNESIUM : friends ? HUE_CARBON : HUE_DAMP, 620);
  /* His own fire shines out of the one that has drunk it. */
  int holds = num_min(eye_holds[b->f & 31], EYE_GIVES * MOTE_WORTH);
  if (holds > MOTE_WORTH) fire_lamp(b->x, b->y, 12, saved.hue, 300 + holds / 2 + (num_sin(b->age * 17) >> 5));
}

/* What it has drunk comes out again. Of those that keep deep blue a light flies over to it, and when that of the last of
 * them is there their trial is over, see tick in stratum7.c. They stay out for good: what is paid is paid, also for whoever
 * goes out himself before the others are. */
#define KEEPERS 3                    /* the first of them all */
static void eye_dies(struct Beast* b){
  mote_add(MOTE_FLAME, b->x, b->y, num_min(eye_holds[b->f & 31] / MOTE_WORTH, EYE_GIVES));
  eye_holds[b->f & 31] = 0;
  eyes_out |= 1 << (b->f & 31);
  if (!at_large() && b->f < KEEPERS){
    drop_paid(HUE_SULPHUR, b->x, b->y);
    game_do(b->thing);
  }
  burst(b, 22, 200, HUE_SULPHUR);
  spark_burst(SPARK_SPARK, b->x, b->y, 30, 1300, 0, -200, 50, fire_tone(HUE_DAMP, 6), 2);
  game_shake(1200);
}

/* ---- A mask, and what holds it up ----
 *
 * It has seen three faces and tries them on: a: which; b: ticks until it changes;
 * d: dives so far, one after the other; e: from the map, 1: it hangs asleep in the air at
 * its place until he is close or hits it */

#define MASK_CALM 0                  /* a moth that never was one: dives */
#define MASK_GLAD 1                  /* somebody who throws things */
#define MASK_LOST 2                  /* a long one that comes straight through */
#define MASK_FLOATS 0
#define MASK_TURNS 1
#define MASK_WARNS 2
#define MASK_STRIKES 3
#define MASK_STAYS 330               /* ticks with one face */
#define MASK_WARN 32
#define MASK_LINKS 13
#define MASK_HEARS 115               /* cells: so close he wakes one that is asleep */

/* Masks that hang on a wall, one at every place where the map has one for a wave of a fight. They come off their
 * nails when it is their turn. */
#define NAILS 32
struct Nail {
  int x;                             /* cells */
  int y;
  int face;
  int brawl;                         /* the thing whose fight takes it off */
  int gone;
};
static struct Nail nails[NAILS];
static int nail_count;

/* Hang up those that the waves of fights will take: each belongs to the fight before it in the map's list. */
static void find_nails(void){
  int fight = 0;
  nail_count = 0;
  for (int i = 0; i < land->things && nail_count < NAILS; i++){
    struct Thing* t = &land->thing[i];
    if (thing_same(t->kind, "brawl")) fight = i;
    if (!thing_same(t->kind, "wave") || !thing_same(t->word, "mask")) continue;
    struct Nail* n = &nails[nail_count++];
    n->x = t->x;
    n->y = t->y;
    n->face = i % 3;
    n->brawl = fight;
    n->gone = 0;
  }
}

/* They turn while nobody looks, and tremble now and then when he is close. */
static void draw_nails(void){
  for (int i = 0; i < nail_count; i++){
    struct Nail* n = &nails[i];
    int x = n->x << 8;
    int y = n->y << 8;
    if (n->gone || !game_near(x, y, 20) || game_done(n->brawl)) continue;
    int far = num_abs(wick.x - x) + num_abs(wick.y - y) >> 8;
    /* They hang still, until one looks away: then they have turned a little. */
    int turned = num_clamp(wick.x - x >> 9, -36, 36) * (((play.time + i * 77) >> 6) % 5 > 1);
    int stirs = far < 150 && (play.time + i * 50) % 170 < 12 ? num_spread(16) : 0;
    skin_open();
    skin_limb(x, y - 5300, 260, x, y - 4200, 200, SKIN_IRON);
    skin_layer = 2;
    skin_part(n->face == MASK_CALM ? part_calm : n->face == MASK_GLAD ? part_glad : part_lost, x, y, turned + stirs, n->face & 1, 240, 240);
    skin_close(0);
  }
}

/* It has the face of the one that hung where it comes from, and that one is gone from its nail. */
static void mask_begin(struct Beast* b){
  b->a = num_random(3);
  for (int i = 0; i < nail_count; i++){
    struct Nail* n = &nails[i];
    if (num_abs(n->x - (b->home_x >> 8)) > 2 || num_abs(n->y - (b->home_y >> 8)) > 2) continue;
    b->a = n->face;
    n->gone = 1;
  }
  if (b->e) b->a = MASK_CALM;                              /* the one whose eyes are shut */
  b->b = MASK_STAYS;
  if (b->chain < 0) b->chain = chain_new(MASK_LINKS, b->x, b->y);
  b->ny = -256;
}

/* What it does belongs to the face it wears: the moth dives, the glad one throws, the lost one goes straight
 * through him. */
static void mask_think(struct Beast* b){
  int side = wick.x < b->x ? 1 : -1;
  b->facing = -side;
  if (b->e){
    beast_fly(b, (b->home_x - b->x) / 28 + (num_sin(b->age * 5) >> 6), (b->home_y - b->y) / 24 + (num_sin(b->age * 9) >> 6), 26, 2600);
    if (b->far > MASK_HEARS || !b->sees) return;
    b->e = 0;
    b->b = 0;
  }
  if (b->b > 0) b->b--;
  if (b->state == MASK_FLOATS){
    int high = b->a == MASK_CALM ? 62 : b->a == MASK_GLAD ? 34 : 20;
    int wide = b->a == MASK_CALM ? 40 : b->a == MASK_GLAD ? 88 : 110;
    int gx = wick.x + side * (wide << 8) + num_sin(b->age * 5) * 2;
    int gy = wick.y - (high << 8) + num_sin(b->age * 9 + 200);
    /* The moth would rather fly around a light. */
    int light = b->a == MASK_CALM ? light_near(b->x, b->y, 130) : 0;
    int lx;
    int ly;
    int hue;
    if (light && light_where(light, &lx, &ly, &hue)){
      gx = lx + num_cos(b->age * 8) * 8;
      gy = ly + num_sin(b->age * 8) * 5 - 2000;
      if (b->age % 3 == 0) light_drink(light, 1);
      b->timer = num_min(b->timer, 60);
    }
    /* It keeps above what is wet. */
    int under = CELL_MAT(world_at(b->x >> 8, (b->y >> 8) + 18));
    int vy = under >= GAS_END && under < LIQUID_END ? -300 : num_clamp((gy - b->y) / 24, -420, 420);
    beast_fly(b, num_clamp((gx - b->x) / 28, -520, 520), vy, 26, 2600);
    if (b->b <= 0){
      sound_play(SFX_CHOIR, 120, 200 + num_random(120));
      beast_go(b, MASK_TURNS);
    } else if (b->timer > (b->d ? 14 : 62) && b->sees && b->far < 170){
      sound_play(SFX_WARN, 170, b->a == MASK_CALM ? 300 : b->a == MASK_GLAD ? 260 : 200);
      beast_go(b, MASK_WARNS);
    }
  } else if (b->state == MASK_TURNS){
    beast_fly(b, 0, -60, 20, 2600);
    if (b->timer == 14) b->a = (b->a + 1) % 3;
    if (b->timer > 34){
      b->b = MASK_STAYS;
      beast_go(b, MASK_FLOATS);
    }
  } else if (b->state == MASK_WARNS){
    beast_fly(b, -b->facing * 90, -100, 24, 2600);
    if (b->timer < MASK_WARN) return;
    if (b->a == MASK_GLAD){
      /* Three drops in an arc, so that there is room between them. */
      for (int i = 0; i < 3; i++){
        int vx;
        int vy;
        beast_lob(b, 30, 44 + i * 8, &vx, &vy);
        struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, b->x + b->facing * 2000, b->y + 1200, num_clamp(vx, -900, 900), num_clamp(vy, -1000, 600), 10, 150);
        s->mat = GLOOM;
        s->size = 700;
        s->colour = C_INK + 1;
      }
      sound_play(SFX_SPAT, 200, 220);
    } else {
      beast_aim(b, b->a == MASK_CALM ? 1150 : 1500, &b->vx, &b->vy);
      sound_play(SFX_WHOOSH, 190, b->a == MASK_CALM ? 330 : 190);
    }
    beast_go(b, MASK_STRIKES);
  } else {
    if (b->a == MASK_GLAD) beast_fly(b, -b->facing * 120, 0, 30, 2600);
    else beast_fly(b, b->vx, b->vy, 0, 2400);
    if (b->timer > (b->a == MASK_LOST ? 40 : 26)){
      /* The moth comes back at once, twice; then it has to rest. */
      b->d = b->a == MASK_CALM ? (b->d + 1) % 3 : 0;
      beast_go(b, MASK_FLOATS);
    }
  }
}

/* Under fire it changes its face sooner. */
static int mask_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points > 3){
    bleed(x, y, 6, 700);
    sound_play(SFX_GLASS, 90, 420);
    b->b -= 60;
    b->e = 0;
  }
  return points;
}

/* What is behind the mask, twice: larger for the cold edge, then dark. */
static void mask_body(struct Beast* b, int more, int colour){
  int x = b->x;
  int y = b->y;
  int t = b->age;
  if (b->a == MASK_CALM){
    /* Wings that are only strokes, and too many of them. */
    int beat = num_sin(t * (b->state == MASK_STRIKES ? 20 : 42)) >> 4;
    for (int s = -1; s <= 1; s += 2){
      for (int k = 0; k < 4; k++){
        int a = (s > 0 ? 0 : TURN / 2) - s * (60 + beat / 2 - k * 88);
        int long_ = 8400 - k * 1000;
        int ex = x + (num_cos(a) * (long_ >> 4) >> 8);
        int ey = y + (num_sin(a) * (long_ >> 4) >> 8);
        skin_limb(x + s * 700, y + 500, 1200 + more, ex, ey, 420 + more, colour);
        skin_limb(ex, ey, 420 + more, ex + s * 900, ey + 2600, 160 + more / 2, colour);
      }
    }
    skin_limb(x, y, 1500 + more, x - b->vx, y + 5200, 300 + more / 2, colour);
  } else if (b->a == MASK_GLAD){
    /* Two legs and two arms, all of the wrong length. */
    int walk = num_sin(t * 9);
    skin_limb(x, y + 1000, 1700 + more, x, y + 5600, 1300 + more, colour);
    for (int s = -1; s <= 1; s += 2){
      int kx = x + s * 1500 + (walk * s >> 3);
      skin_limb(x + s * 500, y + 5400, 800 + more, kx, y + 8200, 520 + more, colour);
      skin_limb(kx, y + 8200, 520 + more, kx - s * 300, y + 11800 + (walk * s >> 3), 260 + more / 2, colour);
      int up = b->state == MASK_WARNS ? num_min(b->timer * 260, 6200) : b->state == MASK_STRIKES ? num_max(6200 - b->timer * 900, -2000) : 0;
      int hx = x + s * 5200 + (num_cos(t * 7 + s * 90) >> 3);
      int hy = y + 6200 - up;
      skin_limb(x + s * 1200, y + 1800, 760 + more, x + s * 4200, y + 3400 - up / 3, 520 + more, colour);
      skin_limb(x + s * 4200, y + 3400 - up / 3, 520 + more, hx, hy, 460 + more, colour);
      for (int f = -1; f <= 1; f++) skin_limb(hx, hy, 300 + more, hx + s * 900 + f * 500, hy + (up ? -900 : 1100), 110 + more / 2, colour);
    }
  } else if (b->chain >= 0){
    struct Chain* c = &chains[b->chain];
    for (int k = c->n - 1; k > 0; k--){
      int r = 1700 - k * 100;
      skin_limb(c->x[k], c->y[k], r - 100 + more, c->x[k - 1], c->y[k - 1], r + more, colour);
      if (k % 2 == 0 && k < c->n - 2) skin_limb(c->x[k], c->y[k], 500 + more, c->x[k], c->y[k] - 2600 + k * 120, 120 + more / 2, colour);
    }
  }
}

/* Whatever hangs behind the face is made of the dark; the face alone is something real. */
static void mask_draw(struct Beast* b){
  chain_follow(b->chain, b->x, b->y + 600, 900);
  open_dark();
  mask_body(b, 210, C_INK + 2);
  skin_layer = 2;
  mask_body(b, 0, C_INK);
  skin_close(b->flash);
  skin_open();
  int face = b->a == MASK_CALM ? part_calm : b->a == MASK_GLAD ? part_glad : part_lost;
  int tilt = (num_sin(b->age * 6) >> 6) + num_clamp(b->vx >> 4, -60, 60);
  if (b->state == MASK_TURNS){
    int k = num_abs(17 - b->timer);
    skin_part(face, b->x, b->y, tilt, 0, 20 + k * 14, 256);
  } else {
    int wide = b->state == MASK_WARNS ? 256 + num_min(b->timer * 3, 60) : 256;
    skin_part(face, b->x + (b->state == MASK_WARNS ? num_spread(90) : 0), b->y, tilt, b->facing < 0, wide, wide);
  }
  skin_close(b->flash);
  fire_lamp(b->x, b->y - 1500, b->state == MASK_WARNS ? 16 : 11, HUE_DAMP, b->state == MASK_WARNS ? 800 : 420);
}

/* The face breaks, and what was behind it runs out. */
static void mask_dies(struct Beast* b){
  burst(b, 16, 120, HUE_CARBON);
  sound_play(SFX_GLASS, 256, 210);
  for (int i = 0; i < 26; i++) splinter(b->x + num_spread(3600), b->y + num_spread(4400), num_spread(900), -num_random(900));
}

/* ---- The mouth ----
 *
 * It lies in its pool with nothing but teeth to be seen, and follows him below. It
 * cannot refuse fire: what he throws while it draws breath goes down its throat, and
 * when that has been enough it chokes and hangs open. Once it has lost enough the dark
 * comes up over the floor of the hall; then it goes wherever that goes, and leaps.
 * a: how far it is open, 0 .. 256; b: which it does next; c: what it has swallowed
 * lately; d: how high it stands above its pool, 1/256 cells; e: how far it goes to
 * either side, cells; f: gloomlings it has let out */

#define MAW_LURKS 0
#define MAW_OPENS 1
#define MAW_SUCKS 2
#define MAW_BITES 3
#define MAW_SPEWS 4
#define MAW_CHOKES 5
#define MAW_LEAPS 6
#define MAW_SPILLS 7
#define MAW_WIDE 9600                /* 1/256 cells from its middle to its corner */
#define MAW_PULLS 150                /* cells */
#define MAW_PIT 64                   /* rows its pit is deep */
#define MAW_FLOOD 30                 /* rows the dark comes to stand above the floor */
#define MAW_NARROW 34                /* how far it goes in the pit, */
#define MAW_WIDER 82                 /* and in the whole hall */
#define MAW_FULL 110                 /* swallowed fire that makes it choke */
#define MAW_RING 52                  /* ticks its teeth can be seen before it leaps, */
#define MAW_LOCKS 16                 /* the last of them without following him */
#define MAW_RISES 13                 /* and until the jaws shut */
#define MAW_LEAP 13000               /* 1/256 cells */
#define HINT_MAW 35
#define MAW_VAIN 4                   /* breaths without a meal that chokes it, before he is told what they are good for */

/* The middle of its mouth. */
static int maw_mouth(struct Beast* b){ return b->y - b->d; }

/* How high its upper jaw stands above that. */
static int maw_high(struct Beast* b){ return 1500 + b->a * 44; }

/* Is he between its teeth? */
static int in_maw(struct Beast* b){
  int y = maw_mouth(b);
  return num_abs(wick.x - b->x) < MAW_WIDE - 1200 && wick.y < y + 1200 && wick.y > y - maw_high(b) + 900;
}

/* The map can give it more room to either side. */
static void maw_begin(struct Beast* b){
  b->shown = 1;
  if (!b->e) b->e = MAW_NARROW;
}

/* The jaws shut. */
static void maw_snaps(struct Beast* b, int dx){
  sound_play(SFX_CLANG, 256, 110);
  game_shake(1200);
  if (in_maw(b) && flame_hurt(15, b->x, maw_mouth(b))) hero_throw(&wick, dx > 0 ? 800 : -800, -1500, 14);
}

static int gulped;                   /* the tick of the last gulp that was heard: a jet is swallowed in many small ones */
static int maw_choked;               /* he has fed it more than it can swallow, and knows how that is done */

/* Everything near it is drawn towards it: he, and what he throws. */
static void maw_draws_breath(struct Beast* b, int dx){
  int mx = b->x;
  int my = maw_mouth(b) - 1200;
  sound_loop(LOOP_WIND, 256);
  sound_loop(LOOP_GLOOM, 230);
  if (b->far < MAW_PULLS && !play.died){
    int pull = 74 - b->far * 40 / MAW_PULLS;
    int l = num_max(b->far, 8);
    if (wick.mode == HERO_FLIES){
      wick.vx = num_clamp(wick.vx + (dx >> 8) * pull / l, -1300, 1300);
      wick.vy = num_clamp(wick.vy + (my - wick.y >> 8) * pull / l, -1300, 1300);
    } else if (wick.mode == HERO_HOLDS && b->timer % 2 == 0){
      /* Along a floor he slides; from a wall close by he is torn off. */
      if (wick.ny < -150) wick.x += dx > 0 ? -130 : 130;
      else if (b->far < 70 && b->timer % 50 == 40) hero_throw(&wick, num_clamp(-dx / 12, -900, 900), -300, 8);
    }
  }
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side != SPIT_OURS || s->way == FLY_ORBIT) continue;
    int sx = mx - s->x >> 8;
    int sy = my - s->y >> 8;
    if (num_abs(sx) > 120 || num_abs(sy) > 120) continue;
    int l = num_length(sx, sy) + 1;
    if (l < 20 && sy < 14){
      /* A meal it will not forget. */
      int meal = s->way == FLY_BOMB ? 60 : s->power * 2;
      int hue = s->hue;
      s->side = 0;
      b->c += meal;
      spark_fire(SPARK_SPARK, mx, my, 14, 1000, 0, -300, hue);
      if (play.time - gulped > 7 || play.time < gulped){
        sound_play(SFX_BLAST_SMALL, 200, 180);
        gulped = play.time;
      }
      beast_harm(b, meal / 2, HUES, mx, my, 0, 0);
      if (!b->kind) return;
      continue;
    }
    s->vx += sx * 130 / l;
    s->vy += sy * 130 / l;
  }
  for (int i = 0; i < 3; i++){
    int a = TURN / 2 + num_random(TURN / 2);
    int r = 40 + num_random(90);
    spark_add(SPARK_DUST, mx + (num_cos(a) >> 4) * r, my + (num_sin(a) >> 4) * r, -(num_cos(a) >> 4) * r / 20, -(num_sin(a) >> 4) * r / 20, 19, skin_mix(60, 80, 96, 0), 1);
  }
}

/* It coughs out dark, and now and then somebody who was in it. */
static void maw_spews(struct Beast* b, int dx){
  b->a = num_min(b->timer * 7, 200);
  if (b->timer > 44 && b->timer % 12 == 0 && b->timer < 110){
    struct Spit* s = spit_add(SPIT_THEIRS, FLY_LOB, HUE_DAMP, b->x, b->y - 1500, num_spread(420) + num_clamp(dx / 90, -260, 260), -1150 - num_random(260), 11, 260);
    s->mat = GLOOM;
    s->size = 900;
    s->colour = C_INK + 1;
    sound_play(SFX_SPAT, 220, 150 + num_random(40));
  }
  if (b->timer == 100 && b->f < 4){
    struct Beast* ling = beast_spawn("gloomling", b->x, b->y - 3000);
    if (ling){
      ling->vx = dx > 0 ? 500 : -500;
      ling->vy = -1000;
      beast_go(ling, LING_LEAPS);
      b->f++;
    }
  }
  if (b->timer > 130) beast_go(b, MAW_LURKS);
}

/* First only a ring of teeth below him, which stands still for a moment; then all of it
 * comes up out of the dark, and shuts. */
static void maw_leaps(struct Beast* b, int dx){
  int t = b->timer - MAW_RING;
  if (t < 0){
    b->a = num_min(b->timer * 4, 96);
    if (b->timer < MAW_RING - MAW_LOCKS) b->x += num_clamp(dx / 9, -520, 520);
    if (b->timer == MAW_RING - MAW_LOCKS) sound_play(SFX_WARN, 220, 170);
    game_shake(b->timer * 8);
    if (b->timer % 3 == 0) bleed(b->x + num_spread(MAW_WIDE), b->y - 600, 2, 500);
  } else if (t < MAW_RISES){
    if (!t){
      sound_play(SFX_ROAR, 240, 190);
      bleed(b->x, b->y - 1000, 24, 1500);
    }
    b->a = 256;
    b->d += (MAW_LEAP - b->d) / 3;
  } else if (t == MAW_RISES) maw_snaps(b, dx);
  else {
    b->a = num_max(b->a - 60, 0);
    if (t > MAW_RISES + 12) b->d = num_max(b->d - 60 * (t - MAW_RISES - 12), 0);
    if (b->d) return;
    bleed(b->x, b->y - 1000, 20, 1200);
    sound_play(SFX_SPLASH, 220, 160);
    beast_go(b, MAW_LURKS);
  }
}

/* In its pit it goes round three things in turn; once the floor is under the dark every second one is a leap. */
static void maw_think(struct Beast* b){
  int home = b->home_x >> 8;
  int floor = b->home_y >> 8;
  int wild = b->e > MAW_NARROW;
  int dx = num_clamp(wick.x - b->x, -60000, 60000);
  /* Its pool stays full while it lives; where light has burnt a hole into it it lies deeper. */
  dark_feed(home, floor + 8, MAW_PIT);
  if (wild) dark_feed(home, floor - 20, MAW_FLOOD);
  int top = dark_surface(b->x >> 8, floor - 60, 130);
  if (top > 0) b->y += ((top << 8) + 500 - b->y) / 8;
  else b->y = num_min(b->y + 300, b->home_y + (MAW_PIT - 14 << 8));
  b->x = num_clamp(b->x, b->home_x - (b->e << 8), b->home_x + (b->e << 8));
  b->shown = b->a > 100;
  if (b->state == MAW_LURKS){
    b->a = num_max(b->a - 8, 0);
    b->x += num_clamp(dx / 30, -230 - wild * 90, 230 + wild * 90);
    if (b->age % 7 == 0) spark_add(SPARK_DUST, b->x + num_spread(MAW_WIDE), b->y - 300, num_spread(80), -60, 26, skin_mix(30, 44, 60, 0), 1);
    if (b->life * 10 < b->most * 6 && !wild){
      sound_play(SFX_ROAR, 256, 120);
      beast_go(b, MAW_SPILLS);
      return;
    }
    if (b->timer < 80 || b->far > 190 || play.died) return;
    b->b++;
    if (wild && b->b & 1){
      sound_play(SFX_SLURP, 230, 120);
      beast_go(b, MAW_LEAPS);
      return;
    }
    sound_play(SFX_ROAR, 220, 150);
    sound_play(SFX_WARN, 190, 150);
    beast_go(b, b->b % 3 == 0 ? MAW_SPEWS : MAW_OPENS);
  } else if (b->state == MAW_OPENS){
    b->a = num_min(b->timer * 7, 256);
    if (b->timer % 8 == 0) game_shake(260);
    if (b->timer > 42) beast_go(b, MAW_SUCKS);
  } else if (b->state == MAW_SUCKS){
    b->a = 256;
    if (b->timer % 3 == 0) b->c = num_max(b->c - 1, 0);
    maw_draws_breath(b, dx);
    if (!b->kind) return;
    if (b->c > MAW_FULL){
      sound_play(SFX_BOSS_HURT, 200, 200);
      damp_learnt(HINT_MAW);
      maw_choked = 1;
      beast_go(b, MAW_CHOKES);
    } else if (b->timer > 130 || (b->timer > 12 && in_maw(b))){
      if (!maw_choked) damp_fails(HINT_MAW, MAW_VAIN);
      beast_go(b, MAW_BITES);
    }
  } else if (b->state == MAW_BITES){
    if (b->timer == 1) maw_snaps(b, dx);
    b->a = num_max(b->a - 60, 0);
    if (b->timer > 60) beast_go(b, MAW_LURKS);
  } else if (b->state == MAW_SPEWS) maw_spews(b, dx);
  else if (b->state == MAW_LEAPS) maw_leaps(b, dx);
  else if (b->state == MAW_SPILLS){
    /* The dark comes up over the floor. */
    b->a = 150 + (num_sin(b->timer * 30) >> 6);
    b->e = num_min(MAW_NARROW + b->timer, MAW_WIDER);
    if (b->timer % 6 == 0) bleed(b->x + num_spread(MAW_WIDE), b->y - 1500, 5, 1300);
    game_shake(700);
    if (b->timer > 110) beast_go(b, MAW_LURKS);
  } else {
    /* It hangs open and coughs up what it had. */
    b->a = 210 + (num_sin(b->timer * 40) >> 7);
    b->c = 0;
    if (b->timer % 5 == 0) spark_fire(SPARK_SPARK, b->x + num_spread(3000), b->y - 1000, 6, 900, 0, -700, num_random(HUES));
    if (b->timer > 120) beast_go(b, MAW_LURKS);
  }
}

/* Its lips are hard, and one hears and sees that they are: fire rings on them. What goes down its throat, and all that
 * hits it while it chokes, counts in full; what hits an open mouth from outside meets more teeth than flesh. */
static int maw_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points < 3) return points;
  int inside = hue == HUES || b->state == MAW_CHOKES;
  if (!inside && (b->a <= 150 || b->state == MAW_SPILLS)){
    sound_play(SFX_CLANG, 80, 400);
    spark_burst(SPARK_GLINT, x, y, 5, 700, 0, -60, 14, skin_tone[SKIN_BONE], 1);
    return points / 6;
  }
  bleed(x, y, 7, 800);
  return inside ? points : points / 3;
}

/* From its upper teeth down to the pool, over its whole width. While it draws breath there is nothing between them
 * that would stop what flies in. */
static int maw_touches(struct Beast* b, int x, int y, int r){
  int my = maw_mouth(b);
  if (b->state == MAW_SUCKS && y < my) return 0;
  return num_abs(x - b->x) < MAW_WIDE + r && y > my - maw_high(b) - 1500 - r && y < b->y + 3500 + r;
}

/* The rim of the mouth: from angle `from` on, `steps` steps of 1/24 of a turn. */
static void maw_lip(struct Beast* b, int x, int from, int steps, int r, int colour){
  int up = maw_high(b);
  int low = 900 + b->a * 7;
  int px = 0;
  int py = 0;
  for (int i = 0; i <= steps; i++){
    int a = from + i * TURN / 24;
    int s = num_sin(a) >> 4;
    int qx = x + (num_cos(a) >> 4) * (MAW_WIDE >> 4) / 16;
    int qy = maw_mouth(b) + s * ((s < 0 ? up : low) >> 4) / 16 + (num_sin(b->age * 6 + i * 150) >> 5);
    int fat = r + (i & 1) * 180;
    if (i) skin_limb(px, py, fat, qx, qy, fat, colour);
    px = qx;
    py = qy;
  }
}

/* One tooth on the rim, at angle a, leaning inwards; seed makes it longer or shorter than the next one. */
static void maw_tooth(struct Beast* b, int x, int a, int seed){
  int up = maw_high(b);
  int low = 900 + b->a * 7;
  int s = num_sin(a) >> 4;
  int px = x + (num_cos(a) >> 4) * (MAW_WIDE >> 4) / 16;
  int py = maw_mouth(b) + s * ((s < 0 ? up : low) >> 4) / 16;
  int inward = num_turn(s < 0 ? 0 : TURN / 2, a + TURN / 4 & (TURN - 1)) / 2;
  int angle = (s < 0 ? 0 : TURN / 2) + inward + (num_sin(b->age * 7 + seed * 300) >> 8);
  skin_part(part_tooth, px, py + (s < 0 ? 300 : 0), angle & (TURN - 1), seed & 1, 180 + seed * 37 % 70, 140 + seed * 53 % 80 + b->a / 7);
}

/* What it stands on when it has leapt: a column of dark that swings, wide where it
 * comes out of the pool and where the jaws sit on it. */
#define NECK_PARTS 7
static void maw_neck(struct Beast* b, int x, int more, int colour){
  int r = b->d / (NECK_PARTS * 2) + 500 + more;
  for (int k = 0; k < NECK_PARTS; k++){
    int up = b->d * k / (NECK_PARTS - 1);
    int waist = num_sin(k * TURN / 2 / (NECK_PARTS - 1));
    int half = 8200 - waist * 5 / 4 + (num_sin(b->age * 17 + k * 190) >> 4) + more - r;
    int bend = (num_sin(b->age * 12 + k * 90) >> 3) * waist / 1024;
    skin_limb(x + bend - half, b->y - up + (k ? 0 : 400), r, x + bend + half, b->y - up + (k ? 0 : 400), r, colour);
  }
}

/* In front of the far lip and the throat is what it has swallowed, and in front of that the near lip. */
static void maw_draw(struct Beast* b){
  int open = b->a;
  int choking = b->state == MAW_CHOKES;
  int x = b->x + (b->state == MAW_OPENS || b->state == MAW_SPILLS || choking ? num_spread(150) : 0) + num_spread(b->flash * 30 + 1);
  int y = maw_mouth(b);
  int up = maw_high(b);
  open_dark();
  if (b->d > 1500){
    maw_neck(b, x, 300, C_INK + 2);
    skin_layer = 2;
    maw_neck(b, x, 0, C_INK);
    skin_layer = 1;
  }
  /* The far lip, and what is behind it. */
  maw_lip(b, x, TURN / 2, 12, 1750, C_INK + 2);
  skin_layer = 2;
  maw_lip(b, x, TURN / 2, 12, 1500, C_INK);
  skin_layer = 3;
  for (int k = 0; k < 7; k++){
    int a = k * TURN / 28;
    int half = (num_cos(a) >> 4) * (MAW_WIDE - 1000 >> 4) / 16;
    int at = y - (num_sin(a) >> 4) * (up - 700 >> 4) / 16;
    int r = 700 + up / 9;
    skin_limb(x - half, at, r, x + half, at, r, SKIN_GLOOM);
  }
  skin_close(b->flash);
  skin_open();
  if (open > 60){
    /* Far down in it all it ever swallowed still burns, a little of every colour. */
    int fast = b->state == MAW_SUCKS ? 11 : choking ? 23 : 4;
    int tone = choking ? 5 + (b->age >> 2 & 1) : open > 200 ? 3 : 2;
    for (int i = 0; i < 8; i++){
      int a = b->age * fast + i * TURN / 8;
      int r = 3 + (i * 37 + b->age / 3) % 9;
      skin_ball(x + num_cos(a) * r / 9, y - up / 2 + num_sin(a) * r / 16, (190 + r * 20) * (choking ? 2 : 1), SKIN_FIRE(i, tone));
    }
  }
  skin_layer = 2;
  for (int i = 0; i < 8; i++) maw_tooth(b, x, TURN / 2 + 34 + i * 64, i);
  skin_close(b->flash);
  /* The near lip and its teeth are in front of everything. */
  open_dark();
  maw_lip(b, x, 0, 12, 1750, C_INK + 2);
  skin_layer = 2;
  maw_lip(b, x, 0, 12, 1500, C_INK);
  skin_close(b->flash);
  skin_open();
  for (int i = 0; i < 7; i++) maw_tooth(b, x, 58 + i * 66, i + 9);
  skin_close(b->flash);
  if (choking) fire_lamp(b->x, y - up / 2, 30, b->age >> 3 & 7, 1300 + num_random(500));
  else if (open > 40) fire_lamp(b->x, y - up / 2, 24, HUE_DAMP, open * 5);
}

/* It bursts, and everything it ever swallowed flies out of it. */
static void maw_dies(struct Beast* b){
  int y = maw_mouth(b);
  game_taught();
  for (int i = 0; i < 7; i++) bleed(b->x + num_spread(MAW_WIDE), y - num_random(3000), 12, 1300);
  for (int i = 0; i < 40; i++) splinter(b->x + num_spread(MAW_WIDE), y - num_random(3000), num_spread(1100), -500 - num_random(1200));
  /* All it had swallowed is free again. */
  for (int i = 0; i < HUES; i++) spark_fire(SPARK_SPARK, b->x, y - 2000, 16, 1900, num_spread(300), -900, i);
  game_flash(60);
  game_shake(2400);
  sound_play(SFX_BOSS_DIES, 190, 280);
  burst(b, 40, 240, HUE_CARBON);
}

/* ---- All of it ---- */

/* Looks up the painted parts and the moves of all of them; whenever the looks of a world have been read. */
void shadows_dress(void){
  reach_gropes = act_find("reach-gropes");
  reach_grabs = act_find("reach-grabs");
  watch_shut = act_find("watch-shut");
  watch_opens = act_find("watch-opens");
  watch_stares = act_find("watch-stares");
  watch_blinks = act_find("watch-blinks");
  part_calm = skin_figure("mask-calm");
  part_glad = skin_figure("mask-glad");
  part_lost = skin_figure("mask-lost");
  part_tooth = skin_figure("tooth");
}

/* A new world: how much a watching eye bears depends on where it is met, and the nails of the masks are found again. */
void foes_begin(void){
  watcher->life = at_large() ? EYE_FRAIL : EYE_LIFE;
  find_nails();
}

/* Is thing number i of the map one of the eyes that keep deep blue? */
static int is_keeper(int i){
  struct Thing* t = &land->thing[i];
  return thing_same(t->kind, "foe") && thing_same(t->word, "watcher") && t->more < KEEPERS;
}

/* A tick of the day: whoever comes in from the map to hunt is not there, and the eyes, all of them again, only look after
 * him. */
void foes_day(void){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && (b->kind->flags & KIND_DAMP) && !(b->kind->flags & KIND_CALM) && b->kind != watcher) b->kind = NULL;
  }
  if (friends) return;
  friends = 1;
  for (int i = 0; i < land->things; i++) if (is_keeper(i)) thing_again("foe", land->thing[i].x, land->thing[i].x);
  for (int i = 0; i < nail_count; i++) nails[i].gone = 1;
}

/* After a rest everybody is as before: they hunt again, and every mask hangs on its nail. Only the eyes that keep deep blue
 * do not come back once they are out. */
void foes_rest(void){
  friends = 0;
  eyes_out = 0;
  for (int i = 0; i < EYES; i++) eye_holds[i] = 0;
  for (int i = 0; i < nail_count; i++) nails[i].gone = 0;
  if (at_large()) return;
  for (int i = 0; i < land->things; i++){
    if (!is_keeper(i) || !game_done(i)) continue;
    eyes_out |= 1 << land->thing[i].more;
    thing_fell(i);
  }
}

/* What of them belongs to the room behind Wick: the nails on which the masks hang. */
void shadows_draw(void){ draw_nails(); }

#define BIT(hue) (1 << (hue))
/* Registers all kinds of this stratum but those that have a file of their own. */
void shadows_init(void){
  struct Kind* k = beast_kind("gloomling", 34, 1700, 6, ling_think, ling_draw);
  k->embers = 3;
  k->motes = 1;
  k->weak = BIT(HUE_SODIUM);
  k->flags = KIND_DAMP;
  k->struck = ling_struck;
  k->touches = ling_touches;
  k->dies = ling_dies;
  k = beast_kind("reacher", 115, 2700, 0, arm_think, arm_draw);
  k->begin = arm_begin;
  k->embers = 12;
  k->motes = 3;
  k->weak = BIT(HUE_POTASSIUM) | BIT(HUE_MAGNESIUM);
  k->flags = KIND_DAMP | KIND_HIDDEN | KIND_SWIMS;
  k->struck = arm_struck;
  k->touches = arm_touches;
  k->dies = arm_dies;
  k->line = "A reacher. It grabs when its palm lights up: leap until it lets go. Beside a burning light it stays down.";
  k = watcher = beast_kind("watcher", EYE_LIFE, 5000, 0, eye_think, eye_draw);
  k->begin = eye_begin;
  k->embers = 20;
  k->motes = 5;
  k->weak = BIT(HUE_SULPHUR);
  k->flags = KIND_DAMP | KIND_WET | KIND_FIRM;
  k->struck = eye_struck;
  k->dies = eye_dies;
  k = beast_kind("mask", 260, 3700, 9, mask_think, mask_draw);
  k->begin = mask_begin;
  k->top = 27;
  k->embers = 18;
  k->motes = 4;
  k->weak = BIT(HUE_MAGNESIUM);
  k->flags = KIND_DAMP | KIND_FLIES | KIND_ROOM;
  k->struck = mask_struck;
  k->dies = mask_dies;
  k->line = "A mask. It does what its face says: asleep it dives, grinning it throws, wailing it charges. White fire hurts it.";
  k = beast_kind("maw", 1200, 6000, 0, maw_think, maw_draw);
  k->begin = maw_begin;
  k->top = 62;                       /* above its upper lip when it is open */
  k->voice = 140;
  k->embers = 50;
  k->motes = 8;
  k->flags = KIND_DAMP | KIND_HIDDEN | KIND_WET | KIND_SWIMS | KIND_FIRM;
  k->struck = maw_struck;
  k->touches = maw_touches;
  k->dies = maw_dies;
}
