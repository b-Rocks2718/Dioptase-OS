/* What the rooms of the Damp do: the places above, badly remembered. See
 * stratum7.h. Main process.
 *
 * Things of the map that this file knows; x and y are the upper left corner,
 * unless it says something else:
 *
 *   memory x y word w n       a ledge w characters wide that is only there while light falls on it; with
 *                             the word "rail" only while the train without a train is near, with the word
 *                             "hall" only while group n of them is remembered (rooms_remember)
 *   train x y w               its line: upper edge of the rails, from the end (left) to the start (right)
 *   flower x y word id        a white flower that opens while something burns beside it; signal id is on
 *                             while it is open. It stands below the place, or hangs above it if the word is
 *                             "hang"
 *   meadow x y w              small flowers along the ground, w characters wide, that are white until red is
 *                             back; they turn to him when he goes by
 *   warm x y w h              water in here turns to ice where fire strikes it, and the ice is warm
 *   gale x y w h              a cold wind that drains whoever does not stand on warm ice
 *   tide x y w h              a shaft of oil: while it burns it rises from its lower edge to its upper one
 *   sluice x y h              the opening it is entered by, h characters high from y down: a slab shuts it
 *                             while the oil would run out
 *   press x y w h             a block of black glass, w wide, that comes down by h in the dark; white fire
 *                             drives it up again
 */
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
#include "spit.h"
#include "flame.h"
#include "game.h"
#include "sound.h"
#include "thing.h"
#include "stratum7.h"

/* ---- Ledges that are only there while they are lit ---- */

#define COLUMN 8                     /* cells: they come and go in pieces this wide */
#define COLUMNS 96
#define SLABS 24
#define SLAB_THICK 6
#define STAYS 45                     /* ticks a piece is still there after its light is gone */
#define LIT_ENOUGH 40                /* light_at from which on something is remembered */
#define HOLE_STAYS 90                /* ticks */

/* Such a ledge, and which of its pieces are there. */
struct Slab {
  int x;
  int y;
  int columns;
  int rail;                          /* it does not care for light, but for the train */
  int group;                         /* nor does this one: a bit of `remembered`, or 0 */
  int next;                          /* the piece to look at */
  unsigned char there[COLUMNS];      /* by pieces: ticks left */
  unsigned char hole[COLUMNS];       /* and ticks for which it cannot come back */
};
static struct Slab* slabs;           /* SLABS */
static int slab_count;
static int remembered;

/* A piece of a ledge, or of the rails with a sleeper under it, is there all of a sudden. */
static void piece_comes(struct Slab* s, int k){
  int x = s->x + k * COLUMN;
  int y = s->y;
  if (s->rail){
    scene_edit(EDIT_BOX, x, y, COLUMN, 2, land_cell(METAL, x, y + 20));
    if (k & 1) scene_edit(EDIT_BOX, x + 1, y + 2, COLUMN - 1, 4, land_cell(BONE, x, y));
  } else {
    scene_edit(EDIT_BOX, x, y, COLUMN - 1, 1, CELL(BONE, COL_SALT + (k & 3)));
    scene_edit(EDIT_BOX, x, y + 1, COLUMN - 1, 3, land_cell(BONE, x + 3, y));
    scene_edit(EDIT_BOX, x + 1, y + 4, COLUMN - 3, 2, land_cell(BONE, x + 5, y + 40));
  }
  spark_add(SPARK_GLINT, x + 4 << 8, y << 8, 0, -40, 22, fire_tone(HUE_DAMP, 7), 2 + SPARK_ADD);
  spark_add(SPARK_GLINT, x + num_random(8) << 8, y + 4 << 8, num_spread(60), 40, 16, fire_tone(HUE_DAMP, 6), 1 + SPARK_ADD);
}

/* And it is gone again, but for a little dust. */
static void piece_goes(struct Slab* s, int k){
  int x = s->x + k * COLUMN;
  scene_edit(EDIT_BOX, x, s->y, COLUMN, SLAB_THICK, 0);
  for (int i = 0; i < 3; i++) spark_add(SPARK_DUST, x + num_random(8) << 8, s->y + num_random(6) << 8, num_spread(80), 60 + num_random(90), 34, skin_mix(110, 130, 150, 0), 1);
}

/* The line of the train: rails are there from so many cells behind its light to
 * so many ahead of it. */
#define RAILS_AHEAD 128
#define RAILS_BEHIND 236
static int rails_at(int x);

/* Whoever comes up from below a ledge or the rails goes through them, or else his own light, or the train's, would shut
 * him in down there: is he under the piece around that column? One that is not there does not come into being around
 * him either; but whoever stands upright is on the one before it, a little lower. */
#define UNDER_WIDE 15                /* cells to each side */
#define UNDER_DEEP 42
static int comes_through(struct Slab* s, int mid, int there){
  int deep = (wick.y >> 8) - s->y;
  if (deep <= -3 || deep >= UNDER_DEEP || num_abs((wick.x >> 8) - mid) >= UNDER_WIDE) return 0;
  if (deep > SLAB_THICK) return 1;
  /* At its own height, in flight: what is there is something to land on. */
  return !there && (wick.mode != HERO_HOLDS || wick.ny > -150);
}

/* His own fire carries him, however fast he is: what light the picture has comes a little later than he does. */
#define CARRIES 56                   /* cells: well within what he lights */
static int carries(struct Slab* s, int mid){
  int above = s->y - (wick.y >> 8);
  return play.flame > 0 && above > -SLAB_THICK && above < CARRIES && num_abs((wick.x >> 8) - mid) < CARRIES;
}

/* Is he on the piece around that column? Then he knows what these ledges are. */
#define HINT_LEDGES 23
static int stands_on(struct Slab* s, int mid){
  int above = s->y - (wick.y >> 8);
  return wick.mode == HERO_HOLDS && wick.ny < -200 && above > 0 && above < 14 && num_abs((wick.x >> 8) - mid) < COLUMN;
}

/* Some of its pieces are looked at in every tick: what has light on it is there, what has none goes after a while. */
static void tend_slab(struct Slab* s){
  int near = s->x < scene->view.x + SCREEN_W + 60 && s->x + s->columns * COLUMN > scene->view.x - 60 && s->y > scene->view.y - 60 && s->y < scene->view.y + SCREEN_H + 60;
  if (!near && !s->group) return;
  /* Those of the hall come piece by piece. */
  int looks = s->rail ? s->columns : s->group ? 1 : 12;
  for (int n = 0; n < looks && n < s->columns; n++){
    int k = s->next = (s->next + 1) % s->columns;
    int mid = s->x + k * COLUMN + COLUMN / 2;
    int visits = s->rail ? 1 : num_max(s->columns / looks, 1);
    int lit = s->rail ? rails_at(mid) : s->group ? s->group & remembered : carries(s, mid) || light_at(mid, s->y - 5) > LIT_ENOUGH;
    if (s->hole[k]){
      s->hole[k] = num_max(s->hole[k] - visits, 0);
      continue;
    }
    if (!s->group && comes_through(s, mid, s->there[k])){
      if (s->there[k]) piece_goes(s, k);
      s->there[k] = 0;
      continue;
    }
    if (lit){
      if (!s->there[k]) piece_comes(s, k);
      s->there[k] = STAYS;
      if (!s->rail && !s->group && stands_on(s, mid)) damp_learnt(HINT_LEDGES);
    } else if (s->there[k]){
      s->there[k] = num_max(s->there[k] - visits, 0);
      if (!s->there[k]) piece_goes(s, k);
    }
  }
}

void rooms_remember(int groups){ remembered = groups; }

void rooms_break(int x, int r){
  for (int i = 0; i < slab_count; i++){
    struct Slab* s = &slabs[i];
    for (int k = 0; s->group && k < s->columns; k++){
      if (!s->there[k] || num_abs(s->x + k * COLUMN + COLUMN / 2 - x) > r) continue;
      piece_goes(s, k);
      s->there[k] = 0;
      s->hole[k] = HOLE_STAYS;
      sound_play(SFX_CRUMBLE, 150, 280);
    }
  }
}

/* There are gaps in the line, which nobody sees in time who runs in the dark: at each end of a stretch of rails hangs a
 * small light, as long as that end is there. */
static void draw_rail_end(struct Slab* s, int k){
  int x = s->x + k * COLUMN + (k ? COLUMN - 1 : 0) << 8;
  int y = (s->y << 8) - 1000 + (num_sin(play.time * 13 + k * 90) >> 5);
  if (!s->there[k] || !game_near(x, y, 60)) return;
  skin_open();
  skin_limb(x, s->y << 8, 260, x, y, 200, SKIN_IRON);
  skin_layer = 2;
  skin_ball(x, y, 640, SKIN_FIRE(HUE_COPPER, 4));
  skin_ball(x, y, 340, SKIN_FIRE(HUE_COPPER, 7));
  skin_close(0);
  fire_lamp(x, y, 15, HUE_COPPER, 600);
}

/* Where nothing is there yet one sees that something could be; what is about to
 * be forgotten flickers. */
