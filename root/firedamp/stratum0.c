/* The title: eight letters of iron and coal hang in the shaft. Wick runs along
 * them and sets each one alight in a colour of its own. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "land.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "sound.h"
#include "strata.h"

/* The corner of the picture in the shaft, in cells: at the top, and where it has
 * sunk to when a new game begins. */
#define VIEW_X 384
#define VIEW_TOP 48
#define VIEW_BOTTOM 452
#define FAR_X 96                     /* and the part of the far view behind it */
#define FAR_BOTTOM 148
#define SINK_TICKS 200

/* Where the letters hang (tools/art0.py): upper left corner in the picture, the
 * pin of the chain, the vent that catches fire first, and where Wick stands, all
 * three in the letter. */
#define LETTERS 8
struct Letter {
  char* stamp;
  short x;
  short y;
  short pin;
  short vent;
  short seat;
};
static struct Letter letters[LETTERS] = {
  {"letter-f", 7, 49, 10, 23, 12}, {"letter-i", 45, 51, 13, 21, 14}, {"letter-r", 79, 47, 9, 18, 14}, {"letter-e", 119, 45, 9, 22, 15},
  {"letter-d", 155, 42, 9, 18, 12}, {"letter-a", 195, 45, 14, 19, 18}, {"letter-m", 237, 49, 18, 6, 6}, {"letter-p", 279, 50, 9, 19, 13}
};
#define HOME 4                       /* the letter Wick comes to rest on */

static int burns[LETTERS];           /* ticks since it was lit, 0 cold */
static int goal;                     /* the letter Wick is on its way to */
static int wait;                     /* ticks it stays where it is */
static int leap;                     /* ticks the leap key is still held */
static int lit;                      /* how many burn */
static int age;                      /* ticks of this round */
static int sinking;                  /* ticks since a new game was chosen */
static int idle;                     /* ticks since the last key */
static int drift;                    /* how far the picture has gone down by itself, ticks of a slow way */
static int burning;                  /* a bit for each stratum whose hearth burns in the saved game */

#define SPREAD 48                    /* ticks until all the coal in a letter glows */
#define ROUND 2700                   /* ticks until the letters have burnt out */
#define PATIENCE 1500                /* ticks without a key until the picture goes to have a look at all the hearths, */
#define DRIFT_TICKS 1300             /* how long it is on its way down, */
#define DRIFT_STAYS 500              /* and how long it stays there */

/* The picture of a letter. */
static struct Stamp* stamp_of(int i){ return look_stamp(game_look, letters[i].stamp); }

/* Put in the letters and their chains while the shaft is built. */
static int put(struct Thing* t, int number){
  struct Stamp* chain = look_stamp(game_look, "chain");
  for (int i = 0; i < LETTERS; i++){
    struct Stamp* s = stamp_of(i);
    int x = VIEW_X + letters[i].x;
    int y = VIEW_TOP + letters[i].y;
    if (!s) continue;
    if (chain) for (int j = y; j > 0; j -= chain->h) land_stamp(chain, x + letters[i].pin - chain->w / 2, j, 0);
    land_stamp(s, x, y + s->h, 0);
  }
  /* Others hang deeper in the shaft and show how fast the picture sinks. */
  if (chain){
    for (int j = 300; j < 700; j += chain->h){
      land_stamp(chain, VIEW_X + 34, j, 0);
      if (j > 360) land_stamp(chain, VIEW_X + 262, j, 1);
      if (j < 520) land_stamp(chain, VIEW_X + 296, j, 1);
    }
  }
  return 1;
}

/* Cast the letters anew, cold; Wick is back on the first. */
static void begin(void){
  goal = 0;
  wait = 30;
  leap = 0;
  lit = 0;
  age = 0;
  for (int i = 0; i < LETTERS; i++) burns[i] = 0;
}

