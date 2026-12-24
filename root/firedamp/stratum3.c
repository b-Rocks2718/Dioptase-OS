/* The Drowned Cistern: its lake, which can be made to rise and to sink, and the
 * gates and machines that go with it. What can be lit, turned and pulled is in
 * stratum3_works.c, its creatures are in stratum3_beasts.c, the Weir is in
 * stratum3_weir.c. Main process.
 *
 * Things of its map that others do not know. All that is about water comes
 * before "fill":
 *
 *   water x y name w h        a part of a body of water: upper left corner, and size. Doorways at its
 *                             edge belong to it, up to the metal of the door: air beside it that is left
 *                             out climbs through it as soon as something moves there
 *   dry x y name w h          a part that keeps its air
 *   level x y name n          the row at which that body stands when it is sent to level n
 *   fill x y                  the bodies are complete
 *   flood x y n id            a gate that is open while the lake is at one of the levels whose bits
 *                             are set in n, and shut otherwise; with an id also shut until that signal is on
 *   grate x y id              bars that go up when signal id is on, and stay there
 *   jam x y n                 wet logs across a tunnel three characters high, around its middle: when they are gone, bit n
 *                             of what works is set, and the lake sinks to its middle level. Before "fill"
 *   drip x y n                a place under a ceiling or an edge from which it drips, more for a larger n
 *   bubbles x y n             air that rises through water from there, n characters high
 *   shimmer x y r n           water that shines by itself: n of 100 cells within r cells. After "fill"
 *   fuel x y w h              wood that is there again after a rest: for fires one has to rely on
 *   mends x y w h             whatever is built there is whole again after a rest. After all that is
 *                             built there, before "fill"
 *   gully x y w               the lowest cells of w characters: water that comes there runs off
 *   current x y way w h       water that carries Wick away in a part of the pipe to the fountains while
 *                             there is pressure in it: right, down ...
 *   jet x y n                 a fountain, n characters high, which needs the same pressure
 *   fall x y v                the water that shoots out of the end of that pipe, v 1/256 cells in a tick,
 *                             and takes Wick with it
 *   shift x y                 where the next pump man comes from when there is none about
 *   float x y                 a ball that swims in the water named "basin", with a chain over two wheels to the slab
 *   slab x y                  that hangs in this doorway: the higher the ball, the deeper it sinks into the floor. Comes
 *                             before the float
 *   plug x y w                a slab of w characters in the floor or ceiling of a room, which slides away
 *                             when the fight in that room is won
 *   hatch x y w id            the same, but it opens when signal id is on, and stays open
 *   lid x y w                 the same, but it is open, and shut only while the stratum's boss lives and
 *                             fights
 *   scratch x y               the song of the valves, scratched into the wall
 *   case x y id               a hollow gem around whatever is there, which bursts when signal id comes on
 *   store x y                 the heap in the sodium store
 *   glass x y n m             the lake in small: a tube of glass on the wall, n cells high from there down, in which the
 *                             water stands as the lake does. It has a mark for each level, and those whose bits are set
 *                             in m are lit, as beside a gate that is open for these. A tall one stands in the pump house
 *   peep x y w                a crack through w characters of wall, for light to come through
 *   look x y n                what the picture goes to when the lake comes to rest at level n for the first time; with n = 3 at
 *                             its lowest, once the last wheel has been turned. A flood gate there waits for that with its
 *                             opening. n = 0: when it presses into the open pipe
 * And the water named "ring" stands at its level 1 when all candles that send SIGNAL_RING burn. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "grip.h"
#include "land.h"
#include "light.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "thing.h"
#include "sound.h"
#include "strata.h"
#include "deep.h"
#include "draught.h"
#include "stratum3.h"

static char* cistern_hints[16];      /* see stratum3 */

/* ---- What outlasts the end of the program ---- */

/* Is this work of the Cistern done? It stays so in the saved game. */
int cistern_works(int bit){ return saved.spare[3] >> (bit + 4) & 1; }

/* This work of the Cistern is done from now on, and saved. */
void cistern_make(int bit){
  saved.spare[3] |= 1 << (bit + 4);
  game_save();
}

int cistern_wants(void){ return saved.spare[3] & 3; }

/* ---- Bodies of water ---- */

static struct Water* waters;         /* WATERS */
static int water_count;
struct Water* lake;

struct Water* water_named(char* name){
  for (int i = 0; i < water_count; i++) if (thing_same(waters[i].name, name)) return &waters[i];
  return NULL;
}

/* The one a thing of the map belongs to, which is there from now on. */
static struct Water* water_of(char* name){
  struct Water* w = water_named(name);
  if (w || water_count >= WATERS) return w ? w : &waters[0];
  w = &waters[water_count++];
  w->name = name;
  w->parts = 0;
  w->level = 0;
  w->goal = 0;
  w->pace = 0;
  w->speed = 0;
  w->rest = 0;
  w->sore_rows = 0;
  for (int i = 0; i < 4; i++) w->rows[i] = 0;
  return w;
}

/* Add the area that a thing of the map stands for to a body of water: as water, or as
 * a part that stays dry. More parts than there is room for are left out. */
static void water_part(struct Water* w, struct Thing* t, int dry){
  if (w->parts >= WATER_PARTS) return;
  int i = w->parts++;
  w->x[i] = t->x;
  w->y[i] = t->y;
  w->w[i] = t->value << TILE_SHIFT;
  w->h[i] = t->more << TILE_SHIFT;
  w->dry[i] = dry;
}

#define TO_WATER (AIR | WATER << 6)  /* for EDIT_SWAP */
#define TO_AIR (WATER | AIR << 6)

/* Is it a row of this part, and not of one that is left out? */
static int has_row(struct Water* w, int part, int y){
  return !w->dry[part] && y >= w->y[part] && y < w->y[part] + w->h[part];
}

/* Where the next stretch of a row begins and ends, from x on: around what is dry.
 * Returns the end, or 0 when there is nothing left. */
static int stretch(struct Water* w, int part, int y, int* x){
  int end = w->x[part] + w->w[part];
  for (int k = 0; k < w->parts; k++){
    if (!w->dry[k] || y < w->y[k] || y >= w->y[k] + w->h[k]) continue;
    int from = w->x[k];
    int to = from + w->w[k];
    if (from <= *x && to > *x) *x = to;
    else if (from > *x && from < end) end = from;
  }
  return *x < end ? end : 0;
}

/* Change what is air or water in one row of it. */
static void swap_row(struct Water* w, int y, int how){
  for (int i = 0; i < w->parts; i++){
    if (!has_row(w, i, y)) continue;
    int x = w->x[i];
    int end;
    while ((end = stretch(w, i, y, &x)) != 0){
      scene_edit(EDIT_SWAP, x, y, end - x, 1, how);
      x = end;
    }
  }
}

/* While the world is being built: fill it up to its level, cell by cell. */
static void fill_water(struct Water* w){
  unsigned r = 12345;
  for (int i = 0; i < w->parts; i++){
    if (w->dry[i]) continue;
    for (int y = num_max(w->y[i], w->level); y < w->y[i] + w->h[i]; y++){
      int x = w->x[i];
      int end;
      while ((end = stretch(w, i, y, &x)) != 0){
        unsigned short* c = world_cells + (y << WORLD_SHIFT);
        for (; x < end; x++){
          if (c[x]) continue;
          r = r * 1664525u + 1013904223u;
          c[x] = sim_fresh(WATER, r);
        }
      }
    }
  }
}

void water_go(struct Water* w, int row, int pace){
  w->goal = row;
  w->pace = pace;
}

/* Foam and drops along its surface, where that can be seen. */
static void froth(struct Water* w){
  if (w->level < scene->view.y - 8 || w->level > scene->view.y + SCREEN_H + 8) return;
  int many = num_abs(w->speed) >> 5;
  for (int i = 0; i < w->parts; i++){
    if (!has_row(w, i, w->level)) continue;
    int x0 = num_max(w->x[i], scene->view.x);
    int x1 = num_min(w->x[i] + w->w[i], scene->view.x + SCREEN_W);
    for (int k = 0; k < many && x1 > x0; k++){
      int x = x0 + num_random(x1 - x0);
      if (CELL_MAT(world_at(x, w->level + 1)) != WATER) continue;
      spark_add(SPARK_DUST, x << 8, (w->level << 8) - 200, num_spread(260), -num_random(300), 14 + num_random(24), skin_mix(170, 220, 220, 0), 1 + (num_random(5) == 0));
    }
  }
}

/* Is a place inside of it, below its surface, where nothing is meant to be dry? */
static int is_inside(struct Water* w, int x, int y){
  int inside = 0;
  if (y < w->level) return 0;
  for (int i = 0; i < w->parts; i++){
    if (x < w->x[i] || x >= w->x[i] + w->w[i] || y < w->y[i] || y >= w->y[i] + w->h[i]) continue;
    if (w->dry[i]) return 0;
    inside = 1;
  }
  return inside;
}

/* A blast tears a hole into it. Water falls and spreads, but it is not pressed up
 * again; so what is empty below the surface is filled here. Looks at a few random
 * places of the picture soon find a hole, and then the rows around it are filled
 * one after the other, which looks like foam closing. */
#define MEND_LOOKS 9                 /* in a tick */
#define MEND_AROUND 18               /* rows above and below the place found, */
#define MEND_ROWS 4                  /* so many in a tick */
static void mend_waters(void){
  if (flame_bubble()) return;
  for (int k = 0; k < MEND_LOOKS; k++){
    int x = scene->view.x + num_random(SCREEN_W);
    int y = scene->view.y + num_random(SCREEN_H);
    if (CELL_MAT(world_at(x, y)) != AIR) continue;
    for (int i = 0; i < water_count; i++){
      struct Water* w = &waters[i];
      if (w->sore_rows > 0 || !is_inside(w, x, y)) continue;
      w->sore = num_max(y - MEND_AROUND, w->level);
      w->sore_rows = MEND_AROUND * 2;
    }
  }
}

