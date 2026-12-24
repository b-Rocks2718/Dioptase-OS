/* Wick's fire: life, light and weapon; see flame.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "grip.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "spit.h"
#include "thing.h"
#include "sound.h"
#include "flame.h"
#include "teach.h"
#include "deep.h"

#define POINT 16                     /* play.flame counts sixteenths of points */
#define EMBER_TICKS 330              /* the last ember */
#define EMBER_REACH 9                /* cells within which it still lights what burns */
#define SAFE_TICKS 66                /* after a blow */

/* The spit of each hue: ticks until the next, speed, harm in points, ticks it
 * flies, and how hard it pushes back whoever spits it. */
static short spit_rest[HUES]  = {13, 16, 25, 25, 17, 30, 17, 23};
static short spit_speed[HUES] = {1450, 1700, 1150, 1500, 950, 3000, 1250, 1050};
static short spit_harm[HUES]  = {10, 8, 7, 5, 7, 18, 7, 8}; /* violet finds its foe by itself and pays for that */
static short spit_life[HUES]  = {62, 80, 70, 17, 110, 40, 60, 110};
static short spit_kick[HUES]  = {40, 40, 90, 620, 30, 260, 40, 60};

/* The jet: two drops in a tick, which light what they meet, but only one of them every JET_STRIKES ticks hurts, as
 * a spit does. From close by that is about twice what spitting does, and it costs flame. */
#define JET_STRIKES 6
static short jet_harm[HUES]   = {9, 7, 5, 9, 7, 10, 7, 7};

/* Forms: what one costs, points (the jet: per second). */
static short form_price[FORMS] = {11, 20, 15, 22, 18, 16};

/* Braziers that stand around. */
struct Brazier {
  int life;
  int x;
  int y;
  int vy;
  int hue;
  int wait;
};
static struct Brazier braziers[2];
static int jetting;                  /* ticks since the jet began */
static int bubble;                   /* ticks for which a nova still keeps water away */
static int firing;                   /* ticks the head keeps aiming after a spit */
static int last_blow;                /* number of the tick */

void flame_reset(void){
  play.flame = game_most();
  play.ember = 0;
  play.safe = 60;
  play.cool = 0;
  play.form_cool = 0;
  play.died = 0;
  play.cold = 0;
  play.warm = 0;
  play.smothered = 0;
  play.watch = 0;
  play.still = 0;
  jetting = 0;
  bubble = 0;
  for (int i = 0; i < BRAZIERS; i++) braziers[i].life = 0;
}

int flame_last(void){ return WORN(TALLY_MAUD) ? EMBER_TICKS * 2 : EMBER_TICKS; }

int flame_cost(int form){
  int price = form_price[form];
  return WORN(TALLY_GARTH) ? price * 2 / 3 : price;
}

int flame_power_at(int hue, int heat){ return spit_harm[hue] * (5 + heat) / 5; }

int flame_power(int hue){ return flame_power_at(hue, saved.heat); }

int flame_brazier(int n, int* x, int* y, int* hue){
  struct Brazier* b = &braziers[n];
  *x = b->x;
  *y = b->y - 1300;
  *hue = b->hue;
  return b->life;
}

void flame_brazier_drink(int n, int ticks){
  /* The last tick is left to tend_braziers, which shows how it goes out. */
  if (braziers[n].life) braziers[n].life = num_max(braziers[n].life - ticks, 1);
}

/* Fixed lamps and Wick's flame cannot hold a brazier contact closed. */
int flame_brazier_near(int x, int y, int radius){
  for (int i = 0; i < BRAZIERS; i++){
    if (!braziers[i].life) continue;
    int dx = (braziers[i].x >> 8) - x;
    int dy = (braziers[i].y >> 8) - y;
    if (num_abs(dx) <= radius && num_abs(dy) <= radius && dx * dx + dy * dy <= radius * radius) return 1;
  }
  return 0;
}

/* An ember has found fire: it is a flame again, with part/256 of all it can have, safe
 * for a moment, and those around it are pushed back. */
static void revive(int part){
  play.ember = 0;
  play.flame = num_max(play.flame, game_most() * part >> 8);
  play.safe = 100;
  sound_play(SFX_REVIVE, 256, 256);
  spark_fire(SPARK_EMBER, wick.x, wick.y, 40, 900, 0, -200, saved.hue);
  spit_ring(wick.x, wick.y, 34, saved.hue, 4);
}

void flame_gain(int points){
  if (play.died) return;
  play.flame = num_min(play.flame + points * POINT, game_most());
  if (play.ember) revive(60);
}

static void look_for_fire(void);
static int hope_heard;               /* this ember has heard that there is a fire for it, see show_hope */

/* The fire has gone down to nothing. */
static void gutter(void){
  play.flame = 0;
  if (play.ember || play.died) return;
  if (WORN(TALLY_MARL) && !play.watch){
    play.watch = 1;
    revive(128);
    game_tag(TALLY_MARL);
    return;
  }
  play.ember = flame_last();
  hope_heard = 0;
  look_for_fire();
  play.safe = 40;
  sound_play(SFX_LAST_EMBER, 256, 256);
  spark_burst(SPARK_DUST, wick.x, wick.y, 24, 500, 0, -120, 50, skin_mix(70, 66, 70, 0), 1);
}

void flame_drain(int sixteenths){
  if (play.safe > 60) return;
  play.flame -= sixteenths;
  if (play.flame <= 0) gutter();
}

/* Another tick in which something takes from him what he cannot see go. */
static void tell_drink(void){ play.drunk = num_min(play.drunk + 3, DRUNK_MOST); }

void flame_drinks(int sixteenths){
  tell_drink();
  flame_drain(sixteenths);
}

