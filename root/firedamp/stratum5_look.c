/* What the Foundry looks like: which edges are firm, and where the metal runs, from the ladle down the well, from each lamp
 * that burns to the gate, and from the levers to the presses. The far view steps back behind all of that.
 * Main process; the wall and its light belong to it while a stratum is played. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "look.h"
#include "land.h"
#include "shade.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "sound.h"
#include "game.h"
#include "thing.h"
#include "stratum5.h"

/* No crust of the Damp grows here, and so its eight colours are free. */
#define POUR COL_WARD                /* seven shades of metal on its way: the bright ones run through them */
#define PAINT (COL_WARD + 7)         /* the yellow on all edges one can stand on; it glows a little, as such paint does */

#define POUR_STEP 4                  /* ticks until all of them are one shade further */
static char pour_shade[7] = {0, 1, 3, 6, 6, 4, 2};           /* of the seven of lava */

/* A way of the metal: the corners it goes around on the wall, "pipe x y n" on the map in their order, for n below LINES
 * from that lamp to the gate, for any other from a lever with that signal to what it works; if the signal has more than
 * one, "pipe x y n 1" and so on. There is metal in it from `cold` to `hot`, cells from its beginning. */
#define CORNERS 8
#define LINES 3
#define PIPES 8
struct Pipe {
  int signal;
  int branch;
  int corners;
  int x[CORNERS];                    /* cells */
  int y[CORNERS];
  int cells;
  int cold;
  int hot;
};
#define RUN_ENDS 99999               /* it is all the way there */
static struct Pipe pipes[PIPES];
static int pipe_count;

/* A fall of metal, "pour x y n" on the map: n characters down from there. */
#define FALLS 2
struct Fall {
  int x;                             /* cells */
  int y;
  int h;
};
static struct Fall falls[2];
static int fall_count;

/* The piece of the look whose painted pipes are used here for all others: where across, down and flange are in it. */
static unsigned short* fitting;
static int fitting_w;
#define PIPE_W 10
#define PIPE_ACROSS 48               /* a column of it, from row 1 on */
#define PIPE_DOWN 24                 /* a row of it, from column 10 on */
#define FLANGE_X 7
#define FLANGE_Y 28
#define FLANGE_W 15
#define FLANGE_H 13
#define FLANGE_EVERY 96              /* cells */

/* The light runs one shade further. */
static void pour_moves(int step){
  for (int i = 0; i < 7; i++) shade_tone[POUR + i] = shade_tone[COL_LAVA + pour_shade[(i + 7 - step % 7) % 7]];
  shade_retone(POUR, POUR + 7);
}

/* Furnaces, posts and gantries of the far view would hide the ledges in front of them: they have to be darker, and
 * more like each other. */
static unsigned calm(unsigned field, int part){
  return 240 + ((int)(field & 1023) - 256) * part / 16 & ~3;
}

void s5_look_dress(void){
  for (int i = 0; i < 256; i++){
    unsigned t = game_look->vista_tone[i];
    game_look->vista_tone[i] = TONE(calm(t >> 20, 10), calm(t >> 10, 7), calm(t, 7)) | (t & 0xC0000000);
  }
  for (int i = 0; i < 7; i++) world_gives[POUR + i] = BLOCK_SHINES(world_gives[COL_LAVA + i]);
  world_gives[PAINT] = 1 << 27 | 3 << 18 | 2 << 9;
  shade_tone[PAINT] = TONE_OPAQUE | TONE(384, 340, 196);
  shade_retone(PAINT, PAINT + 1);
  land->edge = PAINT;
  pour_moves(0);
}

/* Paint one pixel of the wall, and add what it shines to the light of its block. The simulation adds up a block anew as
 * soon as something moves in it, so that it does no lasting harm if both do it at once. */
static void stain(int x, int y, int colour){
  int at = (y << WORLD_SHIFT) + x;
  int block = (y >> BLOCK_SHIFT << BLOCKS_SHIFT) + (x >> BLOCK_SHIFT);
  int more = world_cells[at] == AIR ? BLOCK_SHINES(world_gives[colour]) - BLOCK_SHINES(world_gives[world_wall[at]]) : 0;
  world_wall[at] = colour;
  world_base[block] += more;
  world_blocks[block] += more;
}