/* Move a row on, if it is time, and see that nothing is missing. */
#define WATER_GAIN 5                 /* how fast it gets going */
#define WATER_LOOK 8                 /* ticks between two looks at the surface */
#define SIM_AROUND 96                /* cells around the picture in which anything can have moved */
static void tick_water(struct Water* w){
  int dir = w->goal > w->level ? 1 : w->goal < w->level ? -1 : 0;
  if (dir){
    w->sore_rows = 0;                /* where that was there may be air when it comes to rest */
    w->speed = num_toward(w->speed, dir * w->pace, WATER_GAIN);
    w->rest += w->speed;
    while (w->rest >= 256 && w->level < w->goal){
      swap_row(w, w->level, TO_AIR);
      w->level++;
      w->rest -= 256;
    }
    while (w->rest <= -256 && w->level > w->goal){
      w->level--;
      swap_row(w, w->level, TO_WATER);
      w->rest += 256;
    }
    froth(w);
    return;
  }
  w->speed = 0;
  w->rest = 0;
  for (int k = 0; k < MEND_ROWS && w->sore_rows > 0; k++) swap_row(w, w->sore + --w->sore_rows, TO_WATER);
  if (play.time % WATER_LOOK || w->level < scene->view.y - SIM_AROUND || w->level > scene->view.y + SCREEN_H + SIM_AROUND) return;
  /* What fell in or was taken away: the surface stays where it is. */
  if (play.time % (WATER_LOOK * 4) == 0) for (int k = 1; k < 4; k++) swap_row(w, w->level - k, TO_AIR);
  for (int k = 0; k < 3; k++) swap_row(w, w->level + k, TO_WATER);
}

/* ---- What moves the lake, and what the lake moves ---- */

#define LAKE_PACE 300                /* 1/256 rows in a tick */
#define LAKE_RUSH 560                /* when it goes all the way at once */
static int lake_was;                 /* the level it comes from */

void cistern_send(int level){
  lake_was = cistern_wants();
  saved.spare[3] = (saved.spare[3] & ~3) | level;
  sound_play(SFX_VALVE, 256, 256);
  game_save();
}

/* Is the lake at rest at one of these levels? */
static int lake_at(int levels){
  return lake && lake->level == lake->goal && (levels >> cistern_wants() & 1);
}

int cistern_pressed(void){ return cistern_works(WORKS_PIPE) && lake_at(1 << LAKE_HIGH); }

#define DEVICES 128
#define DEVICE_FLOOD 1
#define DEVICE_JAM 2
#define DEVICE_DRIP 3
#define DEVICE_GRATE 4
#define DEVICE_STORE 5
#define DEVICE_GLASS 6
#define DEVICE_GULLY 7
#define DEVICE_CURRENT 8
#define DEVICE_JET 9
#define DEVICE_SHIFT 10
#define DEVICE_FLOAT 11
#define DEVICE_SCRATCH 12
#define DEVICE_FALL 15
#define DEVICE_CASE 16
#define DEVICE_BUBBLES 17
#define DEVICE_FUEL 18
#define DEVICE_MENDS 19
#define DEVICE_SLAB 20
#define DEVICE_PEEP 21
#define DEVICE_LOOK 22
#define DEVICE_PLUG 13               /* more: HATCH_, value: number of a fight, or a signal */
#define HATCH_FIGHT 0
#define HATCH_SIGNAL 1
#define HATCH_BOSS 2
/* Something of the map that does its work in every tick. timer counts its ticks; what
 * state, value and more mean is up to its kind. */
struct Device {
  int kind;
  int thing;
  int x;                             /* cells: the middle of its foot, or the upper left corner of an area */
  int y;
  int value;
  int more;
  int w;
  int h;
  int state;
  int timer;
};
static struct Device* devices;       /* DEVICES */
static int device_count;

/* A new one of that kind for thing n of the map, with its place and its numbers. If
 * there is no room left, the last one is given up for it. */
static struct Device* device(int kind, struct Thing* t, int n){
  if (device_count >= DEVICES) return &devices[DEVICES - 1];
  struct Device* d = &devices[device_count++];
  d->kind = kind;
  d->thing = n;
  d->x = t->x;
  d->y = t->y;
  d->value = t->value;
  d->more = t->more;
  d->w = 0;
  d->h = 0;
  d->state = 0;
  d->timer = 0;
  return d;
}

/* ---- What has been done elsewhere is seen ---- */

/* The picture goes to what has changed. The gate or the hatches it is about wait with their movement until it is there. */
#define NEWS_LOOK 100                /* ticks it is looked at */
#define NEWS_INSIDE 30               /* cells from the edge of the picture */
#define NEWS_SETS_OUT 2              /* ticks after which it is on its way, if it goes there at all */
static int news;                     /* the picture is on its way */
static int news_x;                   /* cells */
static int news_y;
static int news_age;                 /* ticks since then */
static struct Device* news_gate;     /* the gate that waits, or NULL */
static int news_signal;              /* the signal of the hatches that do, or 0 */

/* Is that place to be seen now? */
static int in_view(int x, int y){ return game_near(x << 8, y << 8, -NEWS_INSIDE); }

/* There is something to see at that place. */
static void show_news(int x, int y){
  news = 1;
  news_x = x;
  news_y = y;
  news_age = 0;
  news_gate = NULL;
  news_signal = 0;
}

/* It moves when the picture is there, or at once if that does not go. */
static void tick_news(void){
  if (!news || (++news_age <= NEWS_SETS_OUT || play.held) && !in_view(news_x, news_y)) return;
  news = 0;
  news_gate = NULL;
  news_signal = 0;
}

/* The middle of all doors and hatches that wait for a signal: returns how many hatches those are, or -1 for nothing at
 * all. */
static int opens_for(int signal, int* x, int* y){
  int n = 0;
  int hatches = 0;
  *x = 0;
  *y = 0;
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    int hatch = thing_same(t->kind, "hatch") && t->more == signal;
    if (!hatch && (!thing_same(t->kind, "door") || t->value != signal)) continue;
    *x += hatch ? (t->x >> TILE_SHIFT << TILE_SHIFT) + t->value * TILE / 2 : t->x;
    *y += hatch ? (t->y >> TILE_SHIFT << TILE_SHIFT) + TILE / 2 : t->y - TILE / 2;
    n++;
    hatches += hatch;
  }
  if (!n) return -1;
  *x /= n;
  *y /= n;
  return hatches;
}

#define SIGNAL_RING 2
#define SIGNAL_SHAFT 3
#define SIGNAL_CHAPEL 4
#define SIGNAL_GLOBES 5
#define SIGNAL_CHIMNEY 6
#define SIGNAL_DRAIN 7
void cistern_opened(int signal){
  int x;
  int y;
  int hatches = opens_for(signal, &x, &y);
  if (hatches < 0) return;
  if (!hatches) thing_show_work(signal);
  else if (!in_view(x, y)) thing_show(x, y, NEWS_LOOK);
  show_news(x, y);
  if (hatches) news_signal = signal;
}

/* What the lake opens when it comes to rest at a level: 0, 1 and 2, and 3 for the lowest after the last wheel. */
#define LOOK_LAST 3
static int lake_came;                /* it has just come to rest, and it is to be seen what comes of that */
static void tick_looks(void){
  if (!lake_came) return;
  int n = cistern_works(WORKS_LAST) && cistern_wants() == LAKE_LOW ? LOOK_LAST : cistern_wants();
  int bit = n ? SEEN_MIDDLE + n - 1 : SEEN_PRESSURE;
  if (cistern_works(bit) || (!n && !cistern_pressed())){
    lake_came = 0;
    return;
  }
  for (int i = 0; i < device_count; i++){
    struct Device* d = &devices[i];
    if (d->kind != DEVICE_LOOK || d->value != n || (!in_view(d->x, d->y) && !thing_show(d->x, d->y, NEWS_LOOK))) continue;
    lake_came = 0;
    cistern_make(bit);
    if (!n) sound_sting(STING_FOUND);
    show_news(d->x, d->y);
    for (int k = 0; k < device_count; k++) if (devices[k].kind == DEVICE_FLOOD && num_abs(devices[k].x - d->x) < 3 * TILE && num_abs(devices[k].y - d->y) < 3 * TILE) news_gate = &devices[k];
    return;
  }
}

/* A slab of metal in a frame, sunk into the ground by some rows. */
#define FLOOD_W 12
static void put_slab(struct Device* d, int sunk){
  int metal = CELL(METAL, CELL_COL(land_cell(METAL, d->x, d->y - 8)));
  if (sunk > 0) scene_edit(EDIT_BOX, d->x - FLOOD_W / 2, d->y - d->h, FLOOD_W, sunk, 0);
  if (sunk < d->h) scene_edit(EDIT_BOX, d->x - FLOOD_W / 2, d->y - d->h + sunk, FLOOD_W, d->h - sunk, metal);
}

/* Bands and bolts on it, and the frame it runs in. */
static void draw_slab(struct Device* d){
  if (d->state >= d->h || !game_near(d->x << 8, (d->y - d->h / 2) << 8, 40)) return;
  int x = d->x << 8;
  skin_open();
  for (int y = d->y - d->h + d->state + 5; y < d->y - 3; y += 13){
    skin_layer = 1;
    skin_limb(x - 1250, y << 8, 480, x + 1250, y << 8, 480, SKIN_IRON);
    skin_layer = 2;
    for (int s = -1; s <= 1; s++) skin_ball(x + s * 1150, y << 8, 260, SKIN_BRASS);
  }
  skin_close(0);
}

/* It stays open while the lake moves between two levels that it is open for. */
static void tick_flood(struct Device* d){
  int open = (lake_at(d->value) || (lake && (d->value >> cistern_wants() & 1) && (d->value >> lake_was & 1))) && (!d->more || thing_signal(d->more));
  int goal = open ? d->h : 0;
  if (d->state == goal || d == news_gate) return;
  int near = game_near(d->x << 8, d->y << 8, 60);
  int was = d->state;
  /* Not while Wick stands in it. */
  if (!goal && num_abs((wick.x >> 8) - d->x) < 14 && num_abs((wick.y >> 8) - (d->y - d->h / 2)) < d->h / 2 + 6){
    hero_throw(&wick, wick.x < d->x << 8 ? -900 : 900, -200, 8);
    return;
  }
  d->state = num_toward(d->state, goal, near ? 1 + (goal == 0) * 3 : 400);
  put_slab(d, d->state);
  if (d->state == goal) draught_anew();
  if (!near) return;
  if (was == 0 || d->state == 0) sound_play(SFX_CLANG, 220, 150);
  if (was == 0) sound_play(SFX_GATE, 200, 260);
}