static void draw_slab(struct Slab* s){
  for (int k = 0; k < s->columns; k++){
    int x = s->x + k * COLUMN;
    int goes = s->rail ? !rails_at(x + COLUMN / 2) : s->group && !(s->group & remembered);
    if (goes && s->there[k] && play.time & 4 && game_near(x << 8, s->y << 8, 0)) for (int i = 0; i < COLUMN; i++) dark_dot(x + i, s->y, fire_tone(HUE_DAMP, 5));
    if (s->group || s->there[k] || !game_near(x << 8, s->y << 8, 0)) continue;
    int faint = 52 + (num_sin(play.time * 6 + k * 140) >> 8);
    unsigned tone = shade_dimmed(fire_tone(HUE_DAMP, 7), faint);
    dark_dot(x, s->y, tone);
    dark_dot(x + 5, s->y + 5, tone);
  }
  if (!s->rail) return;
  draw_rail_end(s, 0);
  draw_rail_end(s, s->columns - 1);
}

/* ---- The train that is not there ---- */

#define TRAIN_AWAY 0
#define TRAIN_ROLLS 1
#define TRAIN_WAITS 2                /* before a signal */
#define TRAIN_THERE 3
#define TRAIN_SPEED 440              /* 1/256 cells a tick: he runs at 560, */
#define TRAIN_HURRIES 620            /* and it is faster than that as soon as he is */
#define RUNS_AHEAD 56                /* so many cells ahead of its light: he must not run off the end of its rails */
#define TRAIN_PAUSE 200              /* ticks between two */
#define TRAIN_PATIENCE 600           /* ticks it waits for a signal */
#define TRAIN_BEFORE 24              /* cells before its line that its light appears */

/* It is a light on its way home, and what one makes out behind it. */
struct Train {
  int from;                          /* cells: the end of the line; 0 if there is none */
  int to;                            /* and its start, on the right */
  int y;                             /* upper edge of the rails */
  int x;                             /* 1/256 cells: its light */
  int state;
  int timer;
  int speed;
};
static struct Train train;

/* Are the rails there at this column? Around its light, and everywhere once it is home. */
static int rails_at(int x){
  if (hue_is_back(HUE_COPPER) || train.state == TRAIN_THERE) return 1;
  if (train.state == TRAIN_AWAY) return 0;
  int ahead = (train.x >> 8) - x;
  return ahead < RAILS_AHEAD && ahead > -RAILS_BEHIND;
}

/* What is as far as this from the rails, above or below them, has the light of the train on it while it goes by. */
#define TRAIN_SHINES 90              /* cells */
int rooms_train_shines(int x, int y){
  return train.from && x >= train.from && x <= train.to && num_abs(y - train.y) < TRAIN_SHINES && rails_at(x);
}

/* The signals beside the line. Creatures are only there while he is near; the train
 * has to know where all of them are, and what they say. */
#define SEMAPHORES 4
static int signals[SEMAPHORES];      /* their numbers in the map's list of things */
static int signal_x[SEMAPHORES];     /* cells */
static int signal_count;
static int signals_free;             /* a bit for each that says go */

#define HINT_RAILS 25
#define HINT_ICE 27
#define HINT_PRESS 28

/* Green fire frees it; anything else only makes it ring. Its arm is a, c its place
 * in the lists above, d where its pole stands (cells). */
static void semaphore_begin(struct Beast* b){
  b->d = land_floor(b->x >> 8, b->y >> 8) + 3;
  b->c = 0;
  for (int i = 0; i < signal_count; i++) if (signals[i] == b->thing) b->c = i;
  b->state = signals_free >> b->c & 1;
  b->a = b->state ? 180 : 0;
}

/* Its arm swings to where it belongs. As long as it says stop it can be struck, and glints; after that fire goes
 * past it. */
static void semaphore_think(struct Beast* b){
  int goal = b->state ? 180 : 0;
  b->a += (goal - b->a) / 6;
  b->shown = !b->state;
  b->spent = b->state;
  if (!b->state) thing_glint(b->x - 700, b->y - 900, b->thing);
}

/* It wants green fire. Nothing else moves it, but its lamp flares up, and that is green. */
static int semaphore_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points < 1 || b->state) return 0;
  if (hue != HUE_COPPER){
    sound_play(SFX_CLANG, 160, 300);
    if (hue < HUES) damp_refuses(b->x, b->y, HUE_COPPER);
    return 0;
  }
  b->state = 1;
  b->timer = 0;
  damp_learnt(HINT_RAILS);
  signals_free |= 1 << b->c;
  sound_play(SFX_LEVER, 230, 280);
  sound_play(SFX_BELL, 160, 340);
  spark_fire(SPARK_SPARK, b->x, b->y, 24, 900, 0, -100, HUE_COPPER);
  return 0;
}

/* The pole with its rungs, the arm, and the lamp, which burns brightly once the way is free. */
static void semaphore_draw(struct Beast* b){
  int a = TURN / 2 + b->a;                                  /* level: stop; aslant: go */
  int hx = b->x - 900;
  int hy = b->y - 3400;
  int px = b->x + 700;
  skin_open();
  skin_limb(px, b->d << 8, 520, px, b->y - 4600, 330, SKIN_IRON);
  skin_ball(px, b->y - 4900, 560, SKIN_IRON);
  /* Rungs, for somebody who once kept it clean. */
  for (int y = b->y + 3000; y < (b->d << 8) - 1000; y += 1900) skin_limb(px - 1100, y, 210, px + 1100, y, 210, SKIN_IRON);
  skin_layer = 2;
  skin_limb(px, hy, 480, px + num_cos(a) * 5200 / 4096, hy + num_sin(a) * 5200 / 4096, 620, b->state ? SKIN_BONE : SKIN_IRON);
  skin_layer = 3;
  skin_ball(b->x, b->y, 1500, SKIN_COAL);
  skin_layer = 4;
  skin_ball(b->x, b->y, 1000, b->state ? SKIN_FIRE(HUE_COPPER, 5) : SKIN_FIRE(HUE_COPPER, play.time & 32 ? 1 : 2));
  if (b->state) skin_ball(b->x - 150, b->y - 200, 560, SKIN_FIRE(HUE_COPPER, 7));
  skin_close(b->flash);
  fire_lamp(hx, b->y, b->state ? 18 : 10, HUE_COPPER, b->state ? 800 : 380);
}

/* Does a signal close ahead of it say stop? */
static int stop_ahead(void){
  for (int i = 0; i < signal_count; i++){
    int ahead = (train.x >> 8) - signal_x[i];
    if (!(signals_free >> i & 1) && ahead > 16 && ahead < 56) return 1;
  }
  return 0;
}

/* All of them say stop again, for the next train. */
static void signals_fall(void){
  signals_free = 0;
  for (int i = 0; i < BEASTS; i++) if (beasts[i].kind && thing_same(beasts[i].kind->name, "semaphore")) beasts[i].state = 0;
}

static void train_fades(void);

/* It comes when he is near its line, waits where a signal says stop, but not for ever, and has come home if he has
 * kept up with it. */
static void tick_train(void){
  struct Train* t = &train;
  if (!t->from || hue_is_back(HUE_COPPER) || t->state == TRAIN_THERE) return;
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int beside = x > t->from - 40 && x < t->to + 120 && num_abs(y - t->y) < 130;
  t->timer++;
  if (t->state == TRAIN_AWAY){
    if (!beside){
      t->timer = num_min(t->timer, TRAIN_PAUSE - 80);
      return;
    }
    if (t->timer == TRAIN_PAUSE - 70) sound_play(SFX_WHISTLE, 120, 190);
    if (t->timer < TRAIN_PAUSE) return;
    t->state = TRAIN_ROLLS;
    t->timer = 0;
    t->x = t->to + TRAIN_BEFORE << 8;
    t->speed = TRAIN_SPEED;
    signals_fall();
    return;
  }
  int stop = stop_ahead();
  int far = num_abs(t->x - wick.x) >> 8;
  t->speed = num_toward(t->speed, stop ? 0 : beside && t->x > wick.x && far > RUNS_AHEAD ? TRAIN_HURRIES : TRAIN_SPEED, stop ? 24 : 7);
  t->x -= t->speed;
  if (stop && t->speed == 0){
    if (t->state == TRAIN_ROLLS){
      t->state = TRAIN_WAITS;
      t->timer = 0;
      sound_play(SFX_LEVER, 200, 180);
    }
    if (t->timer % 60 == 30) sound_play(SFX_WHISTLE, 90, 230);
  } else if (t->state == TRAIN_WAITS && !stop){
    t->state = TRAIN_ROLLS;
    t->timer = 0;
    sound_play(SFX_WHISTLE, 170, 210);
  }
  sound_loop(LOOP_ENGINE, num_clamp(230 - far / 2, 0, 230) * num_min(t->speed + 60, TRAIN_SPEED + 60) / (TRAIN_SPEED + 60));
  if (t->speed && (t->x >> 8) % 26 < 2 && far < 260) sound_play(SFX_CLANG, num_max(90 - far / 3, 10), 150);
  if (game_near(t->x, t->y << 8, 40)){
    spark_add(SPARK_DUST, t->x + 2000 + num_spread(1500), (t->y - 26 << 8) + num_spread(800), t->speed / 3 + num_random(120), -90 - num_random(80), 60, skin_mix(46, 60, 74, 0), 2);
    if (t->speed > 100) spark_add(SPARK_GLINT, t->x + num_random(9000), (t->y - 2) << 8, num_random(200), -num_random(120), 12, fire_tone(HUE_COPPER, 5), 1 + SPARK_ADD);
  }
  int lost = t->state == TRAIN_WAITS && t->timer > TRAIN_PATIENCE;
  if ((t->x >> 8) < t->from + 24){
    /* It has come home, if he has come along. */
    if (beside && far < 230){
      t->state = TRAIN_THERE;
      sound_play(SFX_WHISTLE, 230, 260);
      sound_play(SFX_BELL, 200, 288);
      train_fades();
      hue_free(HUE_COPPER);
      return;
    }
    lost = 1;
  }
  if (lost || play.died){
    t->state = TRAIN_AWAY;
    t->timer = 0;
    sound_play(SFX_SLURP, 160, 170);
  }
}

