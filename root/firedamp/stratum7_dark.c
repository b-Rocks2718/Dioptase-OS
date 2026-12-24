/* The dark itself: pools of gloom that breathe, that give way where light falls
 * and come back where it does not; what still water shows; and what looks out of
 * the corners that no light reaches. See stratum7.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "sim.h"
#include "grip.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "flame.h"
#include "game.h"
#include "sound.h"
#include "thing.h"
#include "stratum7.h"

int dark_quiet;

/* ---- Pools ---- */

/* A pool is looked after in parts this many cells wide, a few of them every
 * tick: where a part is dark its surface is filled up to where the breath says,
 * where light falls on it some rows are taken away. What that leaves uneven the
 * gloom levels by itself, since it runs like a liquid. */
#define PART 16
#define PARTS 48                     /* in the widest pool */
#define PARTS_A_TICK 4
#define POOLS 32
struct Pool {
  int x;
  int y;                             /* the surface at its highest */
  int w;
  int h;
  int rise;                          /* how far it sinks with a breath */
  int low;                           /* and how far it has been pushed down for good */
  int sleeps;                        /* it is dry unless somebody feeds it */
  int fed;                           /* ticks for which somebody still does, */
  int full;                          /* and so many rows it is then to have */
  int parts;
  int next;                          /* the part whose turn it is */
  short top[PARTS];                  /* by parts: where its surface was found last */
};
static struct Pool* pools;           /* POOLS */
static int pool_count;
static struct Pool* flood;           /* the one of the last hall, or NULL */
static int day_pools;                /* how many have been emptied because it is day */

/* How high a pool still goes once so many colours are back. */
#define LEVELS 16
struct Level {
  int x;
  int y;
  int hues;
};
static struct Level levels[LEVELS];
static int level_count;
static int leveled;                  /* the number of colours all this was worked out for */

/* Light, as light_at gives it, from which on gloom gives way, and below which it
 * comes back. Deeper down it takes more light: LIGHT_DEPTH cells for one step. */
#define LIGHT_BANISHES 66
#define LIGHT_ALLOWS 54
#define LIGHT_DEPTH 2
#define LIGHT_FED 80                 /* so much more where somebody feeds the pool */

#define BREATH 460                   /* ticks for one breath */

int dark_breath(void){
  return num_sin(play.time * TURN / BREATH) >> 4;
}

void dark_tide(int rows){
  if (flood) flood->low = num_max(flood->h - rows, 0);
}

#define FED_FOR 20
void dark_feed(int x, int y, int rows){
  for (int i = 0; i < pool_count; i++){
    struct Pool* p = &pools[i];
    if (x < p->x || x >= p->x + p->w || y < p->y || y >= p->y + p->h) continue;
    p->fed = FED_FOR;
    p->full = num_min(rows, p->h);
  }
}

/* What is fed comes up a row at a time; what sleeps goes down again when nobody feeds
 * it any more. */
static void feed_pool(struct Pool* p){
  if (p->fed){
    p->fed--;
    if (play.time % 3 == 0) p->low = num_toward(p->low, p->h - p->full, 1);
  } else if (p->sleeps) p->low = num_toward(p->low, p->h, 1);
}

void dark_dry(int x, int y){
  for (int i = 0; i < pool_count; i++){
    struct Pool* p = &pools[i];
    if (x >= p->x && x < p->x + p->w && y >= p->y - 32 && y < p->y + p->h) p->low = p->h;
  }
}

int dark_day(void){
  dark_quiet = 1;
  if (day_pools >= pool_count) return 1;
  struct Pool* p = &pools[day_pools++];
  p->low = p->h;
  scene_edit(EDIT_SWAP, p->x, p->y - 32, p->w, p->h + 32, GLOOM | AIR << 6);
  return 0;
}

int dark_surface(int x, int y, int most){
  for (int i = 0; i < most; i += 2){
    int mat = CELL_MAT(world_at(x, y + i));
    if (mat == GLOOM) return y + i;
    if (mat >= LIQUID_END) return -1;
  }
  return -1;
}