/* The logs in a sluice, one across the other: cells from the middle to both ends of each. */
#define JAM_LOGS 6
#define LOG_R 5                      /* cells */
#define JAM_HALF 24                  /* cells: half as high as the tunnel */
#define JAM_WIDE 13                  /* and half as long as they are */
static int log_x0[JAM_LOGS] = {-13, 12, -12, 13, -12, 12};
static int log_y0[JAM_LOGS] = {-21, -17, -7, -1, 9, 14};
static int log_x1[JAM_LOGS] = {11, -11, 13, -12, 12, -10};
static int log_y1[JAM_LOGS] = {-16, -7, -2, 8, 13, 21};

/* Is a cell, counted from the middle, part of one of them? */
static int in_logs(int x, int y){
  for (int i = 0; i < JAM_LOGS; i++){
    int dx = log_x1[i] - log_x0[i];
    int dy = log_y1[i] - log_y0[i];
    int along = num_clamp(((x - log_x0[i]) * dx + (y - log_y0[i]) * dy) * 64 / (dx * dx + dy * dy), 0, 64);
    int off_x = x - log_x0[i] - (dx * along + 32 >> 6);
    int off_y = y - log_y0[i] - (dy * along + 32 >> 6);
    if (off_x * off_x + off_y * off_y < LOG_R * LOG_R) return 1;
  }
  return 0;
}

/* While the world is being built. */
static void lay_logs(struct Device* d){
  for (int y = -JAM_HALF; y < JAM_HALF; y++) for (int x = -JAM_WIDE - LOG_R; x <= JAM_WIDE + LOG_R; x++)
    if (in_logs(x, y)) world_put(d->x + x, d->y + y, land_cell(WOOD, d->x + x, d->y + y));
}

/* The lake leans on them. They are soaked, so no fire stays on them; but when sodium has hit them, or a blast close to them
 * has torn out a piece, the water does the rest, and runs off to the middle level at once.
 *   more: the wood that was there at first */
#define JAM_BROKEN 9999              /* so much that what is there can only be the rest of it */
#define JAM_HOLDS 39                 /* as long as more than so many of forty parts are there */
static void tick_jam(struct Device* d){
  if (cistern_works(d->value)) return;
  draught_bar(d->x - 8, d->y - JAM_HALF, 16, JAM_HALF * 2);
  if (!game_near(d->x << 8, d->y << 8, 100)) return;
  if (d->state){
    if (d->timer % 9 == 0) spit_blast((d->x + num_spread(6)) << 8, (d->y - 16 + d->state) << 8, 20, 190, HUE_CARBON, 0);
    if (++d->state < 30) return;
    cistern_make(d->value);
    sound_sting(STING_FOUND);
    if (cistern_wants() == LAKE_HIGH) cistern_send(LAKE_MIDDLE);
    return;
  }
  if (d->timer % 10) return;
  int left = 0;
  int burns = 0;
  for (int y = d->y - JAM_HALF; y < d->y + JAM_HALF; y += 2) for (int x = -14; x <= 14; x += 4){
    int mat = CELL_MAT(world_at(d->x + x, y));
    burns += mat == BURNING;
    left += mat == WOOD || mat == BURNING;
  }
  if (burns) scene_edit(EDIT_SWAP, d->x - JAM_WIDE - LOG_R, d->y - JAM_HALF, (JAM_WIDE + LOG_R) * 2, JAM_HALF * 2, BURNING | WOOD << 6);
  d->more = num_max(d->more, left);
  if (left * 40 > d->more * JAM_HOLDS) return;
  d->state = 1;
  game_shake(1800);
  sound_play(SFX_CRUMBLE, 256, 150);
  sound_play(SFX_SPLASH, 256, 130);
}

/* Their round backs over the cells they are made of, dark with water; slime hangs from them, and now and then a bubble
 * comes out between two of them. */
static void draw_jam(struct Device* d){
  if (cistern_works(d->value) || d->state || !game_near(d->x << 8, d->y << 8, 30)) return;
  int x = d->x << 8;
  int y = d->y << 8;
  skin_open();
  for (int i = 0; i < JAM_LOGS; i++){
    int ex = x + (log_x1[i] << 8);
    int ey = y + (log_y1[i] << 8);
    int ax = x + (log_x0[i] << 8);
    int ay = y + (log_y0[i] << 8);
    int hang = (ax + ex >> 1) + (i * 3 - 7 << 8);
    skin_layer = i * 4;
    skin_limb(ax, ay, LOG_R * 270, ex, ey, LOG_R * 250, SKIN_WOOD);
    skin_layer++;
    skin_ball(ex, ey, LOG_R * 180, SKIN_BONE);
    skin_ball(ax, ay, LOG_R * 190, SKIN_BONE);
    skin_layer++;
    skin_limb(ex, ey, 260, ex, ey, 260, SKIN_WOOD);
    skin_layer++;
    skin_limb(hang, ay + ey >> 1, 300, hang + (num_sin(play.time * 3 + i * 200) >> 3), (ay + ey >> 1) + 2300, 90, C_BLOCK + 1);
  }
  skin_tint = TONE(0, 4, 8) << 2;
  skin_close(0);
  if ((play.time + d->x) % 40 == 0) spark_add(SPARK_FLAKE, x + num_spread(2600), y + num_spread(5000), 0, -190, 60, skin_mix(170, 226, 232, 0), 1);
}

/* A drop falls from time to time. Where the lake has only just sunk past an edge it
 * pours from there for a while. */
static void tick_drip(struct Device* d){
  if (!game_near(d->x << 8, d->y << 8, 10)) return;
  int pours = lake && lake->level > d->y && lake->level < d->y + 220 && lake->speed > 0;
  if (!pours && num_random(150) >= num_max(d->value, 1)) return;
  if (pours && num_random(3)) return;
  spark_carry((d->x << 8) + num_spread(300), (d->y << 8) + 256, num_spread(20), pours ? 200 : 0, sim_fresh(WATER, num_random(1 << 30)));
}

/* They come in strings, and wobble. */
#define BUBBLE_RISES 190             /* 1/256 cells in a tick */
static void tick_bubbles(struct Device* d){
  if (d->timer % 5 || (d->timer + d->x) % 170 > 110 || !game_near(d->x << 8, (d->y - d->value * TILE / 2) << 8, d->value * TILE / 2 + 10)) return;
  int life = d->value * TILE * 256 / BUBBLE_RISES;
  spark_add(SPARK_FLAKE, (d->x << 8) + num_spread(1500), d->y << 8, num_sin(d->timer * 9) >> 7, -BUBBLE_RISES - num_random(60), life - num_random(life / 4), skin_mix(170, 226, 232, 0), 1 + (d->timer % 3 == 0));
}

/* What has burnt is put back, in pieces of one colour each. */
#define FUEL_PIECE 8                 /* cells */
static void put_fuel(struct Device* d){
  for (int y = 0; y < d->h; y += FUEL_PIECE) for (int x = 0; x < d->w; x += FUEL_PIECE)
    scene_edit(EDIT_BOX, d->x + x, d->y + y, FUEL_PIECE, FUEL_PIECE, land_cell(WOOD, d->x + x + 3, d->y + y + 3));
}

/* The plates of the bell that a stack of wood stands in are iron: green fire does not run
 * through them. It would light all of a copper one again and again as long as the wood
 * burns, and that is more than the machine can do in time. */
#define BELL_W 128                   /* cells: the wood stands at the left, one character inside */
#define BELL_H 80
static void line_bell(struct Device* d){
  for (int y = d->y - TILE; y < d->y - TILE + BELL_H; y++) for (int x = d->x - TILE; x < d->x - TILE + BELL_W; x++){
    int c = world_at(x, y);
    if (CELL_MAT(c) == METAL) world_put(x, y, CELL(HARDROCK, CELL_COL(c)));
  }
}

/* A fire in it feeds whoever sits near, as a candle does: under water as well, if it is
 * violet.
 *   state: how much of it burned when it was looked at last */
#define FUEL_FEELS 8                 /* ticks from look to look */
#define FUEL_WARMS 36                /* cells from its edge */
#define FUEL_FOOD 6                  /* 1/16 points of flame in a tick */
static void fuel_warms(struct Device* d){
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  if (play.died || x < d->x - FUEL_WARMS || x > d->x + d->w + FUEL_WARMS || y < d->y - FUEL_WARMS || y > d->y + d->h + FUEL_WARMS) return;
  if (d->timer % FUEL_FEELS == 0){
    d->state = 0;
    for (int j = 0; j < d->h; j += FUEL_PIECE) for (int i = 0; i < d->w; i += FUEL_PIECE){
      int fx = d->x + i + num_random(FUEL_PIECE);
      int fy = d->y + j + num_random(FUEL_PIECE);
      int c = world_at(fx, fy);
      if (CELL_MAT(c) != BURNING) continue;
      if (d->state++ % 5 == 0 && play.flame < game_most()) spark_add(SPARK_GLINT, fx << 8, fy << 8, (x - fx) * 14, (y - fy) * 14, 18, fire_tone(COL_HUE(CELL_COL(c)), 6), 1 + SPARK_ADD);
    }
  }
  if (!d->state) return;
  if (play.ember) flame_gain(12);
  else play.flame = num_min(play.flame + FUEL_FOOD, game_most());
}

/* Wood that is only there to burn is whole again as soon as nobody is near; boards
 * that stand in a way stay open for longer. */
#define FUEL_LOOKS 64                /* ticks */
#define FUEL_AWAY 40                 /* cells beyond the edge of the picture */
#define BOARDS_WIDE 16               /* cells: that narrow they are */
#define BOARDS_AWAY 480
static void tick_fuel(struct Device* d){
  fuel_warms(d);
  if (d->timer % FUEL_LOOKS || game_near(d->x << 8, d->y << 8, d->w <= BOARDS_WIDE ? BOARDS_AWAY : FUEL_AWAY)) return;
  int all = 0;
  int left = 0;
  for (int y = FUEL_PIECE / 2; y < d->h; y += FUEL_PIECE) for (int x = FUEL_PIECE / 2; x < d->w; x += FUEL_PIECE){
    all++;
    if (CELL_MAT(world_at(d->x + x, d->y + y)) == WOOD) left++;
  }
  if (left * 2 < all) put_fuel(d);
}