/* What can be seen of it: lines that a wet finger might have drawn from memory,
 * from its light (0) to the right and up from the rails, in cells. Whoever
 * remembers it has mixed up its chimney with a hat. */
#define ENGINE_LINES 22
static short engine_lines[ENGINE_LINES][4] = {
  {5, 10, 64, 10}, {5, 29, 64, 29}, {5, 10, 2, 14}, {2, 14, 2, 25}, {2, 25, 5, 29},
  {12, 29, 12, 35}, {20, 29, 20, 35}, {5, 35, 28, 35}, {10, 36, 8, 51}, {22, 36, 25, 51}, {8, 51, 25, 51},
  {36, 29, 38, 35}, {38, 35, 46, 35}, {46, 35, 48, 29},
  {64, 10, 64, 44}, {59, 44, 93, 47}, {89, 46, 89, 10}, {64, 10, 89, 10},
  {70, 29, 83, 29}, {83, 29, 83, 39}, {83, 39, 70, 39}, {70, 39, 70, 29}
};
#define COACH_LINES 8
static short coach_lines[COACH_LINES][4] = {
  {-7, 13, 0, 13}, {0, 10, 56, 10}, {0, 10, 0, 40}, {56, 10, 56, 40}, {-3, 40, 59, 41},
  {4, 41, 10, 46}, {10, 46, 46, 47}, {46, 47, 52, 41}
};
#define COACHES 2
#define COACH_AT 98
#define COACH_STEP 64

/* One line of such a drawing: l is where it begins and ends, cells to the right of (x, y) and up from it. It
 * wavers, as if somebody drew it again and again. */
static void train_line(short* l, int x, int y, int seed, int colour){
  int w = num_sin(play.time * 7 + seed * 90) >> 5;
  int v = num_sin(play.time * 6 + seed * 210) >> 5;
  skin_limb(x + (l[0] << 8) + w, y - (l[1] << 8) + v, 190, x + (l[2] << 8) + v, y - (l[3] << 8) - w, 150, colour);
}

/* One of its wheels: points that go round. */
static void train_wheel(int x, int y, int r, int back){
  int turn = back ? train.x >> 3 : -(train.x >> 3);
  for (int k = 0; k < 11; k++){
    int a = turn + k * TURN / 11;
    skin_ball(x + (num_cos(a) * r >> 4), y - (r << 8) + (num_sin(a) * r >> 4), k ? 250 : 420, SKIN_FIRE(k ? HUE_DAMP : HUE_COPPER, k ? 2 : 4));
  }
}

/* The engine, its coaches with hats at the windows, the wheels, and its light, which grows weak while it waits. */
static void draw_train(void){
  struct Train* t = &train;
  if (!t->from || (t->state != TRAIN_ROLLS && t->state != TRAIN_WAITS) || !game_near(t->x + (110 << 8), t->y << 8, 240)) return;
  int y = t->y - 17 << 8;
  int foot = (t->y << 8) + (num_sin(t->x >> 5) >> 6);
  int waver = num_sin(play.time * 40) >> 8;
  int dim = t->state == TRAIN_WAITS ? 256 - t->timer * 170 / TRAIN_PATIENCE : 256;
  int line = SKIN_FIRE(HUE_DAMP, dim > 160 ? 2 : 1);
  skin_open();
  for (int i = 0; i < ENGINE_LINES; i++) train_line(engine_lines[i], t->x, foot, i, line);
  for (int c = 0; c < COACHES; c++){
    int cx = t->x + (COACH_AT + c * COACH_STEP << 8);
    if (!game_near(cx + 7000, foot, 40)) continue;
    for (int i = 0; i < COACH_LINES; i++) train_line(coach_lines[i], cx, foot, i + c * 9 + 30, line);
    /* Hats are going home in it. */
    for (int k = 0; k < 3; k++){
      int wx = cx + (10 + k * 18 << 8);
      int hy = foot - (24 << 8) + (num_sin(play.time * 9 + k * 300 + c * 170) >> 5);
      skin_layer = 1;
      skin_limb(wx - 700, foot - (28 << 8), 1500, wx + 700, foot - (28 << 8), 1500, SKIN_FIRE(HUE_COPPER, dim > 160 ? 2 : 1));
      if (k == 1 + c) continue;
      skin_layer = 2;
      skin_limb(wx - 1250, hy - 500, 260, wx + 1250, hy - 500, 260, SKIN_COAL);
      skin_limb(wx, hy - 800, 680, wx + 60, hy - 1500, 720, SKIN_COAL);
    }
  }
  skin_layer = 2;
  train_wheel(t->x + (14 << 8), foot, 8, 0);
  train_wheel(t->x + (35 << 8), foot, 8, 0);
  train_wheel(t->x + (78 << 8), foot, 10, 1);
  for (int c = 0; c < COACHES; c++) for (int k = 0; k < 2; k++) train_wheel(t->x + (COACH_AT + 11 + c * COACH_STEP + k * 35 << 8), foot, 6, 0);
  skin_layer = 3;
  skin_ball(t->x, y, 1500, SKIN_FIRE(HUE_COPPER, dim > 160 ? 4 : 2));
  skin_layer = 4;
  skin_ball(t->x - 200, y, 1000, SKIN_FIRE(HUE_COPPER, dim > 160 ? 6 : 4));
  skin_ball(t->x - 300, y, 600, SKIN_WHITE);
  /* The rails end before the small light that runs ahead of it, and behind the red one at its last coach. */
  int first = t->x - (RAILS_AHEAD << 8);
  int last = t->x + (COACH_AT + COACHES * COACH_STEP << 8);
  int bob = num_sin(play.time * 21) >> 3;
  skin_ball(first, foot - 1900 + bob, 620, SKIN_FIRE(HUE_COPPER, 4));
  skin_ball(first, foot - 1900 + bob, 340, SKIN_FIRE(HUE_COPPER, 7));
  skin_ball(last, foot - (14 << 8), 800, SKIN_FIRE(HUE_STRONTIUM, 3));
  skin_ball(last + 60, foot - (14 << 8), 480, SKIN_FIRE(HUE_STRONTIUM, play.time & 16 ? 6 : 5));
  skin_close(0);
  fire_lamp(first, foot - 1900 + bob, 18, HUE_COPPER, 700);
  fire_lamp(last + 300, foot - (12 << 8), 26, HUE_STRONTIUM, 900);
  fire_lamp(t->x - 1200, y, 34, HUE_COPPER, (1500 + waver * 6) * dim >> 8);
  fire_lamp(t->x - (66 << 8), y, 34, HUE_COPPER, 900 * dim >> 8);
  fire_lamp(t->x + (128 << 8), y - 2600, 26, HUE_COPPER, 420 * dim >> 8);
  fire_lamp(t->x + (192 << 8), y - 2600, 26, HUE_COPPER, 420 * dim >> 8);
}

/* It is where it wanted to go, and nobody has to remember it any longer. */
static void train_fades(void){
  int foot = train.y << 8;
  for (int i = 0; i < ENGINE_LINES + COACHES * COACH_LINES; i++){
    short* l = i < ENGINE_LINES ? engine_lines[i] : coach_lines[(i - ENGINE_LINES) % COACH_LINES];
    int x = train.x + (i < ENGINE_LINES ? 0 : COACH_AT + (i - ENGINE_LINES) / COACH_LINES * COACH_STEP << 8);
    for (int k = 0; k < 5; k++)
      spark_add(SPARK_GLINT, x + (l[0] * (4 - k) + l[2] * k << 6), foot - (l[1] * (4 - k) + l[3] * k << 6), num_spread(50), -40 - num_random(60), 50 + num_random(40), fire_tone(HUE_DAMP, 5), 1 + SPARK_ADD);
  }
  spark_fire(SPARK_EMBER, train.x, (train.y - 17) << 8, 50, 900, 0, -120, HUE_COPPER);
}