/* The surface of one part: close to where it was the last time, or somewhere
 * else, or nowhere: then it is the pool's bottom. */
static int find_top(struct Pool* p, int k){
  int x = p->x + k * PART + PART / 2;
  int y = p->top[k];
  int bottom = p->y + p->h - 1;
  if (CELL_MAT(world_at(x, y)) == GLOOM){
    for (int i = 0; i < 24 && y > p->y && CELL_MAT(world_at(x, y - 1)) == GLOOM; i++) y--;
  } else {
    int i = 0;
    while (i < 40 && y < bottom && CELL_MAT(world_at(x, y)) != GLOOM){
      y++;
      i++;
    }
  }
  p->top[k] = y;
  return y;
}

/* Look after part k of a pool: its surface goes a few rows towards where the breath, the light and whoever feeds it
 * want it to be. */
static void tend_part(struct Pool* p, int k){
  int x = p->x + k * PART;
  int level = p->y + p->low + (p->rise * (256 - dark_breath()) >> 9);
  int at = find_top(p, k);
  int lit = light_at(x + PART / 2, at - 3);
  int more = p->fed ? LIGHT_FED : 0;
  int banishes = LIGHT_BANISHES + more + num_max(at - level, 0) / LIGHT_DEPTH;
  if (lit > banishes){
    /* It shrinks from the light, the faster the brighter it is. */
    int rows = 1 + (lit - banishes) / 5;
    scene_edit(EDIT_SWAP, x, at - 1, PART, rows + 1, GLOOM | AIR << 6);
    return;
  }
  if (at < level - 1){
    /* Not if there is more dark on top of it, which is another pool's. */
    if (CELL_MAT(world_at(x + PART / 2, p->y - 4)) != GLOOM) scene_edit(EDIT_SWAP, x, at - 2, PART, num_min(level - at, 4) + 2, GLOOM | AIR << 6);
  }
  else if (at > level && lit < LIGHT_ALLOWS + more){
    int rows = num_min(at - level, 3);
    scene_edit(EDIT_SWAP, x, at - rows, PART, rows, AIR | GLOOM << 6);
  }
}

/* Is any of it in the picture, or not more than so many cells outside? */
static int pool_near(struct Pool* p, int more){
  int x = scene->view.x;
  int y = scene->view.y;
  return p->x < x + SCREEN_W + more && p->x + p->w > x - more && p->y < y + SCREEN_H + more && p->y + p->h > y - more;
}

/* Every pool that is near has some of its parts looked after in each tick. */
static void tend_pools(void){
  for (int i = 0; i < pool_count; i++){
    struct Pool* p = &pools[i];
    feed_pool(p);
    if (!pool_near(p, 90)) continue;
    for (int n = 0; n < PARTS_A_TICK && n < p->parts; n++){
      /* Not one after the other, or the eye would see a wave run along. */
      p->next = (p->next + 5) % p->parts;
      tend_part(p, p->next);
    }
    if (p->parts % 5 == 0 && play.time % (p->parts / 5) == 0) p->next = (p->next + 1) % p->parts;
  }
}

/* Does this place belong to it? What stands a little above its surface does too. */
static int in_pool(struct Pool* p, int x, int y){
  return x >= p->x && x < p->x + p->w && y >= p->y - 32 && y < p->y + p->h;
}

/* The colours that are back push some of the pools down. */
static void set_levels(void){
  leveled = hues_back();
  for (int i = 0; i < pool_count; i++){
    struct Pool* p = &pools[i];
    int best = -1;
    for (int k = 0; k < level_count; k++){
      struct Level* l = &levels[k];
      if (l->hues > leveled || l->hues <= best || !in_pool(p, l->x, l->y)) continue;
      best = l->hues;
      p->low = num_max(l->y - p->y, 0);
    }
  }
}

/* Is the place in a pool that somebody feeds? There the dark holds out against more light. */
static int is_fed(int x, int y){
  for (int i = 0; i < pool_count; i++) if (pools[i].fed && in_pool(&pools[i], x, y)) return 1;
  return 0;
}