/* What was built is remembered cell by cell, and after a rest what has been broken of
 * it is put back, a part in each tick. That has to be quick: who lost to the Weir wakes
 * at its well and may be back in two seconds.
 *   value: where its cells begin in `whole`, state: how many have been looked at */
#define WHOLE_CELLS 20000
#define WHOLE_LOOKS 1200             /* cells in a tick */
/* What is too much for the scene of a tick (SCENE_EDITS) is lost without a word. So this
 * stops as soon as there are that many edits, whoever they are from, and leaves room
 * for the doors, the water and all others. */
#define WHOLE_EDITS (SCENE_EDITS - 140)
static unsigned short* whole;        /* WHOLE_CELLS */
static int whole_used;

/* Write down the cells of its area as they are now; what there is no room for is not
 * mended. */
static void remember(struct Device* d){
  int size = d->w * d->h;
  if (whole_used + size > WHOLE_CELLS) d->h = (WHOLE_CELLS - whole_used) / d->w;
  d->value = whole_used;
  for (int y = 0; y < d->h; y++) for (int x = 0; x < d->w; x++) whole[whole_used++] = world_at(d->x + x, d->y + y);
  d->state = d->w * d->h;
}

void cistern_mend(int left, int right){
  for (int i = 0; i < device_count; i++) if (devices[i].kind == DEVICE_MENDS && devices[i].x >= left && devices[i].x < right) devices[i].state = 0;
}

/* Wood goes on burning under water, in a bubble of its own smoke. Planks do not. */
#define DOUSED 8                     /* cells around them */
void cistern_douse(int row){
  for (int i = 0; i < device_count; i++){
    struct Device* d = &devices[i];
    if (d->kind != DEVICE_MENDS || d->y <= row || CELL_MAT(whole[d->value]) != WOOD) continue;
    scene_edit(EDIT_SWAP, d->x - DOUSED, d->y - DOUSED, d->w + DOUSED * 2, d->h + DOUSED * 2, BURNING | WOOD << COL_SHIFT);
    scene_edit(EDIT_SWAP, d->x - DOUSED, d->y - DOUSED, d->w + DOUSED * 2, d->h + DOUSED * 2, FLAME | WATER << COL_SHIFT);
  }
}

/* Look at the next part of its area, and put back whatever was firm there and is
 * something else now; neighbours that are alike in one go. Not on top of Wick. */
#define MEND_ROOM 12                 /* cells */
static void tick_mends(struct Device* d){
  int all = d->w * d->h;
  int looks = 0;
  if (d->state == all || (num_abs((wick.x >> 8) - d->x - d->w / 2) < d->w / 2 + MEND_ROOM && num_abs((wick.y >> 8) - d->y - d->h / 2) < d->h / 2 + MEND_ROOM)) return;
  while (d->state < all && looks < WHOLE_LOOKS && scene->edits < WHOLE_EDITS){
    unsigned short* cell = whole + d->value + d->state;
    int mat = CELL_MAT(cell[0]);
    int x = d->x + d->state % d->w;
    int y = d->y + d->state / d->w;
    int run = 1;
    if (IS_FIRM(mat) && CELL_MAT(world_at(x, y)) != mat){
      while (x + run < d->x + d->w && cell[run] == cell[0] && CELL_MAT(world_at(x + run, y)) != mat) run++;
      scene_edit(EDIT_BOX, x, y, run, 1, cell[0]);
    }
    d->state += run;
    looks += run;
  }
}

/* Bars that light and shots go through, but not Wick. */
#define GRATE_W 10
static void put_grate(struct Device* d, int up){
  int metal = CELL(METAL, CELL_COL(land_cell(METAL, d->x, d->y - 8)));
  scene_edit(EDIT_BOX, d->x - GRATE_W / 2, d->y - d->h, GRATE_W, d->h, 0);
  for (int i = 0; i < GRATE_W && up < d->h; i += 4) scene_edit(EDIT_BOX, d->x - GRATE_W / 2 + i, d->y - d->h, 2, d->h - up, metal);
  for (int j = 6; j < d->h - up; j += 15) scene_edit(EDIT_BOX, d->x - GRATE_W / 2, d->y - d->h + j, GRATE_W, 1, metal);
}

/* It goes up when its signal comes on for the first time, and is found open from then
 * on. */
static void tick_grate(struct Device* d){
  if (d->timer == 1 && !d->state) put_grate(d, game_done(d->thing) ? d->h : 0);
  if (d->state > 0 && d->state < d->h){
    d->state = num_min(d->state + 1, d->h);
    if (d->timer % 2 == 0 || d->state == d->h) put_grate(d, d->state);
    if (d->timer % 12 == 0) sound_play(SFX_CLANG, 90, 300);
  } else if (d->state == 0 && !game_done(d->thing) && thing_signal(d->value)){
    d->state = 1;
    game_do(d->thing);
    sound_play(SFX_GATE, 220, 300);
  }
}

/* A channel along a floor: what is poured out there does not stay. */
#define GULLY_EVERY 8                /* ticks */
static void tick_gully(struct Device* d){
  if ((d->timer + d->x) % GULLY_EVERY || !game_near((d->x + d->w / 2) << 8, d->y << 8, 60 + d->w / 2)) return;
  scene_edit(EDIT_SWAP, d->x, d->y, d->w, 4, TO_AIR);
}

/* The water in the pipe takes Wick along: h is the way, 0 right, 1 down, 2 left,
 * 3 up. */
#define CURRENT_PUSH 760             /* 1/256 cells in a tick */
static void tick_current(struct Device* d){
  if (!cistern_pressed()) return;
  int way = d->h;
  int dx = way == 0 ? 1 : way == 2 ? -1 : 0;
  int dy = way == 1 ? 1 : way == 3 ? -1 : 0;
  int w = d->value << TILE_SHIFT;
  int h = d->more << TILE_SHIFT;
  if (!game_near((d->x + w / 2) << 8, (d->y + h / 2) << 8, num_max(w, h) / 2)) return;
  for (int i = 0; i < 2; i++) spark_add(SPARK_GLINT, (d->x + num_random(w)) << 8, (d->y + num_random(h)) << 8, dx * 900, dy * 900, 14, skin_mix(110, 190, 210, 0), 1);
  int x = (wick.x >> 8) - d->x;
  int y = (wick.y >> 8) - d->y;
  if (x < 0 || y < 0 || x >= w || y >= h || play.held || play.died) return;
  if (wick.mode == HERO_HOLDS) hero_throw(&wick, dx * 300, dy * 300, 6);
  if (!grip_firm(wick.x + dx * 2600, wick.y + dy * 2600)){
    wick.x += dx * CURRENT_PUSH;
    wick.y += dy * CURRENT_PUSH;
  }
  if (d->timer % 40 == 0) sound_play(SFX_DASH, 120, 130);
}

/* A fountain: how high it is at the moment, 1/256 cells. Its crown throws drops of
 * real water, which fall back into the basin. */
static int jet_high(struct Device* d){
  return d->value * TILE * (228 + (num_sin(d->timer * 5 + d->x * 9) >> 8) + (num_sin(d->timer * 23 + d->x) >> 10));
}

/* While there is pressure it grows out of its mouth to its full height, and throws
 * drops from its crown. */
static void tick_jet(struct Device* d){
  if (!cistern_pressed()){
    d->state = 0;
    return;
  }
  /* It grows out of its mouth. */
  d->state = num_min(d->state + 3, 256);
  if (!game_near(d->x << 8, d->y << 8, 60)) return;
  int top = (d->y << 8) - (jet_high(d) >> 8) * d->state;
  if (d->timer % 3 == 0) spark_carry(d->x * 256 + num_spread(700), top, num_spread(260), -num_random(200), sim_fresh(WATER, num_random(1 << 30)));
  spark_add(SPARK_DUST, d->x * 256 + num_spread(900), top + num_spread(600), num_spread(240), -num_random(260), 34, skin_mix(190, 236, 236, 0), 1 + (d->timer & 1));
}

/* A column of water that thins out upwards, and two arcs that fall from its top. */
#define FALL_MOST 60                 /* ticks from the pipe to the basin */
#define JET_STEP 1100                /* 1/256 cells between two balls */
#define JET_ARC 11
static void draw_jet(struct Device* d){
  if (!d->state || !cistern_pressed() || !game_near(d->x << 8, (d->y - 80) << 8, 100)) return;
  int high = (jet_high(d) >> 8) * d->state;
  int x = d->x << 8;
  int y = d->y << 8;
  skin_open();
  for (int h = 0; h < high; h += JET_STEP){
    int sway = num_sin(h / 9 - d->timer * 50) >> 6;
    skin_ball(x + sway, y - h, 760 - (h >> 7), C_WATER);
  }
  skin_layer = 2;
  for (int h = d->timer * 420 % (JET_STEP * 3); h < high; h += JET_STEP * 3) skin_ball(x - (num_sin(h / 9 - d->timer * 50) >> 5), y - h, 330, C_FOAM);
  for (int s = -1; s <= 1; s += 2){
    for (int k = 0; k < JET_ARC; k++){
      int t = k * 6 + d->timer * 3 % 6;
      int fall = 13 * t * t;
      if (fall > high) break;
      skin_ball(x + s * t * (60 + (k & 1) * 26), y - high + fall - t * 30, 560 - k * 26, k & 1 ? C_FOAM : C_WATER);
    }
  }
  skin_close(0);
  fire_lamp(x, y - high * 2 / 5, 27, d->more & 7, 1500 + (num_sin(d->timer * 7) >> 4));
}

/* Whoever comes to the end of the pipe is shot out of it with the water. That
 * water is only drawn: what is matter stands still in the last of the pipe, or
 * thousands of cells of it would always be on their way down. */
#define FALL_THICK 15                /* cells between its strands, which fill the pipe */
#define FALL_STANDS 32               /* cells of the pipe, */
#define FALL_AGAIN 4                 /* and how often, ticks */
static void tick_fall(struct Device* d){
  if (!cistern_pressed()) return;
  if (play.time % FALL_AGAIN == 0 && !flame_bubble() && game_near(d->x << 8, d->y << 8, SIM_AROUND))
    scene_edit(EDIT_STILL, (d->x >> TILE_SHIFT << TILE_SHIFT) - FALL_STANDS, (d->y >> TILE_SHIFT) - 1 << TILE_SHIFT, FALL_STANDS, 3 * TILE, WATER);
  int dx = (wick.x >> 8) - d->x;
  if (d->timer < 30 || play.died || dx < -14 || dx > 6 || num_abs((wick.y >> 8) - d->y) > 26) return;
  d->timer = 0;
  sound_play(SFX_DASH, 230, 160);
  sound_play(SFX_SPLASH, 256, 200);
  splash_at(wick.x, wick.y, 30, 1300);
  hero_throw(&wick, d->value + 300, -330, 26);
}

