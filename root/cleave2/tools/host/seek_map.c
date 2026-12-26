/* Where the player can go from here on their own feet; see seek.h.
 *
 * A place is a cell, or for those larger than normal a block of cells, that a
 * body of some size fits into who stands with a way up. The stone never
 * changes, so what it allows is worked out once for each size and way up; the
 * machines and boxes as they are now are laid over that every time. All of it
 * is only a guess: somebody who then walks there may find that it was wrong. */
#include "host.h"
#include "../../fx.h"
#include "../../level.h"
#include "../../render.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../../body.h"
#include "seek.h"

struct Drop map_drops[MAX_DROPS];
int map_ndrops;
int* map_reached;
int map_count;

static int nx, ny, nz, cells;
static char* air;

/* What stone allows in a place. */
#define FREE 1                       /* the body fits */
#define FLOOR 2                      /* stone below it */
#define PIT 4                        /* which is memory nobody mapped */
static unsigned char* stone[6][5];   /* [up][size + 2][place], made when needed */

/* What things change about it. */
#define BLOCKED 1
#define TOP 2                        /* a thing to stand on */
#define HOLE 4                       /* an end in the floor */
static unsigned char* over;          /* [place] */
static unsigned char* rise;          /* [place]: how far TOP is above its bottom, 1/64 of it */
static int* touched;                 /* places in which these are not 0 */
static int ntouched;

static int* came;                    /* [place]: from where */
static unsigned char* came_how;
static int* stamp;                   /* [place]: when it was reached */
static int tick_of_stamp;

/* For the player at hand: */
static int up;
static int size;
static int wide;                     /* cells across, */
static int tall;                     /* and high */
static unsigned char* ground;        /* stone[up][size + 2] */

static int widths[5] = {1, 1, 1, 2, 3};
static int heights[5] = {1, 1, 2, 4, 7};
static int leaps[5] = {2, 3, 5, 9, 13};          /* from the middle of a cell to that of another */

void map_begin(void){
  nx = slots[0].nx;
  ny = slots[0].ny;
  nz = slots[0].nz;
  cells = nx * ny * nz;
  air = calloc(cells, 1);
  over = calloc(cells, 1);
  rise = calloc(cells, 1);
  touched = calloc(cells, 4);
  came = calloc(cells, 4);
  came_how = calloc(cells, 1);
  stamp = calloc(cells, 4);
  map_reached = calloc(cells, 4);
  for (int i = 0; i < cells; i++){
    struct LevelBox* b = level_box(i % nx, i / nx % ny, i / nx / ny);
    air[i] = b && b->cls == CELL_AIR;
  }
}

int map_step(int place, int dir){
  int c[3] = {place % nx, place / nx % ny, place / nx / ny};
  int n[3] = {nx, ny, nz};
  int a = dir >> 1;
  c[a] += (dir & 1) ? -1 : 1;
  if (c[a] < 0 || c[a] >= n[a]) return -1;
  return (c[2] * ny + c[1]) * nx + c[0];
}

/* The cell so many steps on, or -1. */
static int go(int place, int dir, int steps){
  while (steps-- > 0 && place >= 0) place = map_step(place, dir);
  return place;
}

/* Whether all cells of a block of w x w are of a kind: it reaches from `place`
 * along the positive level axes. */
static int count_air(int place, int u, int w){
  int n = 0;
  for (int i = 0; i < w; i++) for (int k = 0; k < w; k++){
    int c = go(go(place, up_axes[u][0] * 2, i), up_axes[u][1] * 2, k);
    if (c >= 0 && air[c]) n++;
  }
  return n;
}