/* Gloom that lies about outside of any pool goes as well where it is bright: places all over the picture, in blocks of
 * four cells, are looked at in turn, and a small piece is taken away where it is found. */
#define BLOCKS_X 80
#define BLOCKS_Y 59
#define LOOKS 90                     /* blocks a tick */
static int looked;                   /* the last one */
static void thin_out(void){
  for (int i = 0; i < LOOKS; i++){
    looked = (looked + 1979) % (BLOCKS_X * BLOCKS_Y);
    int x = scene->view.x + (looked % BLOCKS_X) * 4 + 2;
    int y = scene->view.y + (looked / BLOCKS_X) * 4 + 2;
    if (CELL_MAT(world_at(x, y)) != GLOOM || light_at(x, y) <= LIGHT_BANISHES + 12) continue;
    if (light_at(x, y) > LIGHT_BANISHES + LIGHT_FED || !is_fed(x, y)) scene_edit(EDIT_TURN, x, y, 3, GLOOM, AIR);
  }
}

/* Deep in it there is nothing to hold on to: it washes him off the walls,
 * carries him up again, and takes more of his warmth the deeper he is. */
#define DEEP 24                      /* cells below the surface at which that begins */
#define DEEP_MOST 112
static void give_back(void){
  if (wick.wet < 5 || wick.in != GLOOM || play.died || play.held) return;
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int depth = 0;
  while (depth < DEEP_MOST && CELL_MAT(world_at(x, y - depth - 8)) == GLOOM) depth += 8;
  if (depth < DEEP) return;
  if (wick.mode == HERO_HOLDS && depth > DEEP + 8) hero_throw(&wick, wick.nx * 2, -420, 9);
  else if (wick.mode == HERO_SWIMS && wick.vy > -700) wick.vy -= num_min(depth, 60);
  flame_drain(depth >> 4);
}

/* His fire falls out of him down into it, and the bar beside the lantern flickers: he sees that he has to get out.
 * What else can be done about it he is only told when it has had most of a flame from him, once in a world. */
#define HINT_DARK 20
#define SOAKED 420                   /* ticks in it, all together */
static int soaked;                   /* so many until now: at SOAKED that is to be read, and one more when it is over */
static void tell(void){
  if (soaked < SOAKED && wick.wet >= 5 && wick.in == GLOOM && !play.ember && !play.died && ++soaked == SOAKED && !damp_warn(HINT_DARK)) soaked--;
  if (soaked == SOAKED && !play.drunk){
    soaked++;
    damp_past(HINT_DARK);
  }
}

/* Black on black nobody sees where a pool begins: near him its surface catches some of his light. */
#define EDGE_FAR 120                 /* cells to each side of him, */
#define EDGE_DEEP 90                 /* and up or down */
#define EDGE_STEP 2
#define EDGE_LOOKS 7                 /* cells: so far a surface is from where its part was found last, at most */
static void draw_edges(void){
  int wx = wick.x >> 8;
  int wy = wick.y >> 8;
  if (play.ember || play.died) return;
  for (int i = 0; i < pool_count; i++){
    struct Pool* p = &pools[i];
    if (!pool_near(p, 0) || p->low >= p->h) continue;
    int from = num_max(num_max(p->x, wx - EDGE_FAR), scene->view.x) | 1;
    int to = num_min(num_min(p->x + p->w, wx + EDGE_FAR), scene->view.x + SCREEN_W);
    for (int x = from; x < to; x += EDGE_STEP){
      int y = p->top[num_min((x - p->x) / PART, PARTS - 1)];
      int left = EDGE_LOOKS;
      if (num_abs(y - wy) > EDGE_DEEP) continue;
      if (CELL_MAT(world_at(x, y)) == GLOOM) while (left && CELL_MAT(world_at(x, y - 1)) == GLOOM){
        y--;
        left--;
      }
      else while (left && CELL_MAT(world_at(x, y)) != GLOOM){
        y++;
        left--;
      }
      if (!left) continue;
      int far = num_length(x - wx, y - wy);
      if (far < EDGE_FAR) dark_dot(x, y, shade_dimmed(fire_tone(saved.hue, 4), 24 + far * 72 / EDGE_FAR + (num_sin(play.time * 5 + x * 90) >> 9)));
    }
  }
}