/* Where the water of a fall is after t ticks. */
static void fall_at(struct Device* d, int t, int* x, int* y){
  *x = (d->x << 8) + d->value * t;
  *y = (d->y << 8) + 22 * t * t;
}

/* Three strands that leave the pipe one above the other, and are drawn out to one
 * as they fall; streaks of foam run down in them. */
#define FALL_STREAKS 26
static void draw_fall(struct Device* d){
  d->state = cistern_pressed() ? num_min(d->state + 1, FALL_MOST) : num_max(d->state - 2, 0);
  if (!d->state || !game_near(d->x << 8, (d->y + 80) << 8, 120)) return;
  int x;
  int y;
  skin_open();
  for (int i = -1; i <= 1; i++){
    int high = (d->y + i * FALL_THICK) << 8;
    skin_limb((d->x - 34 - i * i * 12 - i * 5) << 8, high, 150, (d->x - 4) << 8, high, 1950, C_WATER);
    gush(d->x << 8, high, d->value, 0, 2100, d->state, 0);
  }
  for (int i = 0; i < FALL_STREAKS; i++){
    int t = (i * 37 + play.time) % FALL_MOST;
    if (t + 3 > d->state) continue;
    int off = (i * 53 % 41 - 20) << 8;
    fall_at(d, t, &x, &y);
    int tx;
    int ty;
    fall_at(d, t + 3, &tx, &ty);
    if (grip_firm(tx, ty + off) || (t > 12 && wet_at(tx, ty + off))) continue;
    skin_layer = 3 + (i & 3);
    skin_limb(x, y + off, 200, tx, ty + off, 330, C_FOAM);
  }
  skin_close(0);
}

/* As long as the basin wants water, somebody is on duty: another pump man comes a while
 * after the last one is gone. */
#define SHIFT_LOOKS 9                /* half seconds */
static void tick_shift(struct Device* d){
  if (d->timer % 30 || play.died || cistern_works(WORKS_BASIN)) return;
  if (!game_near(d->x << 8, d->y << 8, 60)){
    d->state = 0;
    return;
  }
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (!b->kind || !thing_same(b->kind->name, "pump") || num_abs((b->x >> 8) - d->x) > 240 || num_abs((b->y >> 8) - d->y) > 120) continue;
    d->state = 0;
    return;
  }
  if (++d->state < SHIFT_LOOKS) return;
  d->state = 0;
  beast_spawn("pump", d->x << 8, d->y << 8);
  splash_at(d->x << 8, (d->y - 10) << 8, 40, 900);
  sound_play(SFX_SLURP, 230, 130);
}

/* Somebody has scratched the song of the valves into the wall: three rows, and in each the three valves, of which one is
 * turned. What has been sung of it glows. */
#define SCRATCH_STEP 13              /* cells from one to the next, */
#define SCRATCH_ROW 12               /* and from row to row */
#define SCRATCH_R 1000               /* how large each is drawn */
#define SCRATCH_PARTS 10
static void draw_scratch(struct Device* d){
  static int row_turns[3] = {0, 2, 0};
  if (!game_near(d->x << 8, d->y << 8, 40)) return;
  int sung = cistern_works(WORKS_SONG) ? 3 : valves_sung();
  skin_open();
  for (int row = 0; row < 3; row++) for (int i = 0; i < 3; i++){
    int x = d->x + (i - 1) * SCRATCH_STEP << 8;
    int y = d->y + (row - 1) * SCRATCH_ROW << 8;
    int turned = i == row_turns[row];
    int ink = !turned ? SKIN_STONE : row < sung ? SKIN_FIRE(HUE_SODIUM, 6) : SKIN_BONE;
    for (int k = 0; k < SCRATCH_PARTS; k++){
      int a = k * TURN / SCRATCH_PARTS;
      int b = (k + 1) * TURN / SCRATCH_PARTS;
      skin_limb(x + (num_cos(a) * (SCRATCH_R >> 4) >> 8), y + (num_sin(a) * (SCRATCH_R >> 4) >> 8), 120, x + (num_cos(b) * (SCRATCH_R >> 4) >> 8), y + (num_sin(b) * (SCRATCH_R >> 4) >> 8), 120, ink);
    }
    if (turned) skin_ball(x, y, 420, ink);
  }
  skin_close(0);
  if (sung) fire_lamp(d->x << 8, (d->y + (sung - 2) * SCRATCH_ROW) << 8, 14, HUE_SODIUM, 300);
}

/* A gem that keeps something. */
#define CASE_R 15                    /* cells */
#define CASE_WAITS 70                /* ticks from the signal until it bursts */
static void tick_case(struct Device* d){
  if (d->state >= CASE_WAITS || !thing_signal(d->value)) return;
  if (++d->state < CASE_WAITS){
    if (d->state % 14 == 0) sound_play(SFX_ICE, 120 + d->state, 420 - d->state * 2);
    return;
  }
  game_do(d->thing);
  scene_edit(EDIT_TURN, d->x, d->y, CASE_R + 1, CRYSTAL, AIR);
  sound_play(SFX_GLASS, 256, 160);
  sound_sting(STING_FOUND);
  for (int i = 0; i < 60; i++) spark_add(SPARK_SPARK, (d->x + num_spread(CASE_R)) << 8, (d->y + num_spread(CASE_R)) << 8, num_spread(700), num_spread(500) - 300, 40 + num_random(50), fire_tone(HUE_POTASSIUM, 4 + (i & 3)), 1 + i % 2);
}

/* ---- The basin in the baths ---- */

/* Every bucket that is emptied over it raises the water by a part, and with it the float; from its chain hangs the slab in
 * the doorway behind, which sinks as far as the float has risen. Its levels: 0 full, 1 empty. */
#define BASIN_BUCKETS 3
#define BASIN_PACE 200
static struct Water* basin;
static struct Water* ring;           /* the one that the ring of candles hangs in */
static struct Device* slab;

void cistern_poured(int x, int y){
  candles_wet(x << 8, y << 8);
  if (!basin || cistern_works(WORKS_BASIN) || x < basin->x[0] - 30 || x > basin->x[0] + basin->w[0] + 30 || num_abs(y - basin->rows[1]) > 180) return;
  int part = (basin->rows[1] - basin->rows[0] + BASIN_BUCKETS - 1) / BASIN_BUCKETS;
  water_go(basin, num_max(basin->goal - part, basin->rows[0]), BASIN_PACE);
}

/* When the water stands at the upper level, that is kept for good: the float holds the way open from then on. */
static void tick_basin(void){
  if (!basin || cistern_works(WORKS_BASIN) || basin->level > basin->rows[0]) return;
  cistern_make(WORKS_BASIN);
  sound_sting(STING_FOUND);
}

/* The slab goes with the water, a part of its height for a part of the basin's. Who climbs over it while it is half way
 * down has understood: then the rest runs in by itself. */
static void tick_slab(struct Device* d){
  if (!basin) return;
  int past = d->x - (wick.x >> 8);
  int goal = (basin->rows[1] - basin->level) * d->h / (basin->rows[1] - basin->rows[0]);
  if (d->state && past > FLOOD_W && past < 60 && num_abs((wick.y >> 8) - d->y) < d->h) water_go(basin, basin->rows[0], BASIN_PACE);
  if (d->state == goal) return;
  if (d->timer > 25 && game_near(d->x << 8, d->y << 8, 60)){
    sound_play(SFX_CLANG, 230, 150);
    d->timer = 0;
  }
  d->state = goal;
  put_slab(d, goal);
}

/* A ball of copper, and its chain over two wheels under the ceiling to the slab. */
#define FLOAT_R 2300
#define FLOAT_LINK 5                 /* cells */
static void draw_float(struct Device* d){
  if (!basin || !slab || !game_near((d->x + slab->x) << 7, d->y << 8, 160)) return;
  int bottom = basin->rows[1] - 9;
  int ball = num_min(basin->level - 3, bottom);
  int top = d->y + 6;
  int far = d->x - slab->x;
  int bob = basin->level < bottom ? num_sin(d->timer * 11) >> 4 : 0;
  int up = ball - top;
  int end = slab->y - slab->h + num_min(slab->state, slab->h - 6);
  int all = up + far + end - top;
  int x = d->x << 8;
  skin_open();
  for (int s = 8; s < all; s += FLOAT_LINK){
    int lx = s < up ? d->x : num_max(d->x - (s - up), d->x - far);
    int ly = s < up ? ball - s : num_max(top, top + s - up - far);
    skin_ball(lx << 8, (ly << 8) + (s < up ? bob : 0), s / FLOAT_LINK & 1 ? 300 : 420, SKIN_IRON);
  }
  skin_layer = 2;
  for (int i = 0; i < 2; i++){
    int wx = x - i * far * 256;
    skin_ball(wx, top << 8, 1500, SKIN_BRASS);
    skin_ball(wx, top << 8, 700, SKIN_IRON);
  }
  skin_ball(x - far * 256, end << 8, 700, SKIN_BRASS);
  skin_ball(x, (ball << 8) + bob, FLOAT_R, SKIN_BRASS);
  skin_limb(x - FLOAT_R, (ball << 8) + bob, 380, x + FLOAT_R, (ball << 8) + bob, 380, SKIN_LEATHER);
  skin_close(0);
  fire_lamp(x - 3000, (ball - 14) << 8, 12, HUE_SODIUM, 420);
  fire_lamp(x - far * 256 + 2000, end << 8, 12, HUE_SODIUM, 420);
}

/* ---- Fights in water ---- */

/* The fight behind bars in whose room a place (cells) is, or at most two
 * characters outside: its number in the map, or -1. */
static int fight_at(int x, int y){
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (thing_same(t->kind, "brawl") && x > t->x - 2 * TILE && x < t->x + (t->value + 2) * TILE && y > t->y - 2 * TILE && y < t->y + (t->more + 2) * TILE) return i;
  }
  return -1;
}