int flame_hurt(int points, int x, int y){
  if (play.safe || play.died || play.held) return 0;
  game_alarm();
  if (WORN(TALLY_DAGNY) && play.shield == 0){
    play.shield = 780;
    play.safe = 40;
    game_tag(TALLY_DAGNY);
    sound_play(SFX_CLANG, 230, 380);
    spark_fire(SPARK_SPARK, wick.x, wick.y, 30, 1200, 0, 0, HUE_SODIUM);
    game_stop(3);
    return 1;
  }
  points = deep_blow(game_blow(points));
  if (WORN(TALLY_PETRA)){
    points -= points / 3;
    game_tag(TALLY_PETRA);
  }
  points = num_max(points, 1);
  play.safe = SAFE_TICKS;
  last_blow = play.time;
  game_shake(700 + points * 40);
  game_stop(points > 8 ? 5 : 3);
  sound_play(SFX_HURT, 256, 240 + num_random(40));
  spark_fire(SPARK_SPARK, wick.x, wick.y, 10 + points, 1100, 0, -200, saved.hue);
  wick.hurt = 18;
  if (play.ember){
    /* An ember goes out at the next blow, but not at once. */
    play.ember = num_max(1, play.ember - 110);
    return 1;
  }
  play.flame -= points * POINT;
  beast_blame(points);
  if (points >= 6){
    int dx = num_clamp(wick.x - x, -30000, 30000);
    int dy = num_clamp(wick.y - y, -30000, 30000);
    int l = num_length(dx, dy);
    if (l < 64){
      dx = -256 * wick.facing;
      dy = 0;
      l = 256;
    }
    hero_throw(&wick, dx * 760 / l, dy * 420 / l - 420, 10);
  }
  if (play.flame <= 0) gutter();
  return 1;
}

void flame_throw(int x, int y, int speed){
  int dx = num_clamp(wick.x - x, -30000, 30000);
  int dy = num_clamp(wick.y - y, -30000, 30000);
  int l = num_length(dx, dy);
  if (play.held || play.died) return;
  if (l < 200){
    dx = 0;
    dy = -256;
    l = 256;
  }
  speed = num_min(speed, 1500);
  if (speed > 400) hero_throw(&wick, wick.vx / 2 + dx * speed / l, wick.vy / 4 + dy * speed / l - speed / 4, 8);
}

int flame_shaken(void){
  if (play.held || play.died || play.brace || wick.mode != HERO_HOLDS || wick.ny < -170) return 0;
  hero_throw(&wick, wick.nx * 2, 200, 10);
  return 1;
}

/* It was shut in on all sides and has pushed for long enough: all that is around it breaks, but for what nothing
 * ever breaks. */
#define SHELL 8                      /* cells */
#define SHELL_KINDS 4                /* materials at a time */
static void break_out(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int kinds[SHELL_KINDS];
  int count = 0;
  for (int j = -SHELL; j <= SHELL; j += 2){
    for (int i = -SHELL; i <= SHELL; i += 2){
      int mat = CELL_MAT(world_at(x + i, y + j));
      int known = !IS_FIRM(mat) || mat == HARDROCK || mat == BEDROCK || mat == WARD;
      for (int k = 0; k < count; k++) if (kinds[k] == mat) known = 1;
      if (!known && count < SHELL_KINDS) kinds[count++] = mat;
    }
  }
  for (int k = 0; k < count; k++) scene_edit(EDIT_TURN, x, y, SHELL, kinds[k], AIR);
  spark_burst(SPARK_DUST, wick.x, wick.y, 14, 600, 0, 0, 30, skin_mix(96, 92, 90, 0), 2);
  sound_play(SFX_BURROW, 220, 200);
}

/* ---- What is around it ---- */

/* Does this cell warm whoever is close to it? Green fire runs through metal without making it hot. */
static int is_warm(int c){
  int mat = CELL_MAT(c);
  return mat == BURNING || mat == COKE || mat == LAVA || (mat == HOTMETAL && FIRE_HUE(CELL_COL(c)) != HUE_COPPER);
}

/* Fire is food, and that is to be seen before he touches it: while he is hungry, glints come over to him from whatever
 * burns around him. It looks at one place in each tick, and goes round and round. */
#define CALLS_FROM 10                /* cells: closer ones he feels anyway */
#define CALLS_TO 58
#define CALLS_FLIES 18               /* ticks */
#define CALLS_SLOWS 7                /* a glint loses an eighth of its speed in each: on the whole it gets so many times as far as in the first */
static void warmth_calls(void){
  if (play.flame > game_most() * 3 / 4 || play.died || play.held) return;
  int a = play.time * 157 & (TURN - 1);
  int r = CALLS_FROM + play.time * 7 % (CALLS_TO - CALLS_FROM);
  int dx = num_cos(a) * r >> 12;
  int dy = num_sin(a) * r >> 12;
  int c = world_at((wick.x >> 8) + dx, (wick.y >> 8) + dy);
  if (!is_warm(c)) return;
  spark_add(SPARK_GLINT, wick.x + (dx << 8), wick.y + (dy << 8), -dx * 256 / CALLS_SLOWS, -dy * 256 / CALLS_SLOWS, CALLS_FLIES,
            fire_tone(CELL_MAT(c) == LAVA ? HUE_CARBON : FIRE_HUE(CELL_COL(c)), 6), 1 + SPARK_ADD);
}

#define CHOKES 50                    /* ticks between two sounds of a fire that gets no air */