/* Fingers of gloom feel their way up out of the pools where it is dark. */
static void draw_fingers(void){
  for (int i = 0; i < pool_count; i++){
    struct Pool* p = &pools[i];
    if (!pool_near(p, 0)) continue;
    for (int x = p->x + 9; x < p->x + p->w - 4; x += 23){
      int top = p->top[(x - p->x) / PART];
      if (!game_near(x << 8, top << 8, 12) || CELL_MAT(world_at(x, top + 3)) != GLOOM) continue;
      int long_ = (54 - light_at(x, top - 6)) / 6 + (num_sin(play.time * 7 + x * 90) >> 10);
      if (long_ < 2) continue;
      int fx = x << 8;
      int fy = (top + 2) << 8;
      int a = 768;
      skin_open();
      for (int k = 0; k <= long_; k++){
        skin_ball(fx, fy, 560 - k * 400 / (long_ + 1), k > long_ - 2 ? C_INK + 1 : C_INK);
        a += num_sin(play.time * 9 + x * 60 + k * 90) >> 7;
        fx += num_cos(a) >> 3;
        fy += num_sin(a) >> 3;
      }
      skin_close(0);
    }
  }
}

/* ---- What still water shows ---- */

/* Skin around the body of whoever has only his shape: 8 rows from the belly to
 * the back, with cold spots where his are warm. */
static unsigned char strips[64] = {
  46, 45, 41, 40, 40, 40, 43, 44,
  46, 45, 41, 241, 243, 40, 43, 44,
  47, 45, 41, 243, 246, 241, 43, 44,
  47, 45, 41, 241, 243, 40, 43, 44,
  46, 45, 41, 40, 40, 40, 241, 43,
  46, 45, 40, 40, 40, 241, 245, 241,
  46, 45, 41, 40, 40, 40, 241, 43,
  47, 45, 41, 40, 40, 40, 43, 44
};

void dark_dress(struct Hero* h){
  h->strips = strips;
  h->body = C_TWIN;
  h->fire = SKIN_FIRE(HUE_DAMP, 0);
}

void dark_look(struct Hero* h, int x, int y){
  int turn = num_turn(h->look, num_angle(num_clamp(x - h->x, -30000, 30000), num_clamp(y - h->y, -30000, 30000)));
  h->look = (h->look + num_clamp(turn / 3, -90, 90)) & (TURN - 1);
}

/* The salamander in the water: the same, upside down, but its fire is cold. */
static struct Hero image;

/* The surface of water below a place, or -1. */
static int water_below(int x, int y, int most){
  for (int i = 0; i < most; i++){
    int mat = CELL_MAT(world_at(x, y + i));
    if (mat == WATER) return y + i;
    if (mat >= GAS_END) return -1;
  }
  return -1;
}

#define SHOWS_BELOW 100              /* cells above the water at which it still shows him */

/* Him as the water below him shows him. */
static void draw_mirror(void){
  if (dark_quiet || play.died || wick.mode == HERO_SWIMS || wick.wet) return;
  int y = water_below(wick.x >> 8, wick.y >> 8, SHOWS_BELOW);
  if (y < 0) return;
  hero_mirror_down(&image, &wick, y << 8);
  dark_dress(&image);
  for (int i = 0; i < TRAIL; i++) image.trail_x[i] += num_sin(play.time * 13 + (image.trail_y[i] >> 2)) >> 5;
  hero_draw(&image);
  fire_lamp(image.x, image.y, 16, HUE_DAMP, 900);
}

void dark_dot(int x, int y, unsigned tone){ scene_speck(x << 8, y << 8, 1 + SPARK_ADD, tone); }