#define FIGHT_PACE 520               /* 1/256 rows in a tick */
/* A hall with a fight behind bars fills up when the fight begins, runs empty while a
 * sluice lever is pulled, and stands low for good when it is won. */
static void tick_fight_water(struct Water* w){
  if (w->fight < 0) return;
  int level = game_done(w->fight) ? 2 : thing_signal(SIGNAL_FIGHT) && !sluice_open(SLUICE_LOCK) ? 0 : 1;
  int row = w->rows[level];
  if (w->goal == row) return;
  water_go(w, row, FIGHT_PACE);
  if (game_near((w->x[0] + w->w[0] / 2) << 8, row << 8, 200)) sound_play(SFX_SPLASH, 230, 130);
}

/* A slab that lies flat: w cells wide, a character high. */
static void put_plug(struct Device* d, int open){
  int metal = CELL(METAL, CELL_COL(land_cell(METAL, d->x + 8, d->y + 8)));
  if (open > 0) scene_edit(EDIT_BOX, d->x + d->w - open, d->y, open, TILE, 0);
  if (open < d->w) scene_edit(EDIT_BOX, d->x, d->y, d->w - open, TILE, metal);
}

/* Should it be open? */
static int plug_opens(struct Device* d){
  if (d->more == HATCH_FIGHT) return d->value >= 0 && game_done(d->value);
  if (d->more == HATCH_BOSS) return !play.arena[2];
  if (!game_done(d->thing) && thing_signal(d->value)){
    game_do(d->thing);
    if (d->value == SIGNAL_CHIMNEY && !news) cistern_opened(SIGNAL_CHIMNEY);
  }
  return game_done(d->thing) && (d->state || d->value != news_signal);
}

#define LID_FALLS 6                  /* cells in a tick: before he can climb out again */
#define PLUG_LOOKS 32                /* ticks */
/* It slides open slowly and falls shut fast, and does either at once where nobody sees
 * it. */
static void tick_plug(struct Device* d){
  int goal = plug_opens(d) ? d->w : 0;
  if (d->state == goal){
    /* Whoever is shut out by it cannot go on. So look at it from time to time, in case
     * that it was moved in a tick with too many edits. */
    if (goal && d->timer % PLUG_LOOKS == 0 && CELL_MAT(world_at(d->x + 1, d->y + TILE / 2)) == METAL) put_plug(d, goal);
    return;
  }
  int near = game_near((d->x + d->w / 2) << 8, d->y << 8, 60);
  if ((d->state == 0 || d->state == d->w) && near) sound_play(SFX_GATE, 240, 170);
  d->state = num_toward(d->state, goal, !near ? 400 : goal ? 1 : LID_FALLS);
  put_plug(d, d->state);
  if (d->state == goal) draught_anew();
  if (d->state == 0 && near){
    sound_play(SFX_CLANG, 256, 130);
    game_shake(1100);
  }
}

/* What opens it: the sign of the lever that does, if there is one, or all that has to burn for that in small, or the eye of
 * the fight. */
static void draw_plug(struct Device* d){
  int x = d->x + d->w / 2;
  int y = d->y + TILE / 2;
  if (d->state || !game_near(x << 8, y << 8, 20)) return;
  if (d->more == HATCH_FIGHT) thing_lock(x << 8, y << 8, d->x);
  if (d->more != HATCH_SIGNAL) return;
  thing_plate(d->value, x, y);
  candles_plate(d->value, x << 8, y << 8);
}

/* What a door that waits for a signal says when it is not opened by something with a sign, or when that is behind it. Of
 * candles it shows how many burn (candles_plate): what follows from that is for him to find out. */
static char* cistern_shut(int signal){
  return signal == SIGNAL_RING || signal == SIGNAL_CHAPEL || signal == SIGNAL_DRAIN ? "Shut. It is counting." :
         signal == SIGNAL_SHAFT ? "Shut. It opens from the other side." :
         signal == SIGNAL_GLOBES ? "Shut. Two globes are carved on it, and both are asleep." :
         signal == SIGNAL_WORKS + WORKS_PIPE ? "Shut. Its wheel must be somewhere else." : NULL;
}

/* The same for a slab in a floor. */
static char* plug_wants(struct Device* d){
  if (d->more == HATCH_FIGHT) return "Shut, until one of you is out.";
  char* s = d->more == HATCH_SIGNAL ? cistern_shut(d->value) : NULL;
  return s ? s : "Shut. What opens it bears the same sign.";
}

/* ---- The sodium store ---- */

/* Taking the crystal makes the glass under the tank above it crack. The water
 * falls on the heap, and the floor is gone. */
#define STORE_WAITS 0
#define STORE_CRACKS 1
#define STORE_BURSTS 2
#define STORE_GONE 3
#define STORE_HALF 64                /* cells: half as wide as the glass */
#define STORE_GLASS 176              /* from the floor up to the glass */
#define STORE_BREAKS 110             /* ticks after the crystal has been taken */
#define STORE_BLASTS 7
#define STORE_PANES 16               /* pieces of 8 cells */

/* What is left of it afterwards, while the world is being built. */
static void empty_store(struct Device* d){
  for (int y = d->y - STORE_GLASS - 80; y < d->y + 48; y++){
    for (int x = d->x - STORE_HALF - 24; x < d->x + STORE_HALF + 24; x++){
      int mat = CELL_MAT(world_at(x, y));
      int hole = y >= d->y && num_abs(x - d->x) < 24;
      if (mat == WATER || mat == GLASS || mat == SODIUM || (hole && mat != AIR)) world_put(x, y, 0);
    }
  }
}

/* The accident, state by state: the crystal is taken, the glass cracks and breaks, the
 * heap goes off, and the hole in the floor is saved. */
static void tick_store(struct Device* d){
  if (d->state == STORE_GONE) return;
  /* No way leads through this floor. As soon as that is no longer said there is one, and it is looked for at once. */
  draught_bar(d->x - 24, d->y, 48, 32);
  if (play.held) return;
  if (d->state == STORE_WAITS){
    if (!(saved.salts >> HUE_SODIUM & 1) || !game_near(d->x << 8, d->y << 8, 0)) return;
    d->state = STORE_CRACKS;
    d->timer = 0;
    return;
  }
  int t = d->timer;
  int glass = d->y - STORE_GLASS;
  if (d->state == STORE_CRACKS){
    if (t == 10 || t == 48 || t == 80){
      sound_play(SFX_GLASS, 120 + t, 330 - t);
      sound_play(SFX_ICE, 200, 256);
      game_shake(300 + t * 8);
    }
    if (t > 10 && t % (t > 60 ? 2 : 7) == 0) spark_carry((d->x + num_spread(STORE_HALF)) << 8, (glass + 18) << 8, 0, 0, sim_fresh(WATER, num_random(1 << 30)));
    if (t < STORE_BREAKS) return;
    sound_play(SFX_GLASS, 256, 180);
    sound_play(SFX_SPLASH, 256, 150);
    game_shake(1500);
    d->state = STORE_BURSTS;
    d->timer = 0;
    return;
  }
  /* The glass falls piece by piece, from the middle outwards. */
  if (t % 3 == 0 && t / 3 < STORE_PANES){
    int n = t / 3;
    int x = d->x + (n & 1 ? n / 2 * 8 : -8 - n / 2 * 8);
    scene_edit(EDIT_BOX, x, glass, 8, 16, 0);
    for (int i = 0; i < 6; i++) spark_add(SPARK_SPARK, (x + num_random(8)) << 8, (glass + 8) << 8, num_spread(300), num_random(300), 40 + num_random(30), skin_mix(170, 220, 240, 0), 1 + i % 2);
  }
  /* First the heap answers by itself, then all of it at once. */
  if (t < 34) return;
  if (t % 11 == 0 && t / 11 - 3 < STORE_BLASTS){
    int n = t / 11 - 3;
    spit_blast((d->x + (n & 1 ? 9 : -9) * n) << 8, (d->y - 4 - n * 2) << 8, 17 + n * 2, 130, HUE_SODIUM, 40);
    game_flash(60 + n * 14);
    game_shake(1600 + n * 160);
    if (n == STORE_BLASTS - 1) flame_throw(d->x << 8, (d->y - 10) << 8, 900);
  }
  if (t < 34 + STORE_BLASTS * 11 + 8) return;
  scene_edit(EDIT_BOX, d->x - 24, d->y, 48, 32, 0);
  for (int i = 0; i < 40; i++) spark_carry((d->x + num_spread(26)) << 8, (d->y + num_random(24)) << 8, num_spread(400), -num_random(700), sim_fresh(RUBBLE, num_random(1 << 30)));
  sound_play(SFX_CRUMBLE, 256, 150);
  d->state = STORE_GONE;
  game_do(d->thing);
  game_save();
}

/* ---- Glasses ---- */

#define GLASS_TALL 70                /* cells: from that height on it is the one in the pump house, */
#define GLASS_WIDE 1250              /* so thick, 1/256 cells; */
#define GLASS_SLIM 640               /* and so thick are the others */
#define TREMBLES 80                  /* ticks */
static struct Device* pump_glass;    /* NULL if there is none */
static int trembles;                 /* ticks for which the water in all of them still does */

void glass_tremble(void){ trembles = TREMBLES; }

/* Where a row of the lake is in a glass, 1/256 cells. */
static int glass_row(struct Device* d, int row){
  int high = lake->rows[LAKE_HIGH];
  return (d->y << 8) + (row - high) * (d->value << 8) / num_max(lake->rows[LAKE_LOW] - high, 1);
}

int glass_mark(int level, int* x, int* y){
  if (!pump_glass || !lake) return 0;
  *x = pump_glass->x << 8;
  *y = glass_row(pump_glass, lake->rows[level]);
  return GLASS_WIDE;
}

/* Dark glass between two caps of brass, the column in it with foam on top, and a ring for every mark, with a lamp beside
 * it if it is lit. In the pump house the mark at which the lake stands is lit. */