/* Look at 25 cells around the body: what warms, what drains? */
static void feel(void){
  int cx = wick.x >> 8;
  int cy = wick.y >> 8;
  int water = 0;
  int gloom = 0;
  int black = 0;
  int miasma = 0;
  int acid = 0;
  int buried = 0;
  int spike = 0;
  int gas = 0;
  int fuel = 0;
  play.warm = 0;
  warmth_calls();
  for (int j = -8; j <= 8; j += 4){
    for (int i = -8; i <= 8; i += 4){
      int c = world_at(cx + i, cy + j);
      int mat = CELL_MAT(c);
      if (!mat) continue;
      if (is_warm(c)){
        play.warm++;
        if (play.flame < game_most() && num_random(40) == 0)
          spark_add(SPARK_GLINT, (cx + i) << 8, (cy + j) << 8, -i * 40, -j * 40, 12, fire_tone(mat == LAVA ? HUE_CARBON : FIRE_HUE(CELL_COL(c)), 6), 1 + SPARK_ADD);
      } else if (mat == WATER || mat == GLOW) water++;
      else if (mat == GLOOM) gloom++;
      else if (mat == BLACKDAMP) black++;
      else if (mat == MIASMA) miasma++;
      else if (mat == ACID) acid++;
      else if (mat == FIREDAMP) gas++;
      else if (mat == OIL || mat == TAR || mat == WAX) fuel++;
      if (num_abs(i) < 8 && num_abs(j) < 8){
        if (mat == SPIKE) spike = 1;
        else if (mat >= LIQUID_END && mat < LOOSE_END) buried++;
      }
    }
  }
  play.cold = water + gloom + black;
  play.drunk = num_max(play.drunk - 1, 0);
  play.smothered = black > 5 && saved.hue != HUE_POTASSIUM && saved.hue != HUE_MAGNESIUM;
  wick.slow = (gloom > 8 ? 34 : gloom > 3 ? 18 : 0) + (play.ember ? 28 : 0);
  /* A naked flame, in a mine. */
  if (gas > 2 && !play.ember && saved.hue != HUE_CRYOLITE && wick.age % 5 == 0) scene_edit(EDIT_FIRE, cx, cy, 5, saved.hue, 150);
  if (spike) flame_hurt(12, wick.x + (wick.vx >> 1), wick.y + num_max(wick.vy, 300));
  if (acid > 1) flame_hurt(8, wick.x, wick.y + 500);
  /* Loose ground that has come down on it is pushed aside. */
  if (buried > 4 && wick.age % 3 == 0) scene_edit(EDIT_DIG, cx, cy, 6, 0, 6);

  if (play.warm){
    /* Fire is food. */
    int gain = num_min(2 + play.warm / 3, 8);
    if (WORN(TALLY_ILSE)){
      gain *= 2;
      if (play.flame < game_most()) game_tag(TALLY_ILSE);
    }
    if (play.ember) flame_gain(12);
    else play.flame = num_min(play.flame + gain, game_most());
    return;
  }
  if (play.ember){
    /* It has hardly any heat left, but enough for dry wood, for coal or oil: and what burns feeds it. */
    if (wick.age % 12 == 0){
      int hue = saved.hue == HUE_CRYOLITE ? HUE_CARBON : saved.hue;
      scene_edit(EDIT_KINDLE, cx, cy, EMBER_REACH, hue, 40);
      if (fuel) scene_edit(EDIT_FIRE, cx, cy, EMBER_REACH, hue, 90);
    }
    return;
  }
  int cold = 0;
  if (water > 5) cold += water > 15 ? 2 : 1;
  if (cold && WORN(TALLY_NILS)){
    cold = cold * (wick.age & 1);
    game_tag(TALLY_NILS);
  }
  if (gloom > 3){
    int bite = gloom > 11 ? 4 : 2;
    if (WORN(TALLY_SIV)){
      bite /= 2;
      game_tag(TALLY_SIV);
    }
    cold += bite;
    if (wick.age % 30 == 0) sound_play(SFX_SLURP, 70 + gloom * 5, 256);
    /* One sees where it goes: it falls out of him, down into the dark. */
    tell_drink();
    spark_add(SPARK_GLINT, wick.x + num_spread(1900), wick.y + num_spread(1300), num_spread(50), 180 + num_random(320), 34, fire_tone(saved.hue, 6), 1 + (wick.age & 1) + SPARK_ADD);
    /* Its body burns its way through it. */
    if (wick.age % 4 == 0) scene_edit(EDIT_FIRE, cx, cy, 6, saved.hue, 50);
  }
  if (black > 5){
    cold += 1;
    /* That it is the air one sees by him: his fire is low (flame_draw) and sputters, and rises from him in grey puffs. */
    tell_drink();
    if (wick.age % CHOKES == 0) sound_play(SFX_FIZZLE, 100, 200);
    if (wick.age % 5 == 0) spark_add(SPARK_EMBER, wick.x + num_spread(1700), wick.y - 900, num_spread(60), -240, 50, skin_mix(118, 134, 100, 0), 2 + SPARK_ADD);
  }
  if (miasma > 2) cold += miasma > 10 ? 2 : 1;
  if (cold) flame_drain(cold);
  else {
    int time = play.time - last_blow;
    if (WORN(TALLY_PER) && play.still > 60 && play.flame < game_most()){
      play.flame++;
      game_tag(TALLY_PER);
    } else if (play.flame < game_most() * 4 / 10 && time > 200 && wick.age % 2 == 0) play.flame++;        /* a small one recovers by itself */
  }
  /* Steam rises from a flame under water. */
  if (water > 5 && wick.age % 7 == 0) scene_edit(EDIT_FORCE, cx + num_spread(4), cy - 3, 0, CELL(STEAM, COL_STEAM), 0);
}

/* The last hope of an ember: the nearest place in the picture where something burns, or would burn if it came close.
 * What burns already is worth a longer way. */
#define HOPE_STEP 4                  /* cells from one place that is looked at to the next */
#define HOPE_LOOKS 16                /* ticks between two looks around */
#define HOPE_SPEED 900               /* at which its sparks fly there, 1/256 cells a tick */
#define HOPE_OPEN 5                  /* cells within which it has to lie open */
static int hope;                     /* is there one? */
static int hope_x;                   /* cells */
static int hope_y;
static int offer_time = -9;          /* the last tick in which something was offered, see flame_offer, */
static int offer_far;                /* how far the nearest of that was, squared, */
static int offer_x;                  /* and where, cells */
static int offer_y;

/* Can an ember get at what is there from some side? */
static int lies_open(int x, int y){
  for (int i = 0; i < 4; i++){
    int mat = CELL_MAT(world_at(x + (i == 0) * HOPE_OPEN - (i == 1) * HOPE_OPEN, y + (i == 2) * HOPE_OPEN - (i == 3) * HOPE_OPEN));
    if (mat < GAS_END) return 1;
  }
  return 0;
}

/* What lies behind a wall counts as three times as far away. */
#define HOPE_BEHIND 9                /* 3 squared, as the distances are */
void flame_offer(int x, int y){
  if (!play.ember || !game_near(x << 8, y << 8, 0)) return;
  int dx = x - (wick.x >> 8);
  int dy = y - (wick.y >> 8);
  int far = dx * dx + dy * dy;
  int steps = num_max(num_abs(dx), num_abs(dy)) >> 3;
  for (int i = 1; i < steps; i++){
    if (!IS_FIRM(CELL_MAT(world_at((wick.x >> 8) + dx * i / steps, (wick.y >> 8) + dy * i / steps)))) continue;
    far *= HOPE_BEHIND;
    break;
  }
  if (offer_time == play.time && far >= offer_far) return;
  offer_time = play.time;
  offer_far = far;
  offer_x = x;
  offer_y = y;
}