/* Work out what the stone allows. */
static unsigned char* survey(int u, int s){
  int w = widths[s+2];
  int h = heights[s+2];
  unsigned char* out = calloc(cells, 1);
  for (int i = 0; i < cells; i++){
    if (!air[i]) continue;
    int fits = 1;
    for (int k = 0; k < h && fits; k++){
      int c = go(i, u, k);
      fits = c >= 0 && count_air(c, u, w) == w * w;
    }
    if (fits) out[i] |= FREE;
    int below = map_step(i, u ^ 1);
    if (below < 0 || count_air(below, u, w) == w * w) continue;
    out[i] |= FLOOR;
    int at[3];
    map_middle(i, u, s, at);
    step_along(at, u, 64);
    for (int a = 0; a < 3; a++) at[a] >>= 16;
    struct LevelMat* m = level_wall(at[0], at[1], at[2], u ^ 1);
    if (m && m->kind == MATK_VOID) out[i] |= PIT;
  }
  stone[u][s+2] = out;
  return out;
}

/* What stone allows for a size and a way up; worked out when first asked for. */
static unsigned char* stone_for(int u, int s){ return stone[u][s+2] ? stone[u][s+2] : survey(u, s); }

void map_middle(int place, int u, int s, int* at){
  int c[3] = {place % nx, place / nx % ny, place / nx / ny};
  for (int a = 0; a < 3; a++) at[a] = (c[a] << 16) + widths[s+2] * 32768;
  at[u >> 1] = (c[u >> 1] + (u & 1)) << 16;
}

int map_place(int* at, int u, int s){
  int c[3];
  int n[3] = {nx, ny, nz};
  int w = widths[s+2];
  for (int a = 0; a < 3; a++){
    /* The feet may be a little inside of what they stand on. */
    if (a == u >> 1) c[a] = (at[a] + ((u & 1) ? -1300 : 1300)) >> 16;
    else c[a] = (at[a] - (w - 1) * 32768) >> 16;
    if (c[a] < 0 || c[a] >= n[a]) return -1;
  }
  return (c[2] * ny + c[1]) * nx + c[0];
}

/* Note something about a cell in all places whose body, or with `base` whose
 * lowest layer, has a part in it. */
static void cover(int cell, int what, int base, int high){
  int a = up_axes[up][0] * 2 + 1;
  int b = up_axes[up][1] * 2 + 1;
  for (int k = 0; k < (base ? 1 : tall); k++){
    int row = go(cell, up ^ 1, k);
    for (int i = 0; i < wide && row >= 0; i++, row = map_step(row, a)){
      int c = row;
      for (int j = 0; j < wide && c >= 0; j++, c = map_step(c, b)){
        if (!over[c]) touched[ntouched++] = c;
        over[c] |= what;
        if (what & TOP) rise[c] = fx_max(rise[c], high);
      }
    }
  }
}

/* A solid extent: it blocks the cells it fills, and its top is a floor. */
static void lay(int* lo, int* hi, int blocks){
  int u = up >> 1;
  int a = up_axes[up][0];
  int b = up_axes[up][1];
  int c[3];
  int a0 = (lo[a] + 32768 - 3000) >> 16;
  int a1 = (hi[a] - 32768 + 3000) >> 16;
  int b0 = (lo[b] + 32768 - 3000) >> 16;
  int b1 = (hi[b] - 32768 + 3000) >> 16;
  if (a1 < a0) a0 = a1 = (lo[a] + hi[a]) >> 17;
  if (b1 < b0) b0 = b1 = (lo[b] + hi[b]) >> 17;
  int top = (up & 1) ? lo[u] >> 16 : (hi[u] - 1) >> 16;
  int frac = (up & 1) ? ((top + 1) << 16) - lo[u] : hi[u] - (top << 16);
  int low = (up & 1) ? (hi[u] - 1) >> 16 : lo[u] >> 16;
  int s = (up & 1) ? -1 : 1;
  int n[3] = {nx, ny, nz};
  for (c[a] = a0; c[a] <= a1; c[a]++) for (c[b] = b0; c[b] <= b1; c[b]++){
    for (c[u] = low; (top - c[u]) * s >= 0; c[u] += s){
      int in = 1;
      for (int k = 0; k < 3; k++) if (c[k] < 0 || c[k] >= n[k]) in = 0;
      if (!in) continue;
      int cell = (c[2] * ny + c[1]) * nx + c[0];
      if (c[u] != top){
        if (blocks) cover(cell, BLOCKED, 0, 0);
      } else if (frac > 62000){
        if (blocks) cover(cell, BLOCKED, 0, 0);
        int on = map_step(cell, up);
        if (on >= 0) cover(on, TOP, 1, 0);
      } else cover(cell, TOP, 1, frac >> 10);
    }
  }
}

