/* A way for Wick through a stratum; see path.h. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../num.h"
#include "../../world.h"
#include "path.h"

#define GRID 4                       /* cells to a step of the coarse map */
#define COARSE_W (WORLD_W / GRID)
#define BODY 3                       /* cells around the chest that have to be free */
#define NODES 60000
#define TRIES 14000                  /* places it goes on from, at most */
#define STROKE 8                     /* ticks */
#define GREED 3                      /* how much a cell nearer counts against a tick more, in halves */

/* All of a hero that decides how it moves on. */
#define PART offsetof(struct Hero, trail_at)

/* A state of Wick's in the search, and how he got there. */
struct Node {
  int parent;
  int ticks;                         /* since the beginning */
  int cost;                          /* ticks, and more for what is bad for a flame */
  int far;                           /* steps of the coarse map to the goal */
  struct Stroke stroke;
  char hero[offsetof(struct Hero, trail_at)];
};

int path_dash = 1;
int path_far;

/* -1, 0 or 1. */
static int sign(int a){ return (a > 0) - (a < 0); }

static struct Node* nodes;
static int node_count;
static int* far_map;                 /* steps to the goal, -1 where no way leads */
static int coarse_h;

/* ---- The coarse map ---- */

/* A fire opens a way through these, or scatters them. */
static int does_burn(int mat){
  if (mat >= LIQUID_END && mat < LOOSE_END) return 1;
  return mat == WOOD || mat == VINE || mat == MOSS || mat == WEB || mat == FUNGUS || mat == ROPE || mat == FUSE || mat == TALLOW || mat == BURNING || mat == COKE || mat == ICE;
}

/* What a step onto a place of the coarse map costs: 1 if it is free, more if
 * something has to burn or melt away first, 0 if nobody gets there. */
static int step_cost(int cx, int cy){
  int x = cx * GRID + GRID / 2;
  int y = cy * GRID + GRID / 2;
  int cost = 1;
  for (int j = -BODY; j <= BODY; j++)
    for (int i = -BODY; i <= BODY; i++){
      if (i * i + j * j > BODY * BODY + 1) continue;
      int mat = CELL_MAT(world_at(x + i, y + j));
      if (mat == LAVA || mat == ACID) cost = 120;           /* with a leap, perhaps */
      if (!IS_FIRM(mat)) continue;
      if (!does_burn(mat)) return 0;
      cost = num_max(cost, mat == ICE || mat == COKE ? 60 : mat < LOOSE_END ? 30 : 8);
    }
  return cost;
}

int path_blocked(int x, int y, int* dx, int* dy){
  int at = (y >> 8) / GRID * COARSE_W + (x >> 8) / GRID;
  /* Along the way for as far as a spit goes. */
  for (int i = 0; i < 16; i++){
    int near[4] = {at - 1, at + 1, at - COARSE_W, at + COARSE_W};
    int next = at;
    for (int k = 0; k < 4; k++) if (near[k] >= 0 && near[k] < COARSE_W * coarse_h && far_map[near[k]] >= 0 && (far_map[at] < 0 || far_map[near[k]] < far_map[at])) next = near[k];
    if (next == at) return 0;
    at = next;
    int cx = at % COARSE_W * GRID + GRID / 2;
    int cy = at / COARSE_W * GRID + GRID / 2;
    for (int j = -2; j <= 2; j += 2)
      for (int k = -2; k <= 2; k += 2){
        if (!does_burn(CELL_MAT(world_at(cx + k, cy + j)))) continue;
        int ox = cx - (x >> 8);
        int oy = cy - (y >> 8);
        *dx = num_abs(ox) * 2 >= num_abs(oy) ? sign(ox) : 0;
        *dy = num_abs(oy) * 2 >= num_abs(ox) ? sign(oy) : 0;
        return 1;
      }
  }
  return 0;
}

/* How far every square of the coarse map is from the goal, by the cheapest way: it
 * tells the search in which direction it pays to look. */