int flame_hope(int* x, int* y){
  if (!play.ember || play.died || !hope) return 0;
  *x = hope_x;
  *y = hope_y;
  return 1;
}

/* Look around for it. Whether the offers of this tick have come yet depends on who asks: those of the last one do as
 * well. */
static void look_for_fire(void){
  int best = 1 << 30;
  hope = play.time - offer_time < 2 && play.time >= offer_time;
  if (hope){
    best = offer_far;
    hope_x = offer_x;
    hope_y = offer_y;
  }
  for (int y = scene->view.y + 2; y < scene->view.y + SCREEN_H; y += HOPE_STEP){
    for (int x = scene->view.x + 2; x < scene->view.x + SCREEN_W; x += HOPE_STEP){
      int mat = CELL_MAT(world_at(x, y));
      if (!mat || (mat < LOOSE_END && mat != LAVA)) continue;
      int burns = mat == BURNING || mat == COKE || mat == LAVA;
      if (!burns && !sim_burns[mat]) continue;
      int dx = x - (wick.x >> 8);
      int dy = y - (wick.y >> 8);
      int far = (dx * dx + dy * dy) * (burns ? 1 : 4);
      if (far >= best || !lies_open(x, y)) continue;
      best = far;
      hope = 1;
      hope_x = x;
      hope_y = y;
    }
  }
}

/* Its last sparks fly there, one after the other. The first time an ember knows of a place, a small warm bell says so,
 * once, and not before the sound of the last ember is over. */
#define HOPE_HEARD 80                /* ticks of an ember, after that sound's 1.3 s */
#define HOPE_LOUD 140                /* a mote that is picked up is 150 */
#define HOPE_PITCH 200               /* and from 256 up: lower, it is not taken for one */
static void show_hope(void){
  if (play.ember % HOPE_LOOKS == 0) look_for_fire();
  if (hope && !hope_heard && flame_last() - play.ember >= HOPE_HEARD){
    hope_heard = 1;
    sound_play(SFX_MOTE, HOPE_LOUD, HOPE_PITCH);
  }
  if (!hope || play.ember % 5) return;
  int dx = num_clamp((hope_x << 8) - wick.x, -30000, 30000);
  int dy = num_clamp((hope_y << 8) - wick.y, -30000, 30000);
  int l = num_length(dx, dy);
  if (l < 2000) return;
  spark_add(SPARK_GLINT, wick.x + num_spread(300), wick.y + num_spread(300), dx * HOPE_SPEED / l, dy * HOPE_SPEED / l, num_clamp(l / HOPE_SPEED, 6, 40), fire_tone(saved.hue, 6), 2 + SPARK_ADD);
}

/* When the ember goes out within a hand's breadth of the fire that it was on its way to, that fire leaps over to it in the
 * last moment, if nothing is in between but what burns itself. Returns 1 if it did. */
#define HOPE_LEAPS 18                /* cells; what is warm warms him from 8 anyway */
static int leaps_over(void){
  look_for_fire();
  if (!hope) return 0;
  int dx = num_clamp((hope_x << 8) - wick.x, -30000, 30000);
  int dy = num_clamp((hope_y << 8) - wick.y, -30000, 30000);
  if (num_length(dx, dy) > HOPE_LEAPS << 8) return 0;
  for (int i = 1; i < 4; i++){
    int mat = CELL_MAT(world_at((wick.x + dx * i / 4) >> 8, (wick.y + dy * i / 4) >> 8));
    if (IS_FIRM(mat) && !sim_burns[mat] && mat != BURNING && mat != COKE) return 0;
  }
  for (int i = 0; i < HOPE_LEAPS; i++)
    spark_add(SPARK_GLINT, wick.x + dx * i / HOPE_LEAPS, wick.y + dy * i / HOPE_LEAPS, -dx / 24, -dy / 24, 8 + i, fire_tone(saved.hue, 6), 2 + SPARK_ADD);
  revive(60);
  return 1;
}

/* ---- Nova ---- */

/* A ring of fire drives water away, and whatever is around. The bubble goes with
 * Wick until it closes, so that under water it is a moment on dry land, also for
 * those that swim there. */
#define BUBBLE_TICKS 96
#define BUBBLE_R 30                  /* cells, */
#define BUBBLE_LAST 9                /* and before it closes */
#define BUBBLE_AROUND 7              /* so far around the last one the water comes back */
static int bubble_x;                 /* cells: where it was made last */
static int bubble_y;
#define PUSH_R 64

/* How far the bubble reaches now, in cells; 0 without one. */
int flame_bubble(void){ return bubble ? num_min(BUBBLE_R, BUBBLE_LAST + bubble) : 0; }

/* The bubble of a nova goes along and shrinks. The cells are looked at in every third
 * tick only, that is as often as water needs to come back. */
static void keep_bubble(void){
  if (!bubble) return;
  bubble--;
  if (bubble % 3) return;
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int r = flame_bubble();
  int moved = num_length(num_clamp(x - bubble_x, -BUBBLE_R, BUBBLE_R), num_clamp(y - bubble_y, -BUBBLE_R, BUBBLE_R));
  scene_edit(EDIT_BUBBLE, x, y, r, num_max(r, BUBBLE_LAST) + BUBBLE_AROUND + moved, 0);
  bubble_x = x;
  bubble_y = y;
  /* What is left of it rises. */
  if (bubble || CELL_MAT(world_at(x, y - BUBBLE_LAST - BUBBLE_AROUND)) != WATER) return;
  for (int i = 0; i < 14; i++) spark_add(SPARK_FLAKE, wick.x + num_spread(2200), wick.y - num_random(2200), num_spread(90), -190 - num_random(160), 30 + num_random(40), skin_mix(170, 226, 232, 0), 1 + i % 2);
}

/* Everything around at once: a ring of drops, the water gone, whatever burns lit, and
 * the enemies pushed away from Wick, not towards what he aims at. */