/* The things as they are now. */
static void lay_things(void){
  int holding = you[eyes].holding;
  for (int i = 0; i < ntouched; i++){
    over[touched[i]] = 0;
    rise[touched[i]] = 0;
  }
  ntouched = 0;
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (!t->solid || i == holding || t->type == ENT_NONE || t->type == ENT_PLATE) continue;
    if (t->type == ENT_DOOR && (t->on || t->phase > 40000)) continue;
    if (t->type == ENT_DOOR || t->type == ENT_FLUSH){
      /* However thin it is, nobody passes. */
      int lo[3];
      int hi[3];
      for (int a = 0; a < 3; a++){
        lo[a] = (t->lo[a] + 6000) & ~65535;
        hi[a] = ((t->hi[a] - 6000) | 65535) + 1;
      }
      lay(lo, hi, 1);
    } else lay(t->lo, t->hi, 1);
  }
  for (int i = 0; i < world->nbeams; i++){
    struct Beam* m = &world->beam[i];
    int lo[3];
    int hi[3];
    if (m->kind != ENT_BUS || m->flat != up) continue;
    for (int a = 0; a < 3; a++){
      lo[a] = fx_min(m->from[a], m->to[a]);
      hi[a] = fx_max(m->from[a], m->to[a]);
      if (a == up >> 1){ if (up & 1) hi[a] += 3277; else lo[a] -= 3277; }
      else if (a != m->dir >> 1){ lo[a] -= 32768; hi[a] += 32768; }
    }
    lay(lo, hi, 0);
  }
  for (int k = 0; k < nends; k++){
    struct Cleft* c = &cleft[k];
    int at[3];
    int most[3];
    if (c->dir != (up ^ 1) || !cleft_leads(k) || c->one_way || !cleft_lets(k, size)) continue;
    for (int a = 0; a < 3; a++){
      int half = a == c->dir >> 1 ? 0 : a == c->right >> 1 ? c->half_w : c->half_h;
      at[a] = c->pos[a] - half + 16384;
      most[a] = half ? c->pos[a] + half : at[a] + 1;
    }
    int from = up_axes[up][0];
    int to = up_axes[up][1];
    int first = at[to];
    at[up >> 1] = c->pos[up >> 1];
    for (; at[from] < most[from]; at[from] += 32768) for (at[to] = first; at[to] < most[to]; at[to] += 32768){
      int mid[3];
      int here = map_place(at, up, size);
      if (here < 0) continue;
      map_middle(here, up, size, mid);
      if (fx_abs(mid[from] - c->pos[from]) > (from == c->right >> 1 ? c->half_w : c->half_h)) continue;
      if (fx_abs(mid[to] - c->pos[to]) > (to == c->right >> 1 ? c->half_w : c->half_h)) continue;
      if (!over[here]) touched[ntouched++] = here;
      over[here] |= HOLE;
    }
  }
}

int map_free(int place){ return place >= 0 && (ground[place] & FREE) && !(over[place] & BLOCKED); }

int map_stands(int place){
  if (over[place] & HOLE) return 0;
  if (over[place] & TOP) return 1;
  return (ground[place] & PIT) ? 2 : (ground[place] & FLOOR) != 0;
}

/* How high the feet are in a place, 1/64 cells above the bottom of the region
 * as this way up sees it. */
static int height(int place){
  int c[3] = {place % nx, place / nx % ny, place / nx / ny};
  int n[3] = {nx, ny, nz};
  int a = up >> 1;
  return ((up & 1) ? n[a] - c[a] : c[a]) * 64 + rise[place];
}

/* Note that a place can be reached from another one, unless it is known already. */
static void reach(int place, int from, int how){
  if (place < 0 || stamp[place] == tick_of_stamp) return;
  stamp[place] = tick_of_stamp;
  came[place] = from;
  came_how[place] = how;
  map_reached[map_count++] = place;
}