/* ---- White flowers ---- */

#define FLOWERS 8
#define STALK 34                     /* cells from the ground to the blossom */
#define SEES_FIRE 46                 /* cells from its blossom or the middle of its stalk: how near something has to burn */
#define OPEN 200                     /* of 256: it counts as open */
#define GARDEN_WIDE 760              /* cells: from anywhere in the garden all of its flowers are watched, because
                                      * they have to be open at the same time */
#define AMONG_X 150                  /* cells: whoever is so near to a blossom is in the garden */
#define AMONG_Y 100
struct Flower {
  int x;                             /* cells: where it is rooted */
  int y;
  int up;                            /* -1 it stands, 1 it hangs */
  int id;
  int open;                          /* 0 .. 256 */
};
static struct Flower flowers[FLOWERS];
static int flower_count;
static int garden_done;              /* all of them were open at once */

/* Does something burn near a place (cells)? */
static int fire_near(int x, int y){
  if (light_near(x << 8, y << 8, SEES_FIRE)) return 1;
  if (!play.died && play.flame > 60 && num_abs((wick.x >> 8) - x) < SEES_FIRE && num_abs((wick.y >> 8) - y) < SEES_FIRE) return 1;
  for (int i = 0; i < 3; i++) if (CELL_MAT(world_at(x + num_spread(20), y + num_spread(24))) == FLAME) return 1;
  return 0;
}

/* Each opens while something burns beside it, and closes again much more slowly. When all are open at once, red is
 * free. */
static void tick_flowers(void){
  int all = flower_count > 0;
  int among = 0;
  int done = garden_done || hue_is_back(HUE_STRONTIUM);
  for (int i = 0; i < flower_count; i++){
    struct Flower* f = &flowers[i];
    int hx = f->x;
    int hy = f->y + f->up * STALK;
    if (!game_near(hx << 8, hy << 8, GARDEN_WIDE) && !done){
      all = 0;
      continue;
    }
    if (num_abs((wick.x >> 8) - hx) < AMONG_X && num_abs((wick.y >> 8) - hy) < AMONG_Y) among = 1;
    int lit = done || fire_near(hx, f->y + f->up * STALK / 2) || fire_near(hx, hy);
    if (!lit) thing_glint(hx << 8, hy << 8, i * 11 + 5);
    int was = f->open;
    f->open = num_clamp(f->open + (lit ? 5 : -(play.time % 3 == 0)), 0, 256);
    if (was < OPEN && f->open >= OPEN){
      sound_play(SFX_CHOIR, 150, 230 + i * 40);
      spark_burst(SPARK_FLAKE, hx << 8, hy << 8, 20, 500, 0, -60, 70, fire_tone(HUE_STRONTIUM, 5), 2);
    }
    if (f->open < OPEN) all = 0;
    thing_send(f->id, f->open >= OPEN);
    if (f->open > 120 && play.time % 9 == i) spark_add(SPARK_FLAKE, (hx << 8) + num_spread(2600), (hy << 8) + num_spread(1500), num_spread(60), 50, 90, fire_tone(HUE_STRONTIUM, 4 + num_random(3)), 1);
  }
  if (among && !done) damp_stays("goal-2");
  if (all && !done){
    garden_done = 1;
    sound_sting(STING_LAMP);
    hue_free(HUE_STRONTIUM);
  }
}

int rooms_flowers(void){
  int n = 0;
  for (int i = 0; i < flower_count; i++) n += flowers[i].open >= OPEN;
  return n;
}

/* A stalk with two leaves, and seven petals, which are a bud as long as it is cold. */
static void draw_flower(struct Flower* f, int seed){
  int x = f->x << 8;
  int y = f->y << 8;
  int up = f->up;
  if (!game_near(x, y + (up * STALK << 8), 100)) return;
  int sway = num_sin(play.time * 7 + seed * 300);
  int hx = x + (sway >> 3);
  int hy = y + (up * STALK << 8);
  int red = f->open >= OPEN;
  int base = up < 0 ? 768 : 256;                            /* the way it looks */
  skin_open();
  for (int k = 0; k < 8; k++){
    int c = (k + 1) * (k + 1) * (sway >> 3) >> 6;
    int b = k * k * (sway >> 3) >> 6;
    skin_limb(x + b, y + (up * STALK * k << 5), 560 - k * 30, x + c, y + (up * STALK * (k + 1) << 5), 530 - k * 30, SKIN_BONE);
  }
  /* Two leaves, and thorns of light where it has begun to feel warm. */
  skin_limb(x, y + (up * 10 << 8), 380, x + 2900, y + (up * 15 << 8) - (sway >> 4), 140, SKIN_BONE);
  skin_limb(x, y + (up * 6 << 8), 380, x - 2700, y + (up * 12 << 8) + (sway >> 4), 140, SKIN_BONE);
  /* Petals that lie close together as a bud, and spread when it opens. */
  for (int k = 0; k < 7; k++){
    int side = k - 3;
    int a = base + side * (10 + f->open * 118 / 256) + (sway >> 7);
    int long_ = 2600 + f->open * 6 - num_abs(side) * 90;
    int tip = side * 12;
    skin_layer = 3 + (k & 1);
    int mx = hx + (num_cos(a) * (long_ >> 1) >> 12);
    int my = hy + (num_sin(a) * (long_ >> 1) >> 12);
    int c = red ? SKIN_FIRE(HUE_STRONTIUM, 3 + (k & 1)) : f->open > 90 ? SKIN_FIRE(HUE_STRONTIUM, 1 + (k & 1)) : SKIN_BONE;
    skin_limb(hx, hy, 420, mx, my, 820, c);
    skin_limb(mx, my, 820, hx + (num_cos(a + tip) * long_ >> 12), hy + (num_sin(a + tip) * long_ >> 12), 260, c);
  }
  skin_layer = 6;
  skin_ball(hx, hy, 640, red ? SKIN_FIRE(HUE_STRONTIUM, 7) : SKIN_STONE);
  skin_close(0);
  if (f->open > 60) fire_lamp(hx, hy, 12 + f->open / 14, HUE_STRONTIUM, f->open * 4);
}

/* ---- The meadow ---- */

/* It takes its colour from the middle outwards, in a wave that begins where he
 * is when the last of the large flowers has opened. */
#define MEADOWS 8
#define TUFTS 64
#define TUFT_STEP 9                  /* cells from one to the next */
#define WAVE_FAST 4                  /* cells a tick */
struct Meadow {
  int x;
  int count;
  short root[TUFTS];                 /* cells: the ground below each */
};
static struct Meadow meadows[MEADOWS];
static int meadow_count;
static int wave;                     /* cells: how far the colour has come; 0 before it begins */
static int wave_x;
static int wave_y;

/* One row of tufts. They bend to where he goes by, and those that the wave has reached are red. */
static void draw_meadow(struct Meadow* m){
  int back = hue_is_back(HUE_STRONTIUM);
  int breeze = play.time * 5;
  for (int i = 0; i < m->count; i++){
    int x = m->x + i * TUFT_STEP + (i * 37 & 3);
    int y = m->root[i];
    if (!y || !game_near(x << 8, y << 8, 4)) continue;
    int seed = i * 53 + m->x;
    int high = 5 + (seed & 7);
    int dx = (wick.x >> 8) - x;
    int far = num_abs(dx) + num_abs((wick.y >> 8) - y);
    int lean = (num_sin(breeze + x * 9) >> 5) + (far < 90 ? num_clamp(dx * 14, -500, 500) * (90 - far) / 90 : 0);
    int hx = (x << 8) + lean;
    int hy = y - high << 8;
    int to = num_abs(x - wave_x) + num_abs(y - wave_y);
    int red = back || (wave && to < wave);
    if (wave && !back && to >= wave - WAVE_FAST && to < wave){
      spark_add(SPARK_FLAKE, hx, hy, num_spread(200), -120 - num_random(200), 80, fire_tone(HUE_STRONTIUM, 6), 1);
      spark_add(SPARK_GLINT, hx, hy, 0, -60, 26, fire_tone(HUE_STRONTIUM, 7), 2 + SPARK_ADD);
    }
    skin_limb(x << 8, (y + 1) << 8, 170, hx, hy, 150, red ? SKIN_WOOD : SKIN_STONE);
    int petal = red ? SKIN_FIRE(HUE_STRONTIUM, 2 + (seed >> 3 & 3)) : SKIN_BONE;
    int size = 330 + (seed >> 5 & 3) * 70;
    skin_ball(hx - 330, hy, size, petal);
    skin_ball(hx + 330, hy, size, petal);
    skin_ball(hx, hy - 330, size, petal);
    if (!(seed & 3)) skin_ball(hx, hy, 260, red ? SKIN_FIRE(HUE_SODIUM, 6) : SKIN_WHITE);
  }
}

/* The wave runs on; until there is one its beginning is wherever he is. */
static void tick_meadows(void){
  if (garden_done && wave < 4000 && !home_is_on()) wave += WAVE_FAST;
  if (!wave){
    wave_x = wick.x >> 8;
    wave_y = wick.y >> 8;
  }
}