/* The title begins: nothing sinks, no letter burns, and the view stays on the letters. */
static void enter(void){
  sinking = 0;
  idle = 0;
  drift = 0;
  begin();
  play.arena[0] = VIEW_X;
  play.arena[1] = VIEW_TOP;
  play.arena[2] = VIEW_X + SCREEN_W;
  play.arena[3] = VIEW_TOP + SCREEN_H;
}

/* See which hearths burn. Not in every picture: whoever goes to the crucible is given
 * all that is in it before the title has faded. */
static void look_down(void){
  burning = 0;
  for (int i = 1; i <= STRATUM_LAST; i++) if (saved.lamps[i] & LIT_HEARTH) burning |= 1 << i;
}

/* A letter catches fire. */
static void kindle(int i){
  burns[i] = 1;
  lit++;
  sound_play(SFX_SPIT + i, 190, 220);
  sound_play(SFX_WHOOSH, 110, 230 + i * 24);
}

/* Wick's way from letter to letter, as if somebody held the keys. */
static void steer(struct Pad* pad){
  pad->x = 0;
  pad->y = 0;
  pad->fire = 0;
  pad->jump = 0;
  pad->jump_held = 0;
  pad->dash = 0;
  pad->brace = 0;
  if (sinking){
    /* It lets go, and falls beside the picture. */
    if (sinking == 1) hero_throw(&wick, 500, -900, 400);
    return;
  }
  struct Letter* l = &letters[goal];
  int to = (VIEW_X + l->x + l->seat) << 8;
  int top = (VIEW_TOP + l->y - 6) << 8;
  if (leap){
    leap--;
    pad->jump_held = 1;
  }
  if (wait){
    wait--;
    return;
  }
  if (num_abs(wick.x - to) < 900 && wick.mode == HERO_HOLDS && num_abs(wick.y - top) < 3000){
    if (!burns[goal]) kindle(goal);
    else if (lit == LETTERS && goal == HOME) return;
    wait = 12;
    goal = lit < LETTERS ? goal + 1 : goal > HOME ? goal - 1 : HOME;
    return;
  }
  /* It has missed the letter: help it back up. */
  if (wick.y > top + (70 << 8)){
    hero_place(&wick, to, top - 1500);
    return;
  }
  pad->x = wick.x < to ? 1 : -1;
  if (wick.mode == HERO_HOLDS && !leap){
    int ahead = wick.x + pad->x * 2100;
    if ((!grip_firm(ahead, wick.y + 1700) && !grip_firm(ahead, wick.y + 2900)) || wick.ny > -190){
      pad->jump = 1;
      pad->jump_held = 1;
      leap = 9;
    }
  }
}

/* How far down one is on a way of so many ticks, 0..4096: slow, fast, slow. */
static int eased(int ticks, int all){
  int k = num_min(ticks, all) * 4096 / all;
  return (k * k >> 12) * (3 * 4096 - 2 * k) >> 12;
}

/* The view follows Wick down when a new game begins, and wanders down by itself when
 * nobody plays. */