static void nova(void){
  spit_ring(wick.x, wick.y, 66, saved.hue, 9 * (5 + saved.heat) / 5);
  bubble_x = wick.x >> 8;
  bubble_y = wick.y >> 8;
  scene_edit(EDIT_BUBBLE, bubble_x, bubble_y, BUBBLE_R, BUBBLE_R + 2, 0);
  scene_edit(EDIT_FIRE, wick.x >> 8, wick.y >> 8, 12, saved.hue, 90);
  bubble = BUBBLE_TICKS;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || (b->kind->flags & (KIND_BOSS | KIND_CALM)) || b->far > PUSH_R) continue;
    int dx = num_clamp(b->x - wick.x, -30000, 30000);
    int dy = num_clamp(b->y - wick.y, -30000, 30000);
    int l = num_length(dx, dy) + 1;
    b->vx += dx * (PUSH_R + 20 - b->far) * 12 / l;
    b->vy += dy * (PUSH_R + 20 - b->far) * 12 / l;
  }
  game_shake(1500);
  sound_play(SFX_WHOOSH, 256, 256);
}

/* ---- What it leans on ---- */

/* Glowing wood and coal hold nobody up: whoever pushes against them goes through. */
static void shove(struct Pad* pad){
  static int stuck;                  /* ticks the keys have been held without getting anywhere */
  int x = pad->x;
  int y = pad->y;
  if (wick.dash){
    x = num_clamp(wick.dash_x >> 8, -1, 1);
    y = num_clamp(wick.dash_y >> 8, -1, 1);
  }
  stuck = (x || y) && !pad->brace && wick.mode == HERO_HOLDS && !wick.run ? stuck + 1 : 0;
  if ((!x && !y) || pad->brace) return;
  /* Along it is not against it. */
  if (wick.mode == HERO_HOLDS && x * wick.nx + y * wick.ny > -150 && stuck < 10) return;
  int far = x && y ? 6 : 8;
  int cx = (wick.x >> 8) + x * far;
  int cy = (wick.y >> 8) + y * far;
  int glows = 0;
  for (int j = -6; j <= 6; j += 3){
    for (int i = -6; i <= 6; i += 3){
      int mat = CELL_MAT(world_at(cx + i, cy + j));
      glows += mat == BURNING || mat == COKE;
    }
  }
  if (glows < 2) return;
  scene_edit(EDIT_CRUMBLE, cx, cy, 9, 0, 0);
  if (wick.age % 7 == 0) sound_play(SFX_CRUMBLE, 80, 330 + num_random(60));
}

/* ---- Spitting ---- */

/* Something that falls by `gravity` more in every tick is to come down (dx, dy) from here: in which direction (length
 * 256) it has to be thrown, by the lower of the two ways that lead there. Returns how fast: with `least` if that is
 * enough, or up to three quarters more. What is too far off even for that is thrown as far as it goes. */
static int lob_at(int dx, int dy, int least, int gravity, int* out_x, int* out_y){
  int far = num_length(num_clamp(dx, -100000, 100000) >> 2, num_clamp(dy, -100000, 100000) >> 2) << 2;
  int speed = least;
  for (int more = 0; more < 4; more++){
    int vx = 0;
    int vy = 0;
    int ticks;
    speed = least + least * more / 4;
    ticks = num_clamp(far / speed, 1, 70);
    /* It takes longer the more of its speed goes against its weight: that settles within a few rounds. */
    for (int i = 0; i < 6; i++){
      vx = dx / ticks;
      vy = dy / ticks - gravity * (ticks + 1) / 2;
      ticks = num_clamp((ticks * num_length(vx, vy) / speed + ticks + 1) / 2, 1, 70);
    }
    vx = dx / ticks;
    vy = dy / ticks - gravity * (ticks + 1) / 2;
    int l = num_length(vx, vy) + 1;
    *out_x = vx * 256 / l;
    *out_y = vy * 256 / l;
    if (l < speed + speed / 16) return speed;
  }
  return speed;
}

/* The direction to spit in, length 256: the mouse, or the keys, bent towards an
 * enemy close to that line; without keys at whatever enemy is in sight. What the mouse
 * points at is hit, also by something that falls. */
static int lobbed;                   /* blue fire has been given a way that ends where it is meant to; */
static int harder;                   /* how much faster than usual it has to be spat for that */
static void aim(struct Pad* pad, int mx, int my, int ax, int ay, int* dx, int* dy){
  int x = pad->x;
  int y = pad->y;
  struct Beast* t = NULL;
  int gx;
  int gy;
  lobbed = 0;
  if (ax | ay){
    gx = ax - mx;
    gy = ay - my;
  } else {
    int part = x && y ? 181 : 256;
    gx = x * part;
    gy = y * part;
    t = beast_target(mx, my, gx, gy, x || y ? 150 : 130);
    if (t){
      /* Where it will be when the spit arrives. */
      int far = num_length(num_clamp(t->x - mx, -30000, 30000), num_clamp(t->y - my, -30000, 30000));
      int ticks = num_min(far / spit_speed[saved.hue], 40);
      gx = t->x + t->vx * ticks * 3 / 4 - mx;
      gy = t->y + t->vy * ticks * 3 / 4 - my;
    } else if (!x && !y){
      gx = -wick.ny * wick.facing;
      gy = wick.nx * wick.facing;
    }
  }
  if (saved.hue == HUE_SULPHUR && (ax | ay || t)){
    lobbed = 1;
    harder = lob_at(gx, gy, spit_speed[HUE_SULPHUR], LOB_WEIGHT, dx, dy) - spit_speed[HUE_SULPHUR];
    return;
  }
  gx = num_clamp(gx, -30000, 30000);
  gy = num_clamp(gy, -30000, 30000);
  int l = num_length(gx, gy);
  if (l < 8){
    gx = wick.facing * 256;
    gy = 0;
    l = 256;
  }
  *dx = gx * 256 / l;
  *dy = gy * 256 / l;
}

/* Where a spit begins: at the mouth, or at his middle if an enemy is so close that it
 * is behind the mouth already. */
static void muzzle(int* x, int* y){
  int mask[2];
  int hit;
  mask[0] = 0;
  mask[1] = 0;
  hero_mouth(&wick, x, y);
  while ((hit = beast_at(wick.x, wick.y, 300, mask)) >= 0){
    if (!(beasts[hit].kind->flags & KIND_CALM)){
      *x = wick.x;
      *y = wick.y;
      return;
    }
    mask[hit >> 5] |= 1 << (hit & 31);
  }
}