/* All rows on one sheet, since every tuft is tiny. */
static void draw_meadows(void){
  if (!meadow_count) return;
  skin_open();
  for (int i = 0; i < meadow_count; i++) draw_meadow(&meadows[i]);
  skin_close(0);
}

/* ---- Warm ice ---- */

/* A place in cells, w x h large. */
struct Area {
  int x;
  int y;
  int w;
  int h;
};
static struct Area warm;
static struct Area gale;

/* Is a place in it? One that this map does not have is 0 wide, and nothing is in it. */
static int inside(struct Area* a, int x, int y){ return a->w && x >= a->x && y >= a->y && x < a->x + a->w && y < a->y + a->h; }

/* As the map gives it: its upper left corner, and how many characters it is wide and high. */
static void set_area(struct Area* a, struct Thing* t){
  a->x = t->x;
  a->y = t->y;
  a->w = t->value << TILE_SHIFT;
  a->h = t->more << TILE_SHIFT;
}

/* Where his fire has made ice; it melts again when it is left alone. A spit that
 * goes along close above the water leaves a road of it below. */
#define FLOES 64
#define FLOE_LONG 900                /* ticks it lasts */
#define FLOE_R 17
#define FLOE_ROAD 15                 /* the same for the pieces of a road */
#define ROAD_LOW 36                  /* cells above the water at which a spit still makes one */
#define ROAD_COSTS 7                 /* ticks of its flight for each piece */
#define UNDER_FAR 32                 /* cells from him to the ice he makes while he is in the water himself */
struct Floe {
  int x;
  int y;
  int left;
};
static struct Floe floes[FLOES];
static int next_floe;
static int froze;                    /* the tick of the last one: they are only heard now and then */
static int spat;                     /* how often he had spat the last time somebody looked */

/* Water around a place is ice for a while. If there are too many pieces the oldest one melts for it. */
static void add_floe(int x, int y, int r){
  struct Floe* f = &floes[next_floe];
  next_floe = (next_floe + 1) % FLOES;
  if (f->left) scene_edit(EDIT_TURN, f->x, f->y, FLOE_R + 1, ICE, WATER);
  f->x = x;
  f->y = y;
  f->left = FLOE_LONG;
  scene_edit(EDIT_TURN, x, y, r, WATER, ICE);
}

/* Such a piece, and what joins it to a shore close by; it glints, and crackles. */
static void freeze(int x, int y, int r){
  add_floe(x, y, r);
  damp_learnt(HINT_ICE);
  /* It grows on to a shore that is close, so that nobody slips down in between. */
  for (int side = -1; side <= 1; side += 2){
    int d = r - 2;
    while (d < r + 22 && !IS_FIRM(CELL_MAT(world_at(x + side * d, y)))) d += 3;
    if (d < r + 22 && CELL_MAT(world_at(x + side * d, y)) != ICE) add_floe(x + side * (d - 6), y, r);
  }
  spark_fire(SPARK_GLINT, x << 8, y << 8, 6, 500, 0, -60, HUE_SODIUM);
  if (play.time - froze < 9 && play.time > froze) return;
  froze = play.time;
  sound_play(SFX_FREEZE, 130, 330 + num_random(60));
}

/* The surface of the water below a place in the air, or -1. */
static int below(int x, int y, int most){
  for (int j = 0; j < most; j += 2){
    int mat = CELL_MAT(world_at(x, y + j));
    if (mat == WATER) return y + j;
    if (mat >= GAS_END) return -1;
  }
  return -1;
}

/* A spit goes out in the water it is born in (spit.c), before anybody here sees it. So that whoever has fallen in can
 * still make ice to climb out on, it freezes where that spit was meant to go. */
static void spit_under(void){
  int fresh = play.spits != spat;
  int x;
  int y;
  spat = play.spits;
  hero_mouth(&wick, &x, &y);
  if (!fresh || saved.hue == HUE_CRYOLITE || !inside(&warm, x >> 8, y >> 8) || CELL_MAT(world_at(x >> 8, y >> 8)) != WATER) return;
  freeze((wick.x >> 8) + (num_cos(wick.aim) * UNDER_FAR >> 12), (wick.y >> 8) + (num_sin(wick.aim) * UNDER_FAR >> 12), FLOE_R);
}

/* What his fire makes of this water, what cold undoes, and which pieces have had their time. */
static void tick_warm(void){
  if (!warm.w || !game_near(warm.x + warm.w / 2 << 8, warm.y + warm.h / 2 << 8, warm.w)) return;
  spit_under();
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    int x = s->x >> 8;
    int y = s->y >> 8;
    if (!s->side || s->way == FLY_ORBIT || x < warm.x || x >= warm.x + warm.w || y < warm.y - ROAD_LOW || y >= warm.y + warm.h) continue;
    /* What the cold throws, and his own frost, undo what fire has made. */
    int cold = s->side != SPIT_OURS || s->hue == HUE_CRYOLITE;
    int hit = 0;
    for (int k = 1; k <= 3 && !hit; k++){
      x = s->x + s->vx * k / 2 >> 8;
      y = s->y + s->vy * k / 2 >> 8;
      hit = CELL_MAT(world_at(x, y));
      if (hit != WATER && hit != ICE) hit = 0;
    }
    if (hit && cold){
      scene_edit(EDIT_TURN, x, y, FLOE_R, ICE, WATER);
      if (hit == ICE) sound_play(SFX_ICE, 160, 300);
      if (s->side == SPIT_OURS) s->side = 0;
    } else if (hit == WATER){
      freeze(x, y + 6, s->way == FLY_BOMB ? 30 : FLOE_R);
      s->side = 0;
    } else if (!hit && !cold && (s->life & 3) == 0){
      int top = below(x, y, ROAD_LOW);
      if (top < 0) continue;
      freeze(x, top + 8, FLOE_ROAD);
      s->life = num_max(s->life - ROAD_COSTS, 1);
    }
  }
  for (int i = 0; i < FLOES; i++){
    struct Floe* f = &floes[i];
    if (!f->left || --f->left) continue;
    scene_edit(EDIT_TURN, f->x, f->y, FLOE_R + 1, ICE, WATER);
    sound_play(SFX_SPLASH, 50, 330);
  }
}

/* Is there warm ice under his feet? */
static int on_warm_ice(void){
  if (wick.mode != HERO_HOLDS || !inside(&warm, wick.x >> 8, wick.y >> 8)) return 0;
  for (int k = 5; k < 9; k++) if (CELL_MAT(world_at((wick.x - wick.nx * k) >> 8, (wick.y - wick.ny * k) >> 8)) == ICE) return 1;
  return 0;
}

/* The wind drains him and blows him back. On warm ice it cannot harm him, and he gets some of its warmth. */
static void tick_gale(void){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int warmed = on_warm_ice();
  if (warmed && !play.died && !play.ember){
    play.flame = num_min(play.flame + 6, game_most());
    if (play.time % 7 == 0) spark_fire(SPARK_GLINT, wick.x - wick.nx * 5 + num_spread(1500), wick.y - wick.ny * 5, 1, 90, 0, -120, HUE_SODIUM);
  } else if (warmed) flame_gain(12);
  if (!gale.w || !game_near(gale.x + gale.w / 2 << 8, gale.y + gale.h / 2 << 8, gale.w)) return;
  int gust = num_sin(play.time * 3) + num_sin(play.time * 7 + 300) >> 7;   /* -64 .. 64 */
  for (int i = 0; i < 2; i++){
    int fx = scene->view.x + num_random(SCREEN_W + 80);
    int fy = scene->view.y + num_random(SCREEN_H);
    if (inside(&gale, fx, fy) && CELL_MAT(world_at(fx, fy)) == AIR)
      spark_add(SPARK_DUST, fx << 8, fy << 8, -700 - gust * 4 - num_random(300), num_spread(60), 34, skin_mix(130, 160, 190, 0), 1);
  }
  if (!inside(&gale, x, y) || play.died) return;
  sound_loop(LOOP_WIND, 150 + gust);
  if (wick.mode == HERO_FLIES && wick.vx > -500) wick.vx -= 9 + gust / 12;
  if (!warmed && play.time % 2 == 0) flame_drinks(3);
}

/* How warm it is: a light on each of the newest pieces, and embers that rise from all. */
static void draw_floes(void){
  int lamps = 0;
  for (int i = 0; i < FLOES; i++){
    struct Floe* f = &floes[(next_floe + FLOES - 1 - i) % FLOES];
    if (!f->left || !game_near(f->x << 8, f->y << 8, 60)) continue;
    int fresh = num_min(f->left, 200);
    int beat = num_sin(play.time * 9 + i * 160) >> 6;
    if (lamps < 6){
      lamps++;
      scene_lamp(f->x << 8, f->y - 16 << 8, 13, (520 + beat) * fresh / 200, (330 + beat / 2) * fresh / 200, 130 * fresh / 200);
    }
    if (play.time % 40 == i) spark_fire(SPARK_EMBER, (f->x << 8) + num_spread(2800), f->y - 6 << 8, 1, 60, 0, -90, HUE_SODIUM);
  }
}