/* Where a pipe is, k cells from its beginning, whether it runs across there, and how far it is to a flange: they are at
 * every corner, and at some places between them. Returns 0 beyond its end. */
static int spot(struct Pipe* p, int k, int* x, int* y, int* across, int* off){
  int i = 0;
  int l;
  int dx;
  int dy;
  while (1){
    if (i + 1 >= p->corners) return 0;
    dx = p->x[i + 1] - p->x[i];
    dy = p->y[i + 1] - p->y[i];
    l = num_abs(dx) + num_abs(dy);
    if (k < l) break;
    k -= l;
    i++;
  }
  *x = p->x[i] + num_clamp(dx, -k, k);
  *y = p->y[i] + num_clamp(dy, -k, k);
  *across = dx != 0;
  *off = num_min(k % FLANGE_EVERY, l - k);
  if (k >= FLANGE_EVERY) *off = num_min(*off, FLANGE_EVERY - k % FLANGE_EVERY);
  return 1;
}

/* A slice across a pipe, k cells from its beginning: as it is painted, or with metal in the middle. The flanges are painted
 * the first time and stay. Returns 0 beyond its end. */
static int slice(struct Pipe* p, int k, int first){
  int x;
  int y;
  int across;
  int off;
  if (!spot(p, k, &x, &y, &across, &off)) return 0;
  if (off < FLANGE_W / 2 && !first) return 1;
  int hot = k >= p->cold && k < p->hot;
  for (int c = 0; c < PIPE_W; c++){
    int colour = hot && c > 2 && c < 7 ? POUR + k / 3 % 7 : across ? fitting[(1 + c) * fitting_w + PIPE_ACROSS] : fitting[PIPE_DOWN * fitting_w + 10 + c];
    stain(across ? x : x + c - PIPE_W / 2, across ? y + c - PIPE_W / 2 : y, colour);
  }
  if (off == 0 && first)
    for (int j = 0; j < FLANGE_H; j++)
      for (int c = 0; c < FLANGE_W; c++){
        int colour = fitting[(FLANGE_Y + j) * fitting_w + FLANGE_X + c];
        if (colour != STAMP_LEAVE && colour != STAMP_HOLE) stain(x + c - FLANGE_W / 2, y + j - FLANGE_H / 2, colour);
      }
  return 1;
}

/* The pipe to which a corner on the map belongs; NULL if there is no room for another one. */
static struct Pipe* pipe_of(struct Thing* t){
  for (int i = 0; i < pipe_count; i++) if (pipes[i].signal == t->value && pipes[i].branch == t->more) return &pipes[i];
  if (pipe_count == PIPES) return NULL;
  struct Pipe* p = &pipes[pipe_count++];
  p->signal = t->value;
  p->branch = t->more;
  p->corners = 0;
  p->cold = 0;
  return p;
}

/* The metal between the levers of a signal and what they work: there is none in the first part / 256 of the way, seen from
 * the lever. A pull sends it off, and until the machine is wound up it comes back, to the lever last. */
void s5_look_lever(int signal, int part){
  for (int i = LINES; i < pipe_count; i++){
    struct Pipe* p = &pipes[i];
    int cold = p->cells * part / 256;
    int x;
    int y;
    int across;
    int off;
    if (p->signal != signal || p->cold == cold) continue;
    if (cold > p->cold && spot(p, num_min(cold, p->cells - 1), &x, &y, &across, &off))
      spark_fire(SPARK_SPARK, x * S5_CELL, y * S5_CELL, 5, 800, 0, -200, HUE_CARBON);
    while (p->cold != cold){
      int k = cold > p->cold ? p->cold++ : --p->cold;
      slice(p, k, 0);
    }
  }
}

/* Does the lamp of that line burn? */
static int lit(int n){ return saved.lamps[play.stratum] >> n & 1; }