static void draw_glass(struct Device* d){
  if (!lake || !game_near(d->x << 8, (d->y + d->value / 2) << 8, 70)) return;
  int tall = d->value >= GLASS_TALL;
  int r = tall ? GLASS_WIDE : GLASS_SLIM;
  int x = d->x << 8;
  int foot = (d->y + d->value << 8) + r;
  int top = num_min(glass_row(d, lake->level) + (trembles ? (num_sin(trembles * 90) >> 4) + trembles * 14 : 0), foot);
  int lit = tall ? lake_at(1) | lake_at(2) << 1 | lake_at(4) << 2 : d->more;
  skin_open();
  skin_limb(x, (d->y << 8) - r, r + 260, x, foot, r + 260, SKIN_COAL);
  skin_layer = 2;
  skin_limb(x, top + r - 200, r - 200, x, foot, r - 200, C_WATER);
  skin_limb(x - r + 500, top + 200, 200, x + r - 500, top + 200, 200, SKIN_FIRE(HUE_CRYOLITE, 6));
  skin_layer = 3;
  skin_limb(x - r / 2, (d->y << 8) - r, 130, x - r / 2, foot, 130, C_GLASS + 1);
  for (int s = 0; s < 2; s++){
    int cy = s ? foot + r / 2 : (d->y << 8) - r * 3 / 2;
    skin_limb(x - r, cy, r / 2, x + r, cy, r / 2, SKIN_BRASS);
  }
  for (int i = 0; i < 3; i++){
    int my = glass_row(d, lake->rows[i]);
    skin_limb(x - r - 300, my, 230, x + r + 300, my, 230, SKIN_BRASS);
    if (!(lit >> i & 1)) continue;
    skin_ball(x + r + 700, my, 520, SKIN_FIRE(HUE_COPPER, 6));
    fire_lamp(x + r + 700, my, 12, HUE_COPPER, 420);
  }
  skin_close(0);
  fire_lamp(x, num_min(top + 2000, foot), tall ? 22 : 12, HUE_CRYOLITE, tall ? 420 : 300);
}

/* ---- What is shut answers ---- */

/* What a flood gate says: which level it waits for is lit on the glass beside it. */
static char* flood_wants(struct Device* d){
  return d->more && !thing_signal(d->more) ? "Shut. It opens from the other side." : "Shut. The glass beside it knows when.";
}

/* The wall that a crack goes through, and whether it still stands. */
#define PEEP_AROUND 24               /* cells above and below it */
static int is_cracked(struct Device* d){ return IS_FIRM(CELL_MAT(world_at(d->x + d->w / 2, d->y - TILE / 2))); }

#define PEEP_SAYS "A crack, and air comes through it."

/* What something of this stratum says that Wick stands beside, or NULL if it has nothing to say. */
static char* told_by(struct Device* d){
  int kind = d->kind;
  return kind == DEVICE_GLASS ? d == pump_glass ? "The lake, in small. Somebody wiped this glass every morning." : "The lake, in small." :
         kind == DEVICE_FLOOD && !d->state ? flood_wants(d) :
         kind == DEVICE_SLAB && !d->state ? "It hangs on a chain, and the chain goes to the float." :
         kind == DEVICE_JAM && !d->state && !cistern_works(d->value) ? "Logs, too wet to burn. The lake leans on them." :
         kind == DEVICE_PLUG && !d->state ? plug_wants(d) :
         kind == DEVICE_GRATE && !d->state && !game_done(d->thing) ? "Bars, and no lever to them. Something behind them hums." :
         kind == DEVICE_CASE && !d->state ? "Something glows in the gem on her breast." :
         kind == DEVICE_PEEP && is_cracked(d) ? PEEP_SAYS : NULL;
}

/* Key E: the nearest of those answers. In the hall of the Weir nobody has time for that. */
#define ASK_NEAR 40                  /* cells from its edge */
static char* cistern_ask(void){
  char* best = NULL;
  int least = ASK_NEAR;
  if (thing_boss >= 0) return NULL;
  for (int i = 0; i < device_count; i++){
    struct Device* d = &devices[i];
    int k = d->kind;
    /* Some hang down from their place, others stand on it or lie beside it. */
    int left = k == DEVICE_PLUG || k == DEVICE_PEEP ? d->x : d->x - FLOOD_W / 2;
    int right = k == DEVICE_PLUG || k == DEVICE_PEEP ? d->x + d->w : d->x + FLOOD_W / 2;
    int top = k == DEVICE_FLOOD || k == DEVICE_SLAB || k == DEVICE_GRATE ? d->y - d->h : d->y;
    int bottom = k == DEVICE_GLASS ? d->y + d->value : d->y;
    int x = wick.x >> 8;
    int y = wick.y >> 8;
    int far = num_max(num_max(left - x, x - right), num_max(top - y, y - bottom));
    if (far >= least) continue;
    char* s = told_by(d);
    if (!s) continue;
    best = s;
    least = far;
  }
  return best;
}

/* Fire has hit metal or wood: does that belong to something that is shut? The wet logs only steam, and want sodium; dust
 * falls out of the crack that a sneeze could widen. In the hall of the Weir nobody has time for that. */
static int cistern_knock(int x, int y, int mat, int hue){
  if (thing_boss >= 0) return 0;
  for (int i = 0; i < device_count; i++){
    struct Device* d = &devices[i];
    if (d->kind == DEVICE_JAM && !d->state && mat == WOOD && num_abs(x - d->x) <= JAM_WIDE + LOG_R && num_abs(y - d->y) <= JAM_HALF){
      if (hue == HUE_SODIUM){
        d->more = JAM_BROKEN;
        return 0;
      }
      spark_burst(SPARK_DUST, x << 8, y << 8, 12, 260, 0, -260, 50, skin_mix(196, 214, 216, 0), 2);
      game_wants(HUE_SODIUM);
      return 1;
    }
    if (mat != METAL) continue;
    /* A bomb beside the cracked wall: that is asked for as if it were metal, see thing_knock. */
    if (d->kind == DEVICE_PEEP && x > d->x - TILE && x < d->x + d->w + TILE && num_abs(y - d->y) < PEEP_AROUND && is_cracked(d)){
      spark_burst(SPARK_DUST, (d->x + d->w / 2) << 8, (d->y + TILE / 4) << 8, 16, 420, 0, 60, 60, skin_mix(172, 160, 138, 0), 2);
      return 1;
    }
    if (d->kind == DEVICE_PLUG && !d->state && x >= d->x && x < d->x + d->w && y >= d->y && y < d->y + TILE) return 1;
    if (num_abs(x - d->x) > FLOOD_W / 2 || y < d->y - d->h || y >= d->y) continue;
    if (d->kind == DEVICE_SLAB || (d->kind == DEVICE_FLOOD && d->state == 0)) return 1;
  }
  return 0;
}

/* ---- The stratum ---- */

/* Where the ground below a thing is, and how high it is open above that. */
static void stand_in(struct Device* d, struct Thing* t){
  d->y = land_floor(t->x, num_max(t->y - 16, WORLD_RIM));
  while (d->h < 120 && !IS_FIRM(CELL_MAT(world_at(d->x, d->y - 1 - d->h)))) d->h++;
}

/* A cloud of what shines, thinner towards its edge. */
static void put_shimmer(struct Thing* t){
  int r = t->value;
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++){
    int far = num_length(x, y * 3 / 2);
    if (far >= r || num_random(100) * r >= t->more * (r - far)) continue;
    if (CELL_MAT(world_at(t->x + x, t->y + y)) == WATER) world_put(t->x + x, t->y + y, sim_fresh(GLOW, num_random(1 << 30)));
  }
}

/* Everything is known about the water: fill it in. */
#define WEIR_GONE 3                  /* the level of its hall when the Weir is no more */
static void fill_all(void){
  lake = water_named("lake");
  basin = water_named("basin");
  ring = water_named("ring");
  candles_find();
  for (int i = 0; i < water_count; i++){
    struct Water* w = &waters[i];
    w->fight = w == lake ? -1 : fight_at(w->x[0] + w->w[0] / 2, w->y[0] + w->h[0] / 2);
    int level = w == lake ? cistern_wants() : w == basin ? !cistern_works(WORKS_BASIN) : w == ring ? candles_burn(SIGNAL_RING) : w->fight >= 0 ? 1 + game_done(w->fight) : 0;
    if (thing_same(w->name, "weir") && (saved.lamps[play.stratum] & LIT_BOSS)) level = WEIR_GONE;
    w->level = w->rows[level];
    w->goal = w->level;
    fill_water(w);
  }
  lake_was = cistern_wants();
}

/* Build a thing that only this map has: what they are is said at the top of this file.
 * Returns 0 for one that is not known here. */