static void tick(void){
  age++;
  if (age == 1) look_down();
  if (sinking) sinking++;
  else {
    idle++;
    int down = idle > PATIENCE && idle < PATIENCE + DRIFT_TICKS + DRIFT_STAYS;
    if (idle > PATIENCE + 2 * DRIFT_TICKS + DRIFT_STAYS) idle = 0;
    /* Whoever comes back to the keys is not kept waiting. */
    drift = num_clamp(drift + (down ? 1 : idle < PATIENCE ? -16 : -1), 0, DRIFT_TICKS);
  }
  play.arena[1] = VIEW_TOP + (VIEW_BOTTOM - VIEW_TOP) * num_max(eased(sinking, SINK_TICKS), eased(drift, DRIFT_TICKS)) / 4096;
  play.arena[3] = play.arena[1] + SCREEN_H;
  for (int i = 0; i < LETTERS; i++){
    struct Letter* l = &letters[i];
    struct Stamp* s = stamp_of(i);
    int x = VIEW_X + l->x + l->vent;
    int y = VIEW_TOP + l->y;
    if (!burns[i] || !s) continue;
    int t = burns[i]++;
    if (t <= SPREAD + 16 && t % 2 == 1){
      /* The glow eats its way down, first here and there, then everywhere. Not
       * farther than the letter is wide, or its neighbours would catch it. */
      int in = VIEW_X + l->x + s->w / 2;
      scene_edit(EDIT_KINDLE, in, y + t * s->h / SPREAD, s->w / 2, i, 60);
      if (t > 16) scene_edit(EDIT_KINDLE, in, y + (t - 16) * s->h / SPREAD, s->w / 2, i, 256);
    }
    if (t < 90 && t % 2 == 0) spark_fire(SPARK_EMBER, (x << 8) + num_spread(2400), y << 8, 2, 420, 0, -420, i);
    if (t % 9 == 0 && !sinking) spark_fire(SPARK_EMBER, (VIEW_X + l->x + num_random(s->w)) << 8, (y + num_random(8)) << 8, 1, 150, 0, -260, i);
    if (t < 30) fire_lamp(x << 8, y << 8, 34, i, 1500 - t * 40);
  }
  if (age > ROUND && !sinking){
    int i = (age - ROUND) / 14;
    if (i < LETTERS && (age - ROUND) % 14 == 0){
      /* They go out one after the other. */
      struct Stamp* s = stamp_of(i);
      if (s) scene_edit(EDIT_DOOR, VIEW_X + letters[i].x, VIEW_TOP + letters[i].y + s->h, look_stamp_number(game_look, letters[i].stamp), 0, 0);
      burns[i] = 0;
      sound_play(SFX_SLURP, 90, 256 + i * 20);
    }
    if (i > LETTERS + 4){
      begin();
      hero_place(&wick, (VIEW_X + letters[0].x + 4) << 8, (VIEW_TOP + letters[0].y - 6) << 8);
    }
  }
}

/* The hearths in the far view: the middle of each and its sill (tools/art0.py).
 * The first burns in the picture itself. */
#define SUN_X 256
#define SUN_Y 347
struct Hearth {
  char* glow;                        /* a plate of data/ui: what its fire adds */
  short x;
  short y;
};
static struct Hearth hearths[7] = {
  {NULL, 174, 157}, {"glow-2", 339, 197}, {"glow-3", 197, 231}, {"glow-4", 315, 261}, {"glow-5", 210, 288}, {"glow-6", 300, 310}, {"glow-7", 221, 329}
};

/* Light on a place of the far view, with its middle there. */
static void shine(char* name, int x, int y, int dim){
  struct Plate* p = game_plate(name);
  if (p) scene_show(p, x - scene->view.far_x - p->w / 2, y - scene->view.far_y - p->h / 2, dim);
}

/* The far view, the hearths that burn in the saved game, and after the end the sun. */
static void draw(void){
  scene->view.far_x = FAR_X;
  scene->view.far_y = (scene->view.y - VIEW_TOP) * FAR_BOTTOM / (VIEW_BOTTOM - VIEW_TOP);
  /* Whatever burns down there in the game that is saved burns here. */
  for (int i = 1; i < 7; i++)
    if (burning >> (i + 1) & 1) shine(hearths[i].glow, hearths[i].x, hearths[i].y - 4, 8 + (num_sin(age * (9 + i) + i * 150) >> 9) + num_random(3));
  if (saved.finished){
    shine("glow-sun", SUN_X, SUN_Y, 0);
    struct Plate* sky = game_plate("glow-sky");
    if (sky && scene->view.far_y < sky->h) scene_show(sky, 0, -scene->view.far_y, 0);
  }
}

void title_sink(void){
  if (!sinking) sinking = 1;
  look_down();
}

void title_wake(void){ idle = 0; }

int title_sunk(void){ return num_min(sinking, SINK_TICKS) * 256 / SINK_TICKS; }

/* The title as a stratum: see strata.h. */
void stratum0(struct Stratum* s){
  s->enter = enter;
  s->steer = steer;
  s->tick = tick;
  s->draw = draw;
  s->thing = put;
}