/* ---- The shaft of oil ---- */

#define TIDE_LOOKS 9                 /* places across it that are looked at for flames */
#define TIDE_HOLDS 420               /* ticks it burns at its upper edge before it goes out by itself */
#define TIDE_TIRED 260               /* and ticks after that in which nothing can light it */
#define TIDE_SOAKS 190               /* ticks after which whoever swims in it has lit it himself */

/* The oil in its shaft, and the slab before the way in. */
struct Tide {
  struct Area area;
  int level;                         /* cells from its lower edge up */
  int burns;                         /* ticks it goes on rising without a flame being seen */
  int high;                          /* ticks it has been burning at its upper edge */
  int soaked;                        /* ticks he has been swimming in it */
  int slab_x;                        /* its sluice, cells: the middle of the slab, 0 if there is none */
  int slab_y;                        /* where it comes out */
  int slab_h;
  int shut;                          /* rows of it that are down */
};
static struct Tide tide;

#define SLUICE_W 10                  /* cells */

/* The slab comes down when the oil would run out through the opening, or once it burns and he is inside; and it
 * goes up again when neither is so. */
static void tick_sluice(struct Tide* t){
  if (!t->slab_x) return;
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int full = t->area.y + t->area.h - t->slab_y - t->slab_h - 10;             /* the level that is safe with it open */
  int down = t->level > full || (t->burns && x > t->slab_x + 14 && t->level > 6);
  int left = t->slab_x - SLUICE_W / 2;
  if (down && t->shut < t->slab_h){
    /* Whoever stands under it is pushed on in. */
    if (num_abs(x - t->slab_x) < 15 && y > t->slab_y - 4 && y < t->slab_y + t->slab_h + 4) hero_throw(&wick, 1100, -300, 10);
    if (t->shut == 0) sound_play(SFX_GATE, 230, 230);
    int rows = num_min(4, t->slab_h - t->shut);
    for (int k = 0; k < rows; k++) scene_edit(EDIT_BOX, left, t->slab_y + t->shut + k, SLUICE_W, 1, land_cell(METAL, left, t->slab_y + t->shut + k));
    t->shut += rows;
    if (t->shut >= t->slab_h){
      sound_play(SFX_CLANG, 256, 130);
      game_shake(700);
    }
  } else if (!down && t->shut > 0 && play.time % 2 == 0){
    if (t->shut == t->slab_h) sound_play(SFX_GATE, 170, 180);
    int rows = num_min(2, t->shut);
    t->shut -= rows;
    scene_edit(EDIT_BOX, left, t->slab_y + t->shut, SLUICE_W, rows, 0);
  }
}

/* Flames as high as Wick is long, higher here, lower there, that lean and sink back. */
#define TONGUES 9
#define TONGUE_LOW 10                /* cells */
static int tongue_x(struct Area* a, int i){ return a->x + a->w * (i * 2 + 1) / (TONGUES * 2) + (i * 37 % 7) - 3; }

/* How high flame i is just now, cells. */
static int tongue_high(int i){
  int t = play.time;
  return TONGUE_LOW + (i * 5 % 7) + ((num_sin(t * 15 + i * 390) + num_sin(t * 7 + i * 610) + num_sin(t * 29 + i * 170) / 2 + 10240) * 14 >> 13);
}

/* And how far it leans over, so many cells up. */
static int tongue_lean(int i, int up){ return num_sin(play.time * 11 + i * 270 - up * 14) * up >> 14; }

/* Some of them are real fire in every tick, so that what is painted there burns as well. Their smoke has no way out of
 * the shaft, and thousands of cells of it would keep the simulation busy: it is gone before it has risen far. */
#define SMOKE_LOW 12                 /* cells above the oil, and from there on so many rows in which it is taken away */
#define SMOKE_ROWS 48
static void tongues(struct Area* a, int top){
  scene_edit(EDIT_SWAP, a->x, num_max(top - SMOKE_LOW - num_random(SMOKE_ROWS), a->y), a->w, 4, SMOKE);
  for (int k = 0; k < 2; k++){
    int i = num_random(TONGUES);
    int high = tongue_high(i);
    int up = num_random(high);
    int x = tongue_x(a, i) + tongue_lean(i, up) + num_spread(3);
    scene_edit(EDIT_FIRE, num_clamp(x, a->x + 3, a->x + a->w - 4), top - 1 - up, 4 - up * 2 / high, HUE_SODIUM, 210 - up * 90 / high);
  }
  spark_fire(SPARK_EMBER, (a->x + num_random(a->w)) << 8, (top - 8 - num_random(16)) << 8, 1, 260, 0, -420, HUE_SODIUM);
}

/* He is a flame, and this is oil: whoever does not think of lighting it finds that it happens by itself. First only
 * sparks rise above him. top: the row of its surface. */
static void smoulder(struct Tide* t, int top){
  if (wick.in != OIL || wick.wet < 2 || t->burns || t->high >= TIDE_HOLDS || play.died || play.ember){
    t->soaked = num_max(t->soaked - 1, 0);
    return;
  }
  t->soaked++;
  if (t->soaked > TIDE_SOAKS / 2 && play.time % 7 == 0)
    spark_fire(SPARK_SPARK, wick.x + num_spread(1800), top - 1 << 8, t->soaked * 6 / TIDE_SOAKS, 300, 0, -340, HUE_SODIUM);
  if (t->soaked < TIDE_SOAKS) return;
  t->soaked = 0;
  scene_edit(EDIT_FIRE, wick.x >> 8, top - 3, 8, HUE_SODIUM, 230);
  sound_play(SFX_WHOOSH, 230, 190);
  t->burns = 40;
}

/* While anything burns on it the oil swells. Right at the top it burns out after some time, and sinks. */
static void tick_tide(void){
  struct Tide* t = &tide;
  struct Area* a = &t->area;
  if (!a->w || !game_near(a->x + a->w / 2 << 8, a->y + a->h - t->level << 8, 200)) return;
  tick_sluice(t);
  int bottom = a->y + a->h;
  /* The surface, a little above or below where it should be. */
  int x = a->x + 8 + num_random(a->w - 16);
  int top = bottom - t->level - 14;
  while (top < bottom + 40 && CELL_MAT(world_at(x, top)) != OIL) top++;
  for (int i = 0; i < TIDE_LOOKS; i++){
    int c = world_at(a->x + num_random(a->w), top - 1 - num_random(7));
    if (CELL_MAT(c) == FLAME) t->burns = 40;
  }
  if (t->burns) t->burns--;
  smoulder(t, top);
  if (t->level >= a->h) t->high++;
  else if (t->high < TIDE_HOLDS) t->high = 0;
  if (t->high >= TIDE_HOLDS){
    /* It has had enough, and swallows its own flames. */
    t->burns = 0;
    if (++t->high > TIDE_HOLDS + TIDE_TIRED && t->level == 0) t->high = 0;
    scene_edit(EDIT_SWAP, a->x, top - 1 - num_random(12), a->w, 2, FLAME);
  }
  if (t->burns){
    /* It swells as if it boiled, and burns all the better. */
    if (play.time % 2 == 0 && t->level < a->h) t->level++;
    tongues(a, top);
    int far = num_length((wick.x >> 8) - num_clamp(wick.x >> 8, a->x, a->x + a->w), (wick.y >> 8) - top);
    sound_loop(LOOP_FIRE, num_clamp(240 - far, 0, 220));
    if (play.time % 40 == 0 && far < 150) game_shake(260);
  } else {
    if (play.time % 4 == 0 && t->level > 0) t->level--;
    /* What lies there black in the dark gleams now and then, as oil does. */
    if (play.time % 11 == 0) spark_add(SPARK_GLINT, a->x + 3 + num_random(a->w - 6) << 8, top - 1 << 8, num_spread(40), 0, 20 + num_random(16), fire_tone(HUE_SODIUM, 3), 1 + SPARK_ADD);
  }
  int want = bottom - t->level;
  if (top > want) scene_edit(EDIT_SWAP, a->x, want, a->w, num_min(top - want + 1, 6), AIR | OIL << 6);
  else if (top < want - 1) scene_edit(EDIT_SWAP, a->x, top - 1, a->w, num_min(want - top, 3) + 1, OIL | AIR << 6);
}