static int cistern_thing(struct Thing* t, int n){
  char* k = t->kind;
  struct Device* d;
  if (thing_same(k, "water")) water_part(water_of(t->word), t, 0);
  else if (thing_same(k, "dry")) water_part(water_of(t->word), t, 1);
  else if (thing_same(k, "level")) water_of(t->word)->rows[t->value & 3] = t->y;
  else if (thing_same(k, "fill")) fill_all();
  else if (thing_same(k, "flood") || thing_same(k, "slab")){
    d = device(thing_same(k, "slab") ? DEVICE_SLAB : DEVICE_FLOOD, t, n);
    stand_in(d, t);
    if (d->kind == DEVICE_SLAB) slab = d;
    for (int y = d->y - d->h; y < d->y; y++) for (int x = d->x - FLOOD_W / 2; x < d->x + FLOOD_W / 2; x++) world_put(x, y, land_cell(METAL, x, y));
  } else if (thing_same(k, "jam")){
    d = device(DEVICE_JAM, t, n);
    if (!cistern_works(d->value)) lay_logs(d);
  } else if (thing_same(k, "drip")) device(DEVICE_DRIP, t, n);
  else if (thing_same(k, "bubbles")) device(DEVICE_BUBBLES, t, n);
  else if (thing_same(k, "shimmer")) put_shimmer(t);
  else if (thing_same(k, "fuel")){
    d = device(DEVICE_FUEL, t, n);
    d->w = t->value << TILE_SHIFT;
    d->h = t->more << TILE_SHIFT;
    for (int y = d->y; y < d->y + d->h; y++) for (int x = d->x; x < d->x + d->w; x++) world_put(x, y, land_cell(WOOD, x, y));
    line_bell(d);
  }
  else if (thing_same(k, "mends")){
    d = device(DEVICE_MENDS, t, n);
    d->w = t->value << TILE_SHIFT;
    d->h = t->more << TILE_SHIFT;
    remember(d);
  }
  else if (thing_same(k, "glass")){
    d = device(DEVICE_GLASS, t, n);
    if (d->value >= GLASS_TALL) pump_glass = d;
  }
  else if (thing_same(k, "gully")){
    d = device(DEVICE_GULLY, t, n);
    d->w = t->value << TILE_SHIFT;
    d->y = (t->y >> TILE_SHIFT << TILE_SHIFT) + TILE - 4;
  } else if (thing_same(k, "current")){
    d = device(DEVICE_CURRENT, t, n);
    d->h = thing_same(t->word, "down") ? 1 : thing_same(t->word, "left") ? 2 : thing_same(t->word, "up") ? 3 : 0;
  } else if (thing_same(k, "jet")) device(DEVICE_JET, t, n);
  else if (thing_same(k, "fall")) device(DEVICE_FALL, t, n);
  else if (thing_same(k, "case")){
    d = device(DEVICE_CASE, t, n);
    if (game_done(n)) d->state = CASE_WAITS;
    else for (int y = -CASE_R; y <= CASE_R; y++) for (int x = -CASE_R; x <= CASE_R; x++){
      int far = x * x + y * y;
      if (far <= CASE_R * CASE_R && far > (CASE_R - 4) * (CASE_R - 4)) world_put(d->x + x, d->y + y, land_cell(CRYSTAL, d->x + x, d->y + y));
    }
  }
  else if (thing_same(k, "shift")) device(DEVICE_SHIFT, t, n);
  else if (thing_same(k, "float")) device(DEVICE_FLOAT, t, n);
  else if (thing_same(k, "scratch")) device(DEVICE_SCRATCH, t, n);
  else if (thing_same(k, "look")) device(DEVICE_LOOK, t, n);
  else if (thing_same(k, "peep")){
    d = device(DEVICE_PEEP, t, n);
    d->w = t->value << TILE_SHIFT;
    for (int x = d->x; x < d->x + d->w; x++) for (int i = 0; i < 3; i++) world_put(x, d->y + i + ((x >> 3) & 1), 0);
  }
  else if (thing_same(k, "plug") || thing_same(k, "hatch") || thing_same(k, "lid")){
    d = device(DEVICE_PLUG, t, n);
    d->x = t->x >> TILE_SHIFT << TILE_SHIFT;
    d->y = t->y >> TILE_SHIFT << TILE_SHIFT;
    d->w = t->value << TILE_SHIFT;
    d->value = t->more;
    d->more = thing_same(k, "hatch") ? HATCH_SIGNAL : thing_same(k, "lid") ? HATCH_BOSS : HATCH_FIGHT;
    if (d->more == HATCH_FIGHT) d->value = fight_at(d->x + d->w / 2, d->y + TILE / 2);
    if (d->more == HATCH_BOSS){
      d->state = d->w;
      return 1;
    }
    for (int y = d->y; y < d->y + TILE; y++) for (int x = d->x; x < d->x + d->w; x++) world_put(x, y, land_cell(METAL, x, y));
  }
  else if (thing_same(k, "grate")){
    d = device(DEVICE_GRATE, t, n);
    stand_in(d, t);
  } else if (thing_same(k, "store")){
    d = device(DEVICE_STORE, t, n);
    d->y = (t->y >> TILE_SHIFT) + 1 << TILE_SHIFT;
    if (game_done(n)){
      d->state = STORE_GONE;
      empty_store(d);
    }
  } else return 0;
  return 1;
}

/* The world is about to be built anew: nothing is left of the last one's waters and
 * devices, and the pictures of this look are found. */
static void cistern_dress_all(void){
  /* When the Weir is fought alone (rival.h, deep.h) all that comes before it has been done, or its door would be at the
   * bottom of the lake. */
  if (deep_boss) saved.spare[3] = WORKS_ALL << 4 | LAKE_LOW;
  water_count = 0;
  device_count = 0;
  whole_used = 0;
  lake = NULL;
  basin = NULL;
  ring = NULL;
  pump_glass = NULL;
  slab = NULL;
  news = NULL;
  news_gate = NULL;
  news_signal = 0;
  lake_came = 0;
  cistern_dress();
  cistern_weir_dress();
}

/* The level that the lake has to be at for what comes next, or -1 if any will do: the middle one for the baths, the faces
 * and the lock, the lowest for the crypt, the highest for the pipe. */
static int level_due(void){
  if (!cistern_works(WORKS_SLUICE) || cistern_works(WORKS_LAST)) return -1;
  if (!cistern_works(WORKS_LOCK)) return cistern_wants() == LAKE_HIGH ? LAKE_MIDDLE : -1;
  return cistern_works(WORKS_PIPE) ? LAKE_HIGH : LAKE_LOW;
}

/* The words for somebody who has been at a riddle for long, as far as they are of use now. */
static void tick_hints(void){
  int nova = saved.forms >> FORM_NOVA & 1;
  cistern_hints[3] = nova ? "Eight candles, and four of them hang under water. A nova leaves air where it bursts." : NULL;
  cistern_hints[4] = cistern_works(WORKS_PIPE) && !cistern_pressed() ? "The pipe is open, but nothing presses on it. The lake stands too low." : NULL;
  cistern_hints[10] = nova ? "A candle burns where there is air. A nova makes some, for a moment." : NULL;
}

/* A tick of the stratum. The signals come first, since the devices go by them; and the
 * lake is sent where the saved game says, also after it has been loaded. */
static void cistern_tick(void){
  tick_hints();
  for (int i = 0; i < 12; i++) thing_send(SIGNAL_WORKS + i, cistern_works(i));
  int due = level_due();
  for (int i = 0; i < 3; i++){
    thing_send(SIGNAL_LEVEL + i, lake_at(1 << i));
    thing_send(SIGNAL_DUE + i, i == due && cistern_wants() != i);
  }
  if (lake){
    int row = lake->rows[cistern_wants()];
    if (lake->goal != row) water_go(lake, row, num_abs(cistern_wants() - lake_was) > 1 ? LAKE_RUSH : LAKE_PACE);
  }
  if (trembles) trembles--;
  tick_basin();
  if (ring && thing_signal(SIGNAL_RING)) water_go(ring, ring->rows[1], LAKE_PACE);
  cistern_devices_tick();
  cistern_weir_tick();
  int moves = lake && lake->level != lake->goal;
  for (int i = 0; i < water_count; i++){
    tick_fight_water(&waters[i]);
    tick_water(&waters[i]);
  }
  mend_waters();
  if (moves && lake->level == lake->goal) lake_came = 1;
  tick_looks();
  tick_news();
  for (int i = 0; i < device_count; i++){
    struct Device* d = &devices[i];
    d->timer++;
    if (d->kind == DEVICE_FLOOD) tick_flood(d);
    else if (d->kind == DEVICE_SLAB) tick_slab(d);
    else if (d->kind == DEVICE_JAM) tick_jam(d);
    else if (d->kind == DEVICE_DRIP) tick_drip(d);
    else if (d->kind == DEVICE_BUBBLES) tick_bubbles(d);
    else if (d->kind == DEVICE_GRATE) tick_grate(d);
    else if (d->kind == DEVICE_STORE) tick_store(d);
    else if (d->kind == DEVICE_GULLY) tick_gully(d);
    else if (d->kind == DEVICE_CURRENT) tick_current(d);
    else if (d->kind == DEVICE_JET) tick_jet(d);
    else if (d->kind == DEVICE_FALL) tick_fall(d);
    else if (d->kind == DEVICE_SHIFT) tick_shift(d);
    else if (d->kind == DEVICE_PLUG) tick_plug(d);
    else if (d->kind == DEVICE_CASE) tick_case(d);
    else if (d->kind == DEVICE_MENDS) tick_mends(d);
    else if (d->kind == DEVICE_FUEL) tick_fuel(d);
  }
}

/* The devices that are more than cells: pointers, the float, fountains, the fall, and
 * the light on bars that go up. */
static void cistern_draw(void){
  cistern_weir_draw();
  for (int i = 0; i < device_count; i++){
    struct Device* d = &devices[i];
    if (d->kind == DEVICE_GLASS) draw_glass(d);
    else if (d->kind == DEVICE_JAM) draw_jam(d);
    else if (d->kind == DEVICE_FLOOD || d->kind == DEVICE_SLAB) draw_slab(d);
    else if (d->kind == DEVICE_PLUG) draw_plug(d);
    else if (d->kind == DEVICE_FLOAT) draw_float(d);
    else if (d->kind == DEVICE_GRATE && d->state > 0 && d->state < d->h) fire_lamp(d->x << 8, (d->y - d->h / 2) << 8, 18, HUE_SODIUM, 600);
    else if (d->kind == DEVICE_JET) draw_jet(d);
    else if (d->kind == DEVICE_FALL) draw_fall(d);
    else if (d->kind == DEVICE_SCRATCH) draw_scratch(d);
  }
}

/* Nothing is half done after a rest. */
static void cistern_rest(void){
  cistern_devices_rest();
  for (int i = 0; i < device_count; i++){
    struct Device* d = &devices[i];
    if (d->kind == DEVICE_FUEL) put_fuel(d);
    if (d->kind == DEVICE_MENDS) d->state = 0;
  }
}

/* The tables are too large to be part of the program, whose instructions reach
 * its own words only within a megabyte. */
static void cistern_init(void){
  waters = (struct Water*)plat_shared_pages(WATERS * sizeof(struct Water));
  devices = (struct Device*)plat_shared_pages(DEVICES * sizeof(struct Device));
  whole = (unsigned short*)plat_shared_pages(WHOLE_CELLS * 2);
  cistern_beasts();
  cistern_devices();
  cistern_weir();
}

/* The Drowned Cistern, for strata.c. */
void stratum3(struct Stratum* s){
  s->boss_music = MUSIC_BOSS + 1;
  s->quiet_end = 1;
  s->init = cistern_init;
  s->dress = cistern_dress_all;
  s->tick = cistern_tick;
  s->draw = cistern_draw;
  s->thing = cistern_thing;
  s->rest = cistern_rest;
  s->knock = cistern_knock;
  s->shut = cistern_shut;
  s->ask = cistern_ask;
  s->plate = candles_plate;
  cistern_hints[5] = "Silt, up to the ceiling. A dash goes right through it.";
  cistern_hints[6] = "Two globes sleep in the pool. Green fire wakes them, and what the jellies are full of carries it.";
  s->hints = cistern_hints;
  s->hint_count = 16;
}