void dark_shine(int x, int y, int hue, int strong){
  int top = water_below(x >> 8, (y >> 8) + 4, 150);
  if (top < 0) return;
  for (int k = 0; k < 13; k++){
    int row = top + 2 + k * 4 + (num_sin(play.time * 5 + k * 210) >> 11);
    int sway = num_sin(play.time * 11 + k * 170 + x) * (k + 2) >> 13;
    if (CELL_MAT(world_at((x >> 8) + sway, row)) != WATER) return;
    unsigned tone = shade_dimmed(fire_tone(hue, 5), 26 + k * 5 - strong);
    dark_dot((x >> 8) + sway, row, tone);
    dark_dot((x >> 8) + sway + 1 + (k & 1), row, tone);
    if (k < 7) dark_dot((x >> 8) + sway - 1, row, tone);
  }
}

/* ---- What looks out of the dark ---- */

/* Pairs of eyes where no light falls. They look at him, and shut when it gets
 * bright. */
#define STARES 12
#define STARES_ALONE 6               /* so many come by themselves, the others are for dark_stare */
struct Stare {
  int life;                          /* ticks left, 0: a free place */
  int x;                             /* 1/256 cells: between the eyes */
  int y;
  int wide;                          /* 0 shut .. 256 */
  int size;
  int next;                          /* ticks until it blinks */
};
static struct Stare stares[STARES];

/* Two eyes open there, if there is air enough for them and no light. */
static void begin_stare(struct Stare* s, int x, int y){
  if (light_at(x, y) > 24 || CELL_MAT(world_at(x - 6, y)) >= GAS_END || CELL_MAT(world_at(x + 6, y)) >= GAS_END) return;
  s->life = 150 + num_random(400);
  s->x = x << 8;
  s->y = y << 8;
  s->wide = 0;
  s->size = 220 + num_random(200);
  s->next = 40 + num_random(120);
}

void dark_stare(int x, int y){
  for (int i = STARES_ALONE; i < STARES; i++){
    if (stares[i].life) continue;
    begin_stare(&stares[i], x >> 8, y >> 8);
    return;
  }
}

/* Now and then a pair opens somewhere in the picture, not too close to him. Those that are there blink, and shut
 * for good when light falls on them. */
static void tend_stares(void){
  for (int i = 0; i < STARES; i++){
    struct Stare* s = &stares[i];
    int lit = s->life ? light_at(s->x >> 8, s->y >> 8) : 0;
    if (!s->life){
      if (dark_quiet || i >= STARES_ALONE || num_random(50)) continue;
      int x = scene->view.x + 12 + num_random(SCREEN_W - 24);
      int y = scene->view.y + 20 + num_random(SCREEN_H - 40);
      int dx = x - (wick.x >> 8);
      int dy = y - (wick.y >> 8);
      if (dx * dx + dy * dy >= 90 * 90) begin_stare(s, x, y);
      continue;
    }
    s->life--;
    s->next--;
    s->y += num_sin(play.time * 6 + i * 300) >> 8;
    int open = s->life > 20 && s->next > 5 && !dark_quiet;
    if (lit > 34) s->life = num_min(s->life, 12);
    if (s->next <= 0) s->next = 60 + num_random(200);
    s->wide = num_toward(s->wide, open ? 256 : 0, open ? 14 : 40);
  }
}

/* They look his way: what is brightest in each is moved towards him. */
static void draw_stares(void){
  for (int i = 0; i < STARES; i++){
    struct Stare* s = &stares[i];
    if (!s->life || s->wide < 30) continue;
    int apart = s->size * 2;
    int dx = num_clamp(wick.x - s->x >> 7, -130, 130);
    int dy = num_clamp(wick.y - s->y >> 7, -90, 90);
    int r = s->size * s->wide >> 8;
    skin_open();
    for (int k = -1; k <= 1; k += 2){
      skin_ball(s->x + k * apart, s->y, r, SKIN_FIRE(HUE_DAMP, 5));
      skin_layer = 2;
      skin_ball(s->x + k * apart + dx, s->y + dy, r * 5 / 8, SKIN_FIRE(HUE_DAMP, 7));
      skin_layer = 1;
    }
    skin_close(0);
  }
}

/* Glints in the far view, which move past more slowly than what is near: so
 * the black behind the holes in the wall is far away, not just black. */