/* The place one falls onto from an empty one, or -1; *high counts the cells,
 * *deadly tells of a pit. An end in the floor is an end of the fall, too. */
static int fall(int place, int* high, int* deadly){
  *high = 0;
  *deadly = 0;
  while (place >= 0 && map_free(place)){
    if (over[place] & HOLE) return place;
    int s = map_stands(place);
    if (s){
      *deadly = s == 2;
      return place;
    }
    place = map_step(place, up ^ 1);
    ++*high;
  }
  return -1;
}

int map_falls(int place, int u, int s){
  /* Only stone counts here: it is for others than the player at hand. */
  unsigned char* g = stone_for(u, s);
  while (place >= 0 && (g[place] & FREE)){
    if (g[place] & PIT) return -2;
    if (g[place] & FLOOR) return place;
    place = map_step(place, u ^ 1);
  }
  return -1;
}

/* Ways on from a place in one direction. */
static void spread(int from, int dir){
  int n = map_step(from, dir);
  int climb = size >= 0 ? (79 << size) : 79 >> -size;       /* 1.23 m */
  int step = size >= 0 ? (22 << size) : 22 >> -size;        /* 0.35 m */
  int here = height(from);
  if (n < 0) return;
  if (map_free(n)){
    int s = map_stands(n);
    if (s == 1){
      int more = height(n) - here;
      if (more <= step) reach(n, from, HOW_WALK);
      else if (more <= climb) reach(n, from, HOW_JUMP);
      return;
    }
    if (s == 2) return;
    int high;
    int deadly;
    int to = fall(n, &high, &deadly);
    if (to >= 0){
      if (map_ndrops < MAX_DROPS && (high > 1 || (over[to] & HOLE))){
        struct Drop* d = &map_drops[map_ndrops++];
        d->from = from;
        d->to = to;
        d->high = high;
        d->deadly = deadly;
      }
      if (!deadly && !(over[to] & HOLE)) reach(to, from, HOW_DROP);
    }
    /* Across what is missing. */
    int over_it = n;
    for (int k = 2; k <= leaps[size+2]; k++){
      over_it = map_step(over_it, dir);
      if (over_it < 0 || !map_free(over_it)) break;
      int on = over_it;
      for (int j = 0; j < 4 && on >= 0 && map_free(on); j++, on = map_step(on, up ^ 1)) if (map_stands(on)) break;
      if (on >= 0 && map_free(on) && map_stands(on) == 1 && height(on) - here <= 16){
        reach(on, from, HOW_LEAP);
        break;
      }
    }
    return;
  }
  /* Up onto it. */
  int over_me = from;
  for (int k = 1; k * 64 <= climb + rise[from]; k++){
    n = map_step(n, up);
    over_me = map_step(over_me, up);
    if (n < 0 || !map_free(over_me)) return;
    if (map_free(n) && map_stands(n) == 1 && height(n) - here <= climb){
      reach(n, from, HOW_JUMP);
      return;
    }
  }
}

void map_look(void){
  struct Player* p = &you[eyes];
  up = p->up;
  size = p->size;
  wide = widths[size+2];
  tall = heights[size+2];
  ground = stone_for(up, size);
  lay_things();
  map_count = 0;
  map_ndrops = 0;
  tick_of_stamp++;
  int start = map_place(p->pos, up, size);
  if (start < 0) return;
  reach(start, -1, HOW_WALK);
  int level[4] = {up_axes[up][0] * 2, up_axes[up][0] * 2 + 1, up_axes[up][1] * 2, up_axes[up][1] * 2 + 1};
  for (int i = 0; i < map_count; i++) for (int k = 0; k < 4; k++) spread(map_reached[i], level[k]);
}

int map_reaches(int place){ return place >= 0 && stamp[place] == tick_of_stamp; }

int map_way(int to, int* way, int* how, int max){
  int n = 0;
  if (!map_reaches(to)) return 0;
  for (int p = to; came[p] >= 0; p = came[p]) n++;
  if (n > max) return 0;
  int i = n;
  for (int p = to; came[p] >= 0; p = came[p]){
    way[--i] = p;
    how[i] = came_how[p];
  }
  return n;
}