/* Look where the fire goes, for as long as it takes to be seen. */
static void turn_head(int dx, int dy){
  wick.aim = num_angle(dx, dy);
  wick.aim_time = 24;
  /* Whoever stands still turns towards what it spits at. */
  if (wick.mode == HERO_HOLDS && wick.sense == 0){
    int along = dx * -wick.ny + dy * wick.nx;
    if (along > 9000) wick.facing = 1;
    if (along < -9000) wick.facing = -1;
  }
}

void flame_shoot(int hue, int x, int y, int angle, int vx, int vy, int power, int big){
  int speed = spit_speed[hue];
  int many = hue == HUE_SODIUM ? 5 : 1;
  int way = hue == HUE_POTASSIUM ? FLY_SEEK : hue == HUE_SULPHUR ? FLY_LOB : FLY_STRAIGHT;
  for (int i = 0; i < many; i++){
    int b = angle + (many > 1 ? (i - 2) * 17 + num_spread(7) : num_spread(4));
    int v = many > 1 ? speed - num_random(260) : speed;
    struct Spit* s = spit_add(SPIT_OURS, way, hue, x, y, (num_cos(b) * v >> 12) + vx, (num_sin(b) * v >> 12) + vy, power, spit_life[hue]);
    if (hue == HUE_COPPER) s->bounces = 3;
    if (hue == HUE_MAGNESIUM) s->pierce = 3;
    if (WORN(TALLY_BRAM)) s->pierce++;
    if (many > 1) s->glow = i == 2 ? 15 : 0;
    if (many > 1) s->size = 380;
    if (big) s->size = s->size * 7 / 4;
  }
}

/* One spit of the salt that is in, with all that the tallies he wears do to it, and
 * what it does to him in the air. */
static void spit(int mx, int my, int dx, int dy){
  int hue = saved.hue;
  int power = flame_power(hue);
  int big = 0;
  /* It takes along what he runs in its own direction, and is not carried off by what he does otherwise. */
  int along = num_max(0, (wick.vx / 4 * dx + wick.vy / 6 * dy) >> 8);
  if (lobbed) along = harder;
  play.spits++;
  if (WORN(TALLY_ODD) && play.spits % 4 == 0) big = 1;
  play.cool = spit_rest[hue];
  if (WORN(TALLY_LOTTE)) play.cool -= play.cool / 4;
  if (big) power *= 3;
  flame_shoot(hue, mx, my, num_angle(dx, dy), dx * along >> 8, dy * along >> 8, power, big);
  /* What it is pushed back by moves it only in the air. */
  if (wick.mode != HERO_HOLDS){
    wick.vx -= dx * spit_kick[hue] >> 8;
    wick.vy -= dy * spit_kick[hue] >> 8;
  }
  spark_fire(SPARK_EMBER, mx, my, 4, 400, dx * 2, dy * 2, hue);
  sound_play(SFX_SPIT + hue, big ? 256 : 190, (big ? 180 : 246) + num_random(24));
}

#define BOMB_SPEED 900               /* of one that is thrown at what the mouse points at, at least */

/* The special that has been chosen; (ax, ay) is where the mouse points, or 0, 0. */
static void special(int mx, int my, int dx, int dy, int hold, int now, int ax, int ay){
  int form = saved.form;
  int hue = saved.hue;
  if (!(saved.forms >> form & 1)) return;
  if (form == FORM_JET){
    if (!hold || play.flame < POINT * 3){
      if (hold && now) game_lacks(3);
      jetting = 0;
      return;
    }
    jetting++;
    sound_loop(LOOP_JET, 220);
    turn_head(dx, dy);
    if (jetting % 6 == 0) play.flame = num_max(play.flame - (flame_cost(FORM_JET) * POINT * 6 / 60), 8);
    int a = num_angle(dx, dy);
    int along = num_max(0, (wick.vx / 2 * dx + wick.vy / 2 * dy) >> 8);
    for (int i = 0; i < 2; i++){
      int b = a + num_spread(20);
      int v = 1250 + num_random(500) + along;
      int power = i == 0 && jetting % JET_STRIKES == 1 ? jet_harm[hue] * (5 + saved.heat) / 5 : 0;
      struct Spit* s = spit_add(SPIT_OURS, FLY_STRAIGHT, hue, mx, my, num_cos(b) * v >> 12, num_sin(b) * v >> 12, power, 13 + num_random(6));
      s->jet = 1;
      s->glow = i == 0 && jetting % 3 == 0 ? 14 : 0;
      s->size = 420 + num_random(220);
      s->pierce = 1;
    }
    if (wick.mode != HERO_HOLDS){
      wick.vx -= dx * 34 >> 8;
      wick.vy -= dy * 62 >> 8;
    }
    return;
  }
  if (!now || play.form_cool) return;
  int cost = flame_cost(form) * POINT;
  if (play.flame <= cost){
    game_lacks(flame_cost(form));
    return;
  }
  play.flame -= cost;
  play.form_cool = 26;
  turn_head(dx, dy);
  if (form == FORM_BOMB){
    int vx = (dx * 900 >> 8) + wick.vx / 2;
    int vy = (dy * 800 >> 8) - 260 + wick.vy / 3;
    if (ax | ay){
      int speed = lob_at(ax - mx, ay - my, BOMB_SPEED, BOMB_WEIGHT, &dx, &dy);
      vx = dx * speed >> 8;
      vy = dy * speed >> 8;
    }
    struct Spit* s = spit_add(SPIT_OURS, FLY_BOMB, hue, mx, my, vx, vy, 40 * (5 + saved.heat) / 5, 66);
    s->size = 760;
    s->glow = 18;
    sound_play(SFX_SPIT + hue, 256, 150);
  } else if (form == FORM_NOVA) nova();
  else if (form == FORM_LANCE){
    spit_beam(mx, my, dx, dy, hue, 45 * (5 + saved.heat) / 5);
    if (wick.mode != HERO_HOLDS){
      wick.vx -= dx * 3;
      wick.vy -= dy * 3;
    }
    game_shake(1200);
    game_stop(2);
    sound_play(SFX_SPIT + HUE_MAGNESIUM, 256, 170);
  } else if (form == FORM_BRAZIER){
    int at = braziers[0].life <= braziers[1].life ? 0 : 1;
    struct Brazier* b = &braziers[at];
    b->life = 720;
    b->x = wick.x + wick.nx * 3;
    b->y = wick.y + wick.ny * 3;
    b->vy = 0;
    b->hue = hue;
    b->wait = 20;
    sound_play(SFX_CLANG, 200, 200);
  } else {
    for (int i = 0; i < 3; i++){
      struct Spit* s = spit_add(SPIT_OURS, FLY_ORBIT, hue, wick.x, wick.y, 0, 0, 14 * (5 + saved.heat) / 5, 900);
      s->a = i * TURN / 3;
      s->size = 520;
      s->glow = 12;
    }
    sound_play(SFX_WHOOSH, 200, 380);
  }
}