static void map_ways(int goal_x, int goal_y){
  int n = COARSE_W * coarse_h;
  int* queue = malloc((n + 1) * sizeof(int));
  char* waits = calloc(n, 1);
  unsigned char* cost = malloc(n);
  int in = 0;
  int out = 0;
  for (int i = 0; i < n; i++){
    cost[i] = step_cost(i % COARSE_W, i / COARSE_W);
    far_map[i] = -1;
  }
  /* The goal may stand in a corner: begin with all free places around it. */
  int gx = goal_x / GRID;
  int gy = goal_y / GRID;
  for (int r = 0; r < 6 && !in; r++)
    for (int j = -r; j <= r; j++)
      for (int i = -r; i <= r; i++){
        int at = (gy + j) * COARSE_W + gx + i;
        if (at < 0 || at >= n || !cost[at] || far_map[at] >= 0) continue;
        far_map[at] = r;
        waits[at] = 1;
        queue[in++] = at;
      }
  /* Whoever turns out to be nearer than was thought tells the neighbours again. */
  while (out != in){
    int at = queue[out];
    out = (out + 1) % (n + 1);
    waits[at] = 0;
    int near[4] = {at - 1, at + 1, at - COARSE_W, at + COARSE_W};
    for (int i = 0; i < 4; i++){
      int to = near[i];
      if (to < 0 || to >= n || !cost[to]) continue;
      int far = far_map[at] + cost[to];
      if (far_map[to] >= 0 && far_map[to] <= far) continue;
      far_map[to] = far;
      if (waits[to]) continue;
      waits[to] = 1;
      queue[in] = to;
      in = (in + 1) % (n + 1);
    }
  }
  if (getenv("FIREDAMP_COARSE")){
    /* A picture of it: grey what is free, red what burns, blue where a way leads. */
    FILE* f = fopen(getenv("FIREDAMP_COARSE"), "wb");
    if (f){
      fprintf(f, "P6 %d %d 255\n", COARSE_W, coarse_h);
      for (int i = 0; i < n; i++){
        fputc(cost[i] > 1 ? 200 : cost[i] ? 90 : 0, f);
        fputc(cost[i] ? 90 : 0, f);
        fputc(far_map[i] >= 0 ? 255 : 0, f);
      }
      fclose(f);
    }
  }
  free(queue);
  free(waits);
  free(cost);
}

/* Steps to the goal from a place, looking around a little if it is a tight one. */
static int far_from(int x, int y){
  int cx = (x >> 8) / GRID;
  int cy = (y >> 8) / GRID;
  int best = -1;
  for (int r = 0; r < 4 && best < 0; r++)
    for (int j = -r; j <= r; j++)
      for (int i = -r; i <= r; i++){
        if (cx + i < 0 || cy + j < 0 || cx + i >= COARSE_W || cy + j >= coarse_h) continue;
        int f = far_map[(cy + j) * COARSE_W + cx + i];
        if (f >= 0 && (best < 0 || f + r < best)) best = f + r;
      }
  return best;
}

/* ---- What has been seen ---- */

#define SEEN 262144
static unsigned* seen;

/* Has it been as good as here before, in the same way? Remembers it. */
static int been(struct Hero* h){
  unsigned k = (unsigned)(h->x >> 10) * 73856093u ^ (unsigned)(h->y >> 10) * 19349663u;
  unsigned how = h->mode;
  if (h->mode == HERO_HOLDS) how |= (h->nx > 128 ? 1 : h->nx < -128 ? 2 : 0) << 2 | (h->ny > 128 ? 1 : h->ny < -128 ? 2 : 0) << 4 | (h->run >> 8 & 7) << 6;
  else how |= ((h->vx >> 9) + 4 & 7) << 2 | ((h->vy >> 9) + 4 & 7) << 5 | (h->puffs_left > 0) << 8;
  how |= (h->dash_rest > 0) << 9 | (h->air_dash > 0) << 10;
  k ^= how * 83492791u;
  if (!k) k = 1;
  for (unsigned i = k & (SEEN - 1);; i = (i + 1) & (SEEN - 1)){
    if (seen[i] == k) return 1;
    if (!seen[i]){
      seen[i] = k;
      return 0;
    }
  }
}

/* ---- The open places, best first ---- */

static int* heap;
static int heap_count;

/* What is looked at first: a short way so far, and more than that a short way still to
 * go. */
static int rank(int n){ return nodes[n].cost * 2 + nodes[n].far * GRID * GREED; }

/* Put a node where its rank belongs. */
static void heap_in(int n){
  int at = heap_count++;
  while (at){
    int up = (at - 1) / 2;
    if (rank(heap[up]) <= rank(n)) break;
    heap[at] = heap[up];
    at = up;
  }
  heap[at] = n;
}

/* Take out the node with the lowest rank. */
static int heap_out(void){
  int first = heap[0];
  int n = heap[--heap_count];
  int at = 0;
  while (1){
    int down = at * 2 + 1;
    if (down >= heap_count) break;
    if (down + 1 < heap_count && rank(heap[down + 1]) < rank(heap[down])) down++;
    if (rank(heap[down]) >= rank(n)) break;
    heap[at] = heap[down];
    at = down;
  }
  heap[at] = n;
  return first;
}

/* ---- Trying keys ---- */

/* Thorns, or something that burns and eats. */
static int is_bad(struct Hero* h){
  if (h->wet && (h->in == LAVA || h->in == ACID)) return 1;
  for (int j = -5; j <= 5; j += 5) for (int i = -5; i <= 5; i += 5) if (CELL_MAT(world_at((h->x >> 8) + i, (h->y >> 8) + j)) == SPIKE) return 1;
  return 0;
}