#define GLINTS 26
static void draw_glints(void){
  int x0 = scene->view.x;
  int y0 = scene->view.y;
  for (int i = 0; i < GLINTS; i++){
    int depth = 3 + i % 3;                                 /* how much of his way they come along with him */
    int x = (i * 1733 + play.time * (1 + i % 2) / 40 - x0 / depth) % 380;
    int y = (i * 977 + (num_sin(play.time + i * 100) >> 9) - y0 / depth) % 280;
    if (x < 0) x += 380;
    if (y < 0) y += 280;
    if (x >= SCREEN_W || y >= SCREEN_H) continue;
    int at = (y0 + y << WORLD_SHIFT) + x0 + x;
    if (world_wall[at] || CELL_MAT(world_cells[at]) >= GAS_END) continue;
    int faint = 74 + (num_sin(play.time * (3 + i % 5) + i * 333) >> 7);
    if (faint > 90) continue;
    dark_dot(x0 + x, y0 + y, shade_dimmed(fire_tone(HUE_DAMP, 7), faint - 30));
  }
}

/* ---- All of it ---- */

void dark_begin(void){
  pool_count = 0;
  day_pools = 0;
  flood = NULL;
  level_count = 0;
  leveled = -1;
  looked = 0;
  soaked = 0;
  dark_quiet = 0;
  for (int i = 0; i < STARES; i++) stares[i].life = 0;
}

int dark_thing(struct Thing* t, int number){
  if (thing_same(t->kind, "pool")){
    if (!pools || pool_count >= POOLS) return 1;
    struct Pool* p = &pools[pool_count++];
    p->x = t->x & -8;
    p->y = t->y;
    p->w = t->value << TILE_SHIFT;
    p->h = t->more << TILE_SHIFT;
    p->rise = thing_same(t->word, "calm") ? 4 : thing_same(t->word, "wild") ? 30 : 12;
    p->low = 0;
    p->fed = 0;
    p->sleeps = thing_same(t->word, "sleeps");
    p->next = 0;
    p->parts = num_clamp(p->w / PART, 1, PARTS);
    for (int k = 0; k < PARTS; k++) p->top[k] = p->y;
    if (thing_same(t->word, "flood")) flood = p;
    if (p == flood || p->sleeps) p->low = p->h;
    return 1;
  }
  if (thing_same(t->kind, "level")){
    if (level_count >= LEVELS) return 1;
    struct Level* l = &levels[level_count++];
    l->x = t->x;
    l->y = t->y;
    l->hues = t->value;
    return 1;
  }
  return 0;
}

/* Fill them, as high as they go now. The map only has the space for them, so that
 * it can say what wall is behind. */
void dark_enter(void){
  set_levels();
  for (int i = 0; i < pool_count; i++){
    struct Pool* p = &pools[i];
    int level = p->y + p->low;
    int bottom = p->y + p->h;
    for (int k = 0; k < p->parts; k++) p->top[k] = num_min(level, bottom - 1);
    for (int y = level; y < bottom; y++){
      unsigned short* row = world_cells + (y << WORLD_SHIFT);
      for (int x = p->x; x < p->x + p->w; x++){
        if (row[x]) continue;
        if (y < level + 2) world_put(x, y, sim_fresh(GLOOM, num_random(65536)));
        else row[x] = sim_fresh(GLOOM, x * 7 + y * 13);
      }
    }
    if (level < bottom) world_sum(p->x, level, p->x + p->w - 1, bottom - 1);
  }
}

void dark_init(void){
  pools = (struct Pool*)plat_shared_pages(POOLS * sizeof(struct Pool));
  if (!pools) plat_log("firedamp: stratum 7: no memory for the pools of darkness\n", 0);
}

void dark_tick(void){
  if (hues_back() != leveled) set_levels();
  tend_pools();
  thin_out();
  give_back();
  tell();
  tend_stares();
}

void dark_draw(void){
  draw_glints();
  draw_edges();
  draw_fingers();
  draw_mirror();
  draw_stares();
}