/* A brazier that has been set down falls until it stands, burns, and goes out after
 * its time. */
static void tend_braziers(void){
  for (int i = 0; i < BRAZIERS; i++){
    struct Brazier* b = &braziers[i];
    if (!b->life) continue;
    b->life--;
    for (int k = 0; k < 3; k++){
      if (grip_firm(b->x, b->y + 1300)){
        b->vy = 0;
        break;
      }
      b->y += b->vy / 3;
    }
    if (!grip_firm(b->x, b->y + 1300)) b->vy = num_min(b->vy + 50, 1300);
    if (b->life == 0){
      spark_fire(SPARK_EMBER, b->x, b->y, 20, 500, 0, -100, b->hue);
      continue;
    }
    if (b->life % 3 == 0) spark_fire(SPARK_EMBER, b->x + num_spread(400), b->y - 900, 1, 150, 0, -200, b->hue);
    if (--b->wait > 0) continue;
    struct Beast* t = beast_target(b->x, b->y - 1000, 0, 0, 130);
    if (!t){
      b->wait = 6;
      continue;
    }
    b->wait = 30;
    int dx = num_clamp(t->x - b->x, -30000, 30000);
    int dy = num_clamp(t->y - b->y + 1000, -30000, 30000);
    int l = num_length(dx, dy) + 1;
    struct Spit* s = spit_add(SPIT_OURS, FLY_STRAIGHT, b->hue, b->x, b->y - 1000, dx * 1300 / l, dy * 1300 / l, 12 * (5 + saved.heat) / 5, 60);
    s->glow = 10;
    sound_play(SFX_SPIT + b->hue, 110, 330);
  }
}

/* Where Wick digs along beside the open and would leave only a skin between, that falls in as well, earth or stone: he shall
 * not sit in a slot of his own with the way he was looking for a hand's breadth beside him. */
#define DIG_R 7                      /* cells around his chest that a dash digs */
#define SKIN_THICK 6                 /* cells that a skin is thick beyond that, or of stone, at most, */
#define SKIN_WIDE 5                  /* and cells to each side of where that is found that fall with it */
static void thin_out(void){
  int l = num_length(wick.dash_x, wick.dash_y);
  if (!l) return;
  for (int side = -1; side <= 1; side += 2){
    int dx = -wick.dash_y * side * 256 / l;
    int dy = wick.dash_x * side * 256 / l;
    int thick = 0;
    int d = 1;
    for (; d <= DIG_R + SKIN_THICK && thick <= SKIN_THICK; d++){
      int mat = CELL_MAT(world_at(wick.x + dx * d >> 8, wick.y + dy * d >> 8));
      if (mat >= LOOSE_END && (d > DIG_R || edit_hard[mat] > edit_hard[DIRT])) thick++;
      else if (mat < LIQUID_END && thick) break;
    }
    if (d > DIG_R + SKIN_THICK || thick > SKIN_THICK) continue;
    int x = wick.x + dx * (d - 1) >> 8;
    int y = wick.y + dy * (d - 1) >> 8;
    scene_edit(EDIT_DIG, x, y, DIG_R, dx, dy);
    int in_x = wick.x + dx * (d - thick) >> 8;
    int in_y = wick.y + dy * (d - thick) >> 8;
    scene_edit(EDIT_SWAP, num_min(x, in_x) - SKIN_WIDE, num_min(y, in_y) - SKIN_WIDE, num_abs(x - in_x) + 2 * SKIN_WIDE + 1, num_abs(y - in_y) + 2 * SKIN_WIDE + 1, RUBBLE << 6 | ROCK);
  }
}