/* Its fire lights the whole shaft: a hem of flame in three tones along the surface. */
static void draw_tide(void){
  struct Tide* t = &tide;
  struct Area* a = &t->area;
  int top = a->y + a->h - t->level;
  if (!a->w || !t->burns || !game_near(a->x + a->w / 2 << 8, top << 8, 60)) return;
  int big = num_min(t->burns, 30);
  skin_open();
  for (int x = a->x + 3; x < a->x + a->w - 2; x += 5){
    int r = 3 * 256 + (num_sin(play.time * 21 + x * 53) + 4096 >> 4);
    skin_disc(DISC_EDGE, x << 8, (top << 8) - r + 300, r, SKIN_FIRE(HUE_CARBON, 3));
    skin_disc(DISC_INSIDE, x << 8, (top << 8) - r / 2 + 100, r / 2, SKIN_FIRE(HUE_SODIUM, 4));
  }
  for (int i = 0; i < TONGUES; i++){
    int high = tongue_high(i) * big / 30;
    int thick = 5 + i * 3 % 4;
    for (int k = 0; k < 7; k++){
      int up = high * k / 6;
      int x = num_clamp(tongue_x(a, i) + tongue_lean(i, up), a->x + 4, a->x + a->w - 5) << 8;
      int r = (thick * (7 - k) + 5 << 8) * big / 210;
      int y = (top - up << 8) - r;
      skin_disc(DISC_EDGE, x, y, r + 320 - k * 40, SKIN_FIRE(HUE_CARBON, 3));
      if (k < 6) skin_disc(DISC_INSIDE, x, (top - up * 4 / 5 << 8) - r * 3 / 4, r * 3 / 4, SKIN_FIRE(HUE_SODIUM, 4));
      if (k < 4) skin_disc(DISC_GLITTER, x, (top - up * 3 / 5 << 8) - r / 2, r / 2, SKIN_FIRE(HUE_SODIUM, 6));
    }
    /* A lick that has come off its tip. */
    int age = (play.time + i * 13) % 34;
    if (age >= 12) continue;
    int lx = tongue_x(a, i) + tongue_lean(i, high) << 8;
    int ly = (top - high - 5 << 8) - age * 340;
    for (int k = 0; k < 3; k++) skin_disc(DISC_EDGE, lx, ly - k * 330, (12 - age) * (40 - k * 9) + 60, SKIN_FIRE(HUE_CARBON, 3));
  }
  skin_close(0);
  for (int i = 0; i < 3; i++){
    int waver = num_sin(play.time * 23 + i * 341) + num_sin(play.time * 37 + i * 500) >> 6;
    fire_lamp(a->x + a->w * (i * 2 + 1) / 6 << 8, top - 13 - i % 2 * 5 << 8, 30, HUE_SODIUM, big * (1500 + waver) / 30);
  }
}

/* ---- Presses ---- */

#define PRESSES 10
#define PRESS_TALL 40                     /* height of the block, cells */
#define PRESS_FAST 6                 /* cells a tick when it falls */
#define PRESS_GAP 13                 /* it stops this far above him: it bites, but does not swallow */
#define PRESS_HARM 15
#define PRESS_FLEES 4                /* and when it shrinks from white fire */
#define DAZZLED 130                  /* ticks for which that keeps it up there */
#define PRESS_UP 0
#define PRESS_WARNS 1
#define PRESS_FALLS 2
#define PRESS_DOWN 3
#define PRESS_RISES 4

/* A block of black glass on its way out of the ceiling or back into it. */
struct Press {
  int x;
  int y;                             /* the ceiling it comes out of */
  int w;
  int drop;                          /* how far it comes down */
  int at;                            /* and how far it is */
  int state;
  int timer;
  int held;                          /* ticks for which it does not come down */
  int seed;
};
static struct Press presses[PRESSES];
static int press_count;

/* The cells of a row of the block: black, with a gleam across it. */
static int press_cell(int row){ return CELL(OBSIDIAN, COL_OBSIDIAN + (row < 3 ? 6 : row > PRESS_TALL - 4 ? 5 : row == 12 ? 4 : (row * 5 >> 3) & 1)); }

/* Move the block to another height, row by row at its edges only. */
static void press_to(struct Press* p, int at){
  int was = p->at;
  if (at == was) return;
  p->at = at;
  for (int j = 0; j < PRESS_TALL; j++){
    int y = p->y + at - PRESS_TALL + j;
    if (y < p->y) continue;
    /* Only rows that look different now have to be written. */
    int before = y - (p->y + was - PRESS_TALL);
    if (before >= 0 && before < PRESS_TALL && press_cell(before) == press_cell(j)) continue;
    scene_edit(EDIT_BOX, p->x, y, p->w, 1, press_cell(j));
  }
  if (at < was){
    int from = num_max(p->y + at, p->y);
    scene_edit(EDIT_BOX, p->x, from, p->w, p->y + was - from, 0);
  } else if (p->y + was - PRESS_TALL < p->y + at - PRESS_TALL && p->y + at - PRESS_TALL > p->y){
    int from = num_max(p->y + was - PRESS_TALL, p->y);
    scene_edit(EDIT_BOX, p->x, from, p->w, p->y + at - PRESS_TALL - from, 0);
  }
}

static int press_known;               /* he has already driven one up */

/* White fire near it: in flight, stuck, in a brazier or in a watch light. Any other one on it only makes white sparks. */
static int dazzles(struct Press* p){
  int x = p->x + p->w / 2;
  int y = p->y + p->at - PRESS_TALL / 2;
  int lx;
  int ly;
  int hue;
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    int dx = num_abs((s->x >> 8) - x) - p->w / 2;
    int dy = num_abs((s->y >> 8) - y);
    if (s->side != SPIT_OURS || s->way == FLY_ORBIT || dx >= 34 || dy >= 70) continue;
    if (s->hue == HUE_MAGNESIUM) return DAZZLED;
    if (!press_known && dx < 4 && dy < PRESS_TALL / 2 + 4) damp_refuses(s->x, s->y, HUE_MAGNESIUM);
  }
  int light = light_near(x << 8, y + 40 << 8, 110);
  if (light && light_where(light, &lx, &ly, &hue) && hue == HUE_MAGNESIUM) return 8;
  return 0;
}

/* It warns, falls, bites whoever is under it, lies there for a while and rises. White fire drives it up, wherever it
 * is, and keeps it there. */
static void tick_press(struct Press* p){
  if (!game_near(p->x + p->w / 2 << 8, p->y + p->drop / 2 << 8, 170)) return;
  int glare = dazzles(p);
  if (glare > p->held){
    if (p->held == 0){
      press_known = 1;
      damp_learnt(HINT_PRESS);
      sound_play(SFX_ICE, 200, 190);
      sound_play(SFX_CHOIR, 120, 420);
    }
    p->held = glare;
    if (p->state != PRESS_UP) p->state = PRESS_RISES;
  }
  if (p->held){
    p->held--;
    if (p->state == PRESS_UP) return;
  }
  p->timer++;
  int loud = game_near(p->x + p->w / 2 << 8, p->y << 8, 60) ? 200 : 60;
  if (p->state == PRESS_UP && p->timer > 34 + (p->seed * 37) % 40){
    p->state = PRESS_WARNS;
    p->timer = 0;
    sound_play(SFX_WARN, loud * 3 / 4, 190);
  } else if (p->state == PRESS_WARNS){
    if (p->timer % 4 == 0) spark_burst(SPARK_DUST, p->x + num_random(p->w) << 8, p->y + p->at << 8, 1, 120, 0, 60, 40, skin_mix(60, 66, 80, 0), 1);
    if (p->timer > 24){
      p->state = PRESS_FALLS;
      p->timer = 0;
    }
  } else if (p->state == PRESS_FALLS){
    int most = p->drop;
    int x = wick.x >> 8;
    int y = wick.y >> 8;
    if (x > p->x - 7 && x < p->x + p->w + 7 && y > p->y + p->at - PRESS_TALL && y < p->y + p->drop + 6){
      most = num_max(num_min(most, y - p->y - PRESS_GAP), p->at);
      if (p->at + PRESS_FAST >= most && flame_hurt(PRESS_HARM, wick.x, wick.y - 2000)) most = num_max(p->at - 10, PRESS_TALL / 2);
    }
    press_to(p, num_min(p->at + PRESS_FAST, most));
    if (p->at < most) return;
    p->state = PRESS_DOWN;
    p->timer = 0;
    sound_play(SFX_BLAST_SMALL, loud, 150);
    game_shake(loud * 5);
    for (int i = 0; i < 8; i++) spark_burst(SPARK_DUST, p->x + num_random(p->w) << 8, p->y + p->at << 8, 2, 420, 0, -60, 40, skin_mix(80, 88, 100, 0), 1);
  } else if (p->state == PRESS_DOWN && p->timer > 46){
    p->state = PRESS_RISES;
    p->timer = 0;
  } else if (p->state == PRESS_RISES){
    if (p->held || p->timer % 2 == 0) press_to(p, num_max(p->at - (p->held ? PRESS_FLEES : 2), 12));
    if (p->at > 12) return;
    p->state = PRESS_UP;
    p->timer = 0;
  }
}

/* Whoever asks with E near a signal that says stop, or among the presses, sees the crystal of the fire that the nearest of them
 * yields to. What they are the map says (sight.h). */