static struct Hero body;             /* the one that tries */
static int bad_begin;                /* it stands beside something bad already */

/* Play a stroke from node n. Returns the number of a new node, or -1. */
static int attempt(int n, struct Stroke s, int goal_x, int goal_y, int near, int* there){
  struct Pad pad;
  struct Node* from = &nodes[n];
  memcpy(&body, from->hero, PART);
  body.trail_at = 0;
  body.trail_x[0] = body.x;
  body.trail_y[0] = body.y;
  body.blink = 99999;                /* it would ask for random numbers */
  int cost = from->cost;
  int t;
  for (t = 0; t < s.ticks; t++){
    pad.x = s.x;
    pad.y = s.y;
    pad.jump = s.leap && t == 0;
    pad.jump_held = s.leap | s.hold;
    pad.dash = s.dash && t == 0;
    pad.fire = 0;
    pad.brace = 0;
    pad.aims = 0;
    hero_tick(&body, &pad);
    cost += body.wet > 4 ? 7 : 1;
    if (is_bad(&body) && !(bad_begin && nodes[n].ticks < 24)) return -1;
    if (num_length((body.x >> 8) - goal_x, (body.y >> 8) - goal_y) <= near){
      *there = 1;
      t++;
      break;
    }
  }
  if (node_count >= NODES || (!*there && been(&body))) return -1;
  int far = *there ? 0 : far_from(body.x, body.y);
  if (far < 0) return -1;
  struct Node* to = &nodes[node_count];
  to->parent = n;
  to->ticks = from->ticks + t;
  to->cost = cost;
  to->far = far;
  to->stroke = s;
  to->stroke.ticks = t;
  to->stroke.at_x = body.x;
  to->stroke.at_y = body.y;
  memcpy(to->hero, &body, PART);
  return node_count++;
}

int path_plan(struct Hero* from, int x, int y, int near, struct Stroke* out, int most, int* count){
  if (!nodes){
    nodes = malloc(NODES * sizeof(struct Node));
    heap = malloc(NODES * sizeof(int));
    seen = malloc(SEEN * sizeof(int));
    far_map = malloc(COARSE_W * (WORLD_CELLS / WORLD_W / GRID) * sizeof(int));
  }
  coarse_h = world->height / GRID;
  *count = 0;
  map_ways(x, y);
  memset(seen, 0, SEEN * sizeof(int));
  node_count = 1;
  heap_count = 0;
  memset(&nodes[0], 0, sizeof nodes[0]);
  nodes[0].parent = -1;
  nodes[0].far = far_from(from->x, from->y);
  memcpy(nodes[0].hero, from, PART);
  if (nodes[0].far < 0) return PATH_NONE;
  bad_begin = is_bad(from);
  heap_in(0);
  int best = 0;
  int there = 0;
  for (int tries = 0; tries < TRIES && heap_count && !there; tries++){
    int n = heap_out();
    struct Hero* h = (struct Hero*)nodes[n].hero;          /* only its first part is there */
    int may_dash = !h->dash_rest && (h->mode == HERO_HOLDS || h->air_dash > 0) && !h->dash;
    int may_leap = h->mode != HERO_FLIES || h->puffs_left > 0;
    for (int d = 0; d < 9 && !there; d++){
      struct Stroke s;
      memset(&s, 0, sizeof s);
      s.x = d % 3 - 1;
      s.y = d / 3 - 1;
      s.ticks = STROKE;
      for (int how = 0; how < 4 && !there; how++){
        s.leap = how == 1;
        s.hold = how == 2;
        s.dash = how == 3;
        if (s.dash && (!may_dash || (!s.x && !s.y) || !path_dash)) continue;
        if (s.leap && !may_leap) continue;
        if (s.hold && h->mode != HERO_FLIES) continue;
        /* In the air up and down make no difference, but for a dash. */
        if (!s.dash && h->mode == HERO_FLIES && s.y) continue;
        int k = attempt(n, s, x, y, near, &there);
        if (k < 0) continue;
        if (there || nodes[k].far < nodes[best].far || (nodes[k].far == nodes[best].far && nodes[k].cost < nodes[best].cost)) best = k;
        if (!there) heap_in(k);
      }
    }
  }
  path_far = nodes[best].far;
  int n = 0;
  for (int k = best; nodes[k].parent >= 0; k = nodes[k].parent) n++;
  *count = num_min(n, most);
  for (int k = best; nodes[k].parent >= 0; k = nodes[k].parent) if (--n < most) out[n] = nodes[k].stroke;
  return there ? PATH_WHOLE : PATH_PART;
}