void flame_tick(struct Pad* pad, int hold, int now, int ax, int ay){
  int mx;
  int my;
  int dx;
  int dy;
  int busy = pad->fire || hold || now;
  if (play.safe) play.safe--;
  if (play.cool) play.cool--;
  if (play.form_cool) play.form_cool--;
  if (play.shield) play.shield--;
  if (wick.hurt) wick.hurt--;
  play.still = wick.run == 0 && wick.mode == HERO_HOLDS && !busy ? play.still + 1 : 0;
  wick.puffs = (HAS_GIFT(GIFT_PUFF) != 0) + (WORN(TALLY_UNA) != 0);
  wick.sails = HAS_GIFT(GIFT_SAIL);
  wick.burrows = HAS_GIFT(GIFT_BURROW);
  wick.lift = WORN(TALLY_UNA) ? 14 : 0;
  wick.quick = WORN(TALLY_TILDA) ? 35 : 0;
  tend_braziers();
  if (play.died) return;
  keep_bubble();
  feel();
  shove(pad);
  if (play.ember && --play.ember == 0 && !leaps_over()){
    play.died = 1;
    teach_out();
    sound_sting(STING_OUT);
    spark_burst(SPARK_DUST, wick.x, wick.y, 50, 700, 0, -160, 80, skin_mix(60, 58, 64, 0), 1);
    return;
  }
  if (firing) firing--;
  if (play.ember) show_hope();
  if (play.ember || play.held){
    jetting = 0;
    if (busy && now) sound_play(SFX_NO, 120, 256);
    return;
  }
  if (busy){
    muzzle(&mx, &my);
    aim(pad, mx, my, ax, ay, &dx, &dy);
    if (play.smothered){
      if (play.cool == 0){
        play.cool = 24;
        sound_play(SFX_NO, 90, 200);
        spark_burst(SPARK_DUST, mx, my, 5, 260, dx, dy, 24, skin_mix(80, 80, 84, 0), 1);
      }
      jetting = 0;
      return;
    }
    if (pad->fire && play.cool == 0){
      turn_head(dx, dy);
      /* From where the mouth is now. */
      muzzle(&mx, &my);
      aim(pad, mx, my, ax, ay, &dx, &dy);
      spit(mx, my, dx, dy);
      firing = 20;
    }
    if (hold || now) special(mx, my, dx, dy, hold, now, ax, ay);
    else jetting = 0;
  } else jetting = 0;

  /* A dash that burns. */
  if (wick.did & DID_DIG){
    /* Through grains alone it leaves the walls beside them whole. */
    int kind = wick.burrows ? EDIT_DIG : EDIT_CLEAR;
    scene_edit(kind, wick.x + wick.dash_x >> 8, wick.y + wick.dash_y >> 8, DIG_R, -wick.dash_x >> 7, -wick.dash_y >> 7);
    scene_edit(kind, wick.x >> 8, wick.y >> 8, DIG_R, -wick.dash_x >> 7, -wick.dash_y >> 7);
    unsigned dust = wick.burrows ? skin_mix(112, 84, 58, 0) : skin_mix(96, 92, 90, 0);
    spark_burst(SPARK_DUST, wick.x, wick.y, 5, 420, -wick.dash_x / 5, -wick.dash_y / 5, 30, dust, 2);
    if (wick.age % 4 == 0) sound_play(SFX_BURROW, 200, 240 + num_random(40));
  }
  if (wick.burrows && wick.digs) thin_out();
  /* A crumb that hangs in the air is no wall: it is knocked away. */
  if (wick.did & DID_CRUMB){
    int x = wick.x >> 8;
    int y = wick.y >> 8;
    if (CELL_MAT(world_at(x, y)) >= LOOSE_END) spark_burst(SPARK_DUST, wick.x, wick.y, 4, 420, wick.vx / 4, wick.vy / 4, 24, skin_mix(96, 92, 90, 0), 2);
    scene_edit(EDIT_BOX, x - 2, y - 2, 5, 5, AIR);
  }
  if (wick.did & DID_CAUGHT) break_out();
  if (wick.dash && WORN(TALLY_CORRIE)){
    scene_edit(EDIT_FIRE, wick.x >> 8, wick.y >> 8, 5, saved.hue, 90);
    if (wick.dash % 4 == 0) beast_harm_around(wick.x, wick.y, 12 << 8, 10 * (5 + saved.heat) / 5, saved.hue);
    if (play.safe < 4) play.safe = 4;
  }
}

/* ---- Choosing ---- */

void flame_hue(int hue){
  if (hue == saved.hue || !(saved.salts >> hue & 1)) return;
  saved.hue = hue;
  wick.hue = hue;
  hero_dress(hue);
  spark_fire(SPARK_EMBER, wick.x, wick.y, 16, 600, 0, -150, hue);
  sound_play(SFX_SPIT + hue, 90, 420);
}

void flame_next(int step){
  int hue = saved.hue;
  for (int i = 0; i < HUES; i++){
    hue = (hue + step) & (HUES - 1);
    if (saved.salts >> hue & 1) break;
  }
  flame_hue(hue);
}

void flame_form(int step){
  int form = saved.form;
  for (int i = 0; i < FORMS; i++){
    form = (form + step + FORMS) % FORMS;
    if (saved.forms >> form & 1) break;
  }
  if (form == saved.form) return;
  saved.form = form;
  sound_play(SFX_MENU_MOVE, 160, 256);
}

/* ---- Looks ---- */

#define LOWEST 80                    /* of 256 parts of its reach, and half as many again of its strength, are gone then */
void flame_draw(void){
  int full = num_max(game_most(), 1);
  int part = play.flame * 256 / full;                       /* 0 .. 256 */
  int waver = (num_sin(wick.age * 31) + num_sin(wick.age * 47 + 200)) >> 8;     /* -32 .. 32 */
  int reach = 24 + (part * 20 >> 8);
  int strong = 760 + (part * 820 >> 8);
  wick.flame = play.died ? 0 : play.ember ? 26 : 70 + (part * 186 >> 8);
  if (play.ember){
    reach = 9 + (play.ember >> 6);
    strong = 380 + (num_sin(play.time * 22) >> 5);
  }
  if (play.died){
    reach = num_max(0, 9 - play.died / 6);
    strong = 200;
  }
  if (WORN(TALLY_SIV)) reach += reach / 4;
  if (jetting) strong += 300;
  /* In heavy air it burns low, and flickers. */
  static int low;                    /* 0 .. LOWEST */
  low = num_toward(low, play.smothered && !play.ember && !play.died ? LOWEST : 0, 3);
  reach -= reach * low >> 8;
  strong = strong * (256 - low * 3 / 2 + (low * num_sin(wick.age * 53) >> 14)) >> 8;
  wick.flame -= wick.flame * low >> 7;
  strong = strong * (256 + waver) >> 8;
  if (reach > 0) fire_lamp(wick.x + wick.nx * 3, wick.y + wick.ny * 3, reach, saved.hue, strong);
  if (play.ember && hope && !play.died) thing_mark(hope_x << 8, hope_y << 8, 7);
  for (int i = 0; i < BRAZIERS; i++){
    struct Brazier* b = &braziers[i];
    if (!b->life) continue;
    fire_lamp(b->x, b->y - 1300, 26, b->hue, 1000 + waver * 4);
    skin_open();
    /* Three legs and a bowl of iron, with fire in it. */
    skin_limb(b->x - 900, b->y + 1200, 170, b->x - 200, b->y, 170, SKIN_COAL);
    skin_limb(b->x + 900, b->y + 1200, 170, b->x + 200, b->y, 170, SKIN_COAL);
    skin_limb(b->x, b->y + 1200, 170, b->x, b->y, 170, SKIN_COAL);
    skin_layer = 2;
    int power = num_min(b->life * 2, 256);
    for (int k = 0; k < 6; k++){
      int sway = num_sin(b->life * 37 + k * 210) * k >> 7;
      skin_ball(b->x + sway, b->y - 500 - k * 300 * power / 256, (640 - k * 90) * power / 256 + 60, SKIN_FIRE(b->hue, 7 - k));
    }
    skin_layer = 3;
    skin_limb(b->x - 700, b->y - 200, 330, b->x + 700, b->y - 200, 330, SKIN_COAL);
    skin_close(0);
  }
}