#define ASKED_ASIDE 76               /* cells: from as far as the train waits before its signal, */
#define ASKED_BELOW 100              /* and from as far below */
void rooms_asked(void){
  int least = ASKED_ASIDE;
  int hue = -1;
  int x;
  int y;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    int aside = num_abs(b->x - wick.x) >> 8;
    if (!b->kind || b->state || aside >= least || num_abs(b->y - wick.y) >> 8 > ASKED_BELOW || !thing_same(b->kind->name, "semaphore")) continue;
    least = aside;
    hue = HUE_COPPER;
    x = b->x;
    y = b->y;
  }
  for (int i = 0; i < press_count; i++){
    struct Press* p = &presses[i];
    int aside = num_abs(p->x + p->w / 2 - (wick.x >> 8));
    int below = (wick.y >> 8) - p->y;
    if (aside >= least || below < 0 || below > ASKED_BELOW) continue;
    least = aside;
    hue = HUE_MAGNESIUM;
    x = p->x + p->w / 2 << 8;
    y = p->y + p->at << 8;
  }
  if (hue < 0) return;
  game_struck(x, y);
  game_wants(hue);
}

static int tooth;                    /* painted part */

/* Its teeth, and its eyes, which are shut as long as white fire holds it. */
static void draw_press(struct Press* p){
  int x = p->x + p->w / 2 << 8;
  int y = p->y + p->at << 8;
  if (!game_near(x, y, 50)) return;
  /* Teeth along its edge, and two eyes that are only open in the dark. */
  skin_open();
  for (int i = 0; i < p->w / 13; i++) skin_part(tooth, (p->x + 7 + i * 13) << 8, y - 300, TURN / 2 + num_spread(p->state == PRESS_WARNS ? 14 : 1), i & 1, 256, 200);
  int wide = p->held ? 0 : p->state == PRESS_WARNS || p->state == PRESS_FALLS ? 256 : 120;
  for (int k = -1; k <= 1; k += 2){
    int ex = x + k * (p->w * 58);
    int ey = y - (PRESS_TALL / 2 << 8);
    skin_layer = 2;
    skin_limb(ex - 1100, ey, 260, ex + 1100, ey, 260, C_INK + 2);
    if (wide < 40 || (p->at < 26)) continue;
    skin_layer = 3;
    skin_ball(ex - 420, ey, 760 * wide >> 8, SKIN_FIRE(HUE_DAMP, 5));
    skin_ball(ex + 420, ey, 760 * wide >> 8, SKIN_FIRE(HUE_DAMP, 5));
    skin_layer = 4;
    skin_ball(ex + num_clamp(wick.x - ex >> 6, -420, 420), ey + 100, 420 * wide >> 8, SKIN_FIRE(HUE_DAMP, 7));
  }
  skin_close(p->held ? 6 : 0);
  if (p->held > 8 && play.time % 4 == 0) spark_add(SPARK_GLINT, p->x + num_random(p->w) << 8, y - num_random(PRESS_TALL << 8), 0, 0, 14, fire_tone(HUE_MAGNESIUM, 6), 1 + SPARK_ADD);
}

/* ---- Black glass ---- */

/* Nothing holds on to it: whoever is on a wall or ceiling of it slides off. On a
 * floor of it one can stand. */
static void slide_off(void){
  if (wick.mode != HERO_HOLDS || wick.ny < -150) return;
  int glass = 0;
  for (int k = 5; k < 9; k++) if (CELL_MAT(world_at((wick.x - wick.nx * k) >> 8, (wick.y - wick.ny * k) >> 8)) == OBSIDIAN) glass = 1;
  if (!glass) return;
  hero_throw(&wick, wick.nx * 3 / 2, num_max(wick.vy, 60), 8);
  if (play.time % 3 == 0) sound_play(SFX_ICE, 60, 420);
  spark_add(SPARK_GLINT, wick.x - wick.nx * 5, wick.y - wick.ny * 5, 0, 60, 14, fire_tone(HUE_DAMP, 7), 1 + SPARK_ADD);
}

/* ---- All of it ---- */

void rooms_begin(void){
  slab_count = 0;
  remembered = 0;
  flower_count = 0;
  press_count = 0;
  train.from = 0;
  train.state = TRAIN_AWAY;
  train.timer = 0;
  warm.w = 0;
  gale.w = 0;
  tide.area.w = 0;
  tide.slab_x = 0;
  garden_done = 0;
  meadow_count = 0;
  wave = 0;
  for (int i = 0; i < FLOES; i++) floes[i].left = 0;
  signal_count = 0;
  signals_free = 0;
  for (int i = 0; i < land->things && signal_count < SEMAPHORES; i++){
    if (!thing_same(land->thing[i].word, "semaphore")) continue;
    signals[signal_count] = i;
    signal_x[signal_count++] = land->thing[i].x;
  }
  tooth = skin_figure("tooth");
}

int rooms_thing(struct Thing* t, int number){
  if (thing_same(t->kind, "memory")){
    if (!slabs || slab_count >= SLABS) return 1;
    struct Slab* s = &slabs[slab_count++];
    s->x = t->x;
    s->y = t->y;
    s->columns = num_min((t->value << TILE_SHIFT) / COLUMN, COLUMNS);
    s->rail = thing_same(t->word, "rail");
    s->group = thing_same(t->word, "hall") ? t->more : 0;
    s->next = 0;
    for (int k = 0; k < COLUMNS; k++) s->there[k] = s->hole[k] = 0;
    return 1;
  }
  if (thing_same(t->kind, "train")){
    train.from = t->x;
    train.to = t->x + (t->value << TILE_SHIFT);
    train.y = t->y;
    return 1;
  }
  if (thing_same(t->kind, "flower")){
    if (flower_count >= FLOWERS) return 1;
    struct Flower* f = &flowers[flower_count++];
    f->x = t->x;
    f->up = thing_same(t->word, "hang") ? 1 : -1;
    f->id = t->value;
    f->open = 0;
    if (f->up < 0) f->y = land_floor(t->x, t->y - 16) + 2;
    else {
      int y = t->y;
      while (y > WORLD_RIM && !IS_FIRM(CELL_MAT(world_at(t->x, y)))) y--;
      f->y = y - 1;
    }
    return 1;
  }
  if (thing_same(t->kind, "meadow")){
    if (meadow_count >= MEADOWS) return 1;
    struct Meadow* m = &meadows[meadow_count++];
    m->x = t->x;
    m->count = num_min((t->value << TILE_SHIFT) / TUFT_STEP, TUFTS);
    for (int i = 0; i < m->count; i++){
      int x = m->x + i * TUFT_STEP + (i * 37 & 3);
      int y = land_floor(x, t->y - 24);
      m->root[i] = y < t->y + 40 ? y : 0;
    }
    return 1;
  }
  if (thing_same(t->kind, "warm")){
    set_area(&warm, t);
    return 1;
  }
  if (thing_same(t->kind, "gale")){
    set_area(&gale, t);
    return 1;
  }
  if (thing_same(t->kind, "tide")){
    set_area(&tide.area, t);
    tide.level = 0;
    tide.burns = 0;
    tide.high = 0;
    tide.soaked = 0;
    tide.shut = 0;
    return 1;
  }
  if (thing_same(t->kind, "sluice")){
    tide.slab_x = t->x;
    tide.slab_y = t->y;
    tide.slab_h = t->value << TILE_SHIFT;
    return 1;
  }
  if (thing_same(t->kind, "press")){
    if (press_count >= PRESSES) return 1;
    struct Press* p = &presses[press_count++];
    p->x = t->x;
    p->y = t->y;
    p->w = t->value << TILE_SHIFT;
    p->drop = t->more << TILE_SHIFT;
    p->at = 0;
    p->state = PRESS_RISES;
    p->timer = 0;
    p->held = 0;
    p->seed = press_count;
    return 1;
  }
  return 0;
}

void rooms_rest(void){
  remembered = 0;
  if (train.state != TRAIN_THERE) train.state = TRAIN_AWAY;
  train.timer = 0;
  for (int i = 0; i < flower_count; i++) flowers[i].open = 0;
}

void rooms_steer(struct Pad* pad){
  slide_off();
}

void rooms_tick(void){
  tick_train();
  for (int i = 0; i < slab_count; i++) tend_slab(&slabs[i]);
  tick_flowers();
  tick_meadows();
  tick_warm();
  tick_gale();
  tick_tide();
  for (int i = 0; i < press_count; i++) tick_press(&presses[i]);
}

void rooms_draw(void){
  draw_train();
  for (int i = 0; i < slab_count; i++) draw_slab(&slabs[i]);
  for (int i = 0; i < flower_count; i++) draw_flower(&flowers[i], i);
  draw_meadows();
  draw_floes();
  draw_tide();
  for (int i = 0; i < press_count; i++) draw_press(&presses[i]);
}

/* What the rooms add to the creatures: things that can be hit. */
void rooms_init(void){
  slabs = (struct Slab*)plat_shared_pages(SLABS * sizeof(struct Slab));
  if (!slabs) plat_log("firedamp: stratum 7: no memory for the ledges that light remembers\n", 0);
  struct Kind* k = beast_kind("semaphore", 99, 1900, 0, semaphore_think, semaphore_draw);
  k->flags = KIND_CALM | KIND_HIDDEN;
  k->begin = semaphore_begin;
  k->struck = semaphore_struck;
}