/* Metal falls: a core that runs, and a rim that wavers. */
static void paint_fall(struct Fall* f){
  for (int j = 0; j < f->h; j++){
    int half = 5 + (num_sin(j * 23) >> 10 & 1) + num_min(j / 90, 2);
    int x = f->x + (num_sin(j * 7) >> 11);
    for (int i = -half; i <= half; i++) stain(x + i, f->y + j, POUR + (j / 5 + num_abs(i) * 2 / 3) % 7);
  }
}

void s5_look_enter(void){
  struct Stamp* s = look_stamp(game_look, "decor-g");
  if (!s) return;
  fitting = (unsigned short*)((char*)game_look + s->wall);
  fitting_w = s->w;
  fall_count = 0;
  pipe_count = LINES;
  for (int n = 0; n < LINES; n++){
    pipes[n].signal = n;
    pipes[n].branch = 0;
    pipes[n].corners = 0;
    pipes[n].cold = 0;
  }
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    struct Pipe* p = thing_same(t->kind, "pipe") ? pipe_of(t) : NULL;
    if (p && p->corners < CORNERS){
      p->x[p->corners] = t->x;
      p->y[p->corners++] = t->y;
    }
    if (thing_same(t->kind, "pour") && fall_count < FALLS){
      struct Fall* f = &falls[fall_count++];
      f->x = t->x;
      f->y = t->y;
      f->h = t->value << TILE_SHIFT;
      paint_fall(f);
    }
  }
  for (int n = 0; n < pipe_count; n++)
    for (int full = 0; full <= (n >= LINES || lit(n)); full++){
      struct Pipe* p = &pipes[n];
      p->hot = full * RUN_ENDS;
      for (p->cells = 0; slice(p, p->cells, !full); p->cells++);
    }
}

/* The metal sets out from a lamp that has just been lit, faster if it has a longer way, and the picture goes to the gate
 * to see it arrive; with the third it stays until the gate opens. */
#define RUN_SHIFT 7                  /* it takes about 128 ticks, */
#define RUN_SEEN 48                  /* and after so many the picture sets out as well. */
#define RUN_LOOK 100                 /* There it stays for so many ticks, */
#define RUN_OPENS 40                 /* and so many more */
static void run(int n){
  struct Pipe* p = &pipes[n];
  int fast = p->cells >> RUN_SHIFT;
  for (int k = 0; k < fast; k++){
    p->hot++;
    if (slice(p, p->hot - 1, 0)) continue;
    p->hot = RUN_ENDS;
    sound_play(SFX_SOCKET, 230, 256);
    return;
  }
  int last = p->corners - 1;
  if (p->hot == fast * RUN_SEEN) thing_show(p->x[last] - 60, p->y[last], RUN_LOOK + (play.lamps_left ? 0 : RUN_OPENS));
}

/* Whoever stands in a fall of metal is warm. Where it lands it throws sparks. */
#define FALL_FEEDS 6                 /* 1/16 points in a tick */
static void feel_fall(struct Fall* f){
  int x = wick.x >> S5_SHIFT;
  int y = wick.y >> S5_SHIFT;
  if (num_abs(x - f->x) < 9 && y > f->y && y < f->y + f->h && !play.died) play.flame = num_min(play.flame + FALL_FEEDS, num_max(game_most(), play.flame));
  if (play.time % 3 == 0 && game_near(f->x * S5_CELL, (f->y + f->h - 20) * S5_CELL, 20))
    spark_fire(SPARK_EMBER, f->x * S5_CELL, (f->y + f->h - 18) * S5_CELL, 2, 420, 0, -520, HUE_CARBON);
}

void s5_look_tick(void){
  if (play.time % POUR_STEP == 0) pour_moves(play.time / POUR_STEP);
  for (int n = 0; n < LINES; n++){
    if (lit(n) && pipes[n].hot < RUN_ENDS) run(n);
    thing_send(S5_LINE + n, pipes[n].hot >= RUN_ENDS);
  }
  for (int i = 0; i < fall_count; i++) feel_fall(&falls[i]);
}
