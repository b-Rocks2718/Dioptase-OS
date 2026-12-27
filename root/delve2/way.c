/* Finding one's way: the net of places that mkregion has laid over all floors, 0.75 m apart,
 * and how far each of them is from the player.
 *
 * The distances are worked out in waves, a part in every tick, into one of two tables while
 * creatures walk by the other; so a hundred creatures cost no more than one. A second pair
 * of tables is for one way at a time from somewhere to somewhere else. */
#include "game.h"
#include "plat.h"
#include "chart.h"
#include "nightmare.h"

#define NODES_MAX 24000
#define PART 260                     /* nodes looked at in a tick */
#define FAR_MOST 120                 /* steps: farther than that nobody hunts */
#define UNKNOWN 32000

static short* far_of[2];             /* by node: steps to the player */
static short* queue;
static int reading;                  /* the table that is complete */
static int head;
static int tail;
static int from_node = -1;
static short* route_far;
static short* route_queue;
static short route[256];
static int route_length;
static int nodes;

/* A coarse net to find a node by its place: cells of 2 m, the first node of each and the
 * next in the same cell. */
#define CELL 512
#define CELLS_X 128
static short* cell_first;
static short* cell_next;

void ways_region(void){
  if (!far_of[0]){
    far_of[0] = (short*)plat_alloc(NODES_MAX * 2);
    far_of[1] = (short*)plat_alloc(NODES_MAX * 2);
    queue = (short*)plat_alloc(NODES_MAX * 2);
    route_far = (short*)plat_alloc(NODES_MAX * 2);
    route_queue = (short*)plat_alloc(NODES_MAX * 2);
    cell_first = (short*)plat_alloc(32768);
    cell_next = (short*)plat_alloc(NODES_MAX * 2);
  }
  nodes = fx_min(g_region.head->nnav, NODES_MAX);
  chart_region();
  for (int i = 0; i < 16384; ++i) cell_first[i] = -1;
  for (int i = 0; i < nodes; ++i){
    far_of[0][i] = UNKNOWN;
    far_of[1][i] = UNKNOWN;
    int c = ((g_region.nav[i].y + 32768) >> 9 & 127) * CELLS_X + ((g_region.nav[i].x + 32768) >> 9 & 127);
    cell_next[i] = cell_first[c];
    cell_first[c] = (short)i;
  }
  reading = 0;
  head = 0;
  tail = 0;
  from_node = -1;
}

int way_node(int x, int y, int z){
  int ux = x >> 8;
  int uy = y >> 8;
  int uz = z >> 8;
  int best = -1;
  int nearest = 700;
  int cx = (ux + 32768) >> 9;
  int cy = (uy + 32768) >> 9;
  for (int j = cy - 1; j <= cy + 1; ++j)
    for (int i = cx - 1; i <= cx + 1; ++i)
      for (int n = cell_first[(j & 127) * CELLS_X + (i & 127)]; n >= 0; n = cell_next[n]){
        struct Nav* v = &g_region.nav[n];
        int up = fx_abs(v->z - uz);
        int far = fx_near_hypot(v->x - ux, v->y - uy) + (up > 90 ? up * 3 : up / 2);
        if (far < nearest){
          nearest = far;
          best = n;
        }
      }
  return best;
}

/* Check the portals of a node already known to be in a doorway. */
static int shut(struct Nav* v){
  /* Which door it is nobody has written down: the portals of its zone tell. */
  struct Zone* z = &g_region.zones[v->zone];
  for (int i = 0; i < z->nportal; ++i){
    struct Portal* p = &g_region.portals[z->portal + i];
    if (p->door < 0 || !g_shut[p->door]) continue;
    if (v->x > p->lo[0] - 200 && v->x < p->hi[0] + 200 && v->y > p->lo[1] - 200 && v->y < p->hi[1] + 200 && v->z > p->lo[2] - 200 && v->z < p->hi[2] + 200) return 1;
  }
  return 0;
}

/* Process one fixed portion of the wave. Only a completed table is
 * published to creatures, even when a door changes during the search. */
void ways_tick(void){
  short* far = far_of[1 - reading];
  if (nodes == 0) return;
  if (head == tail){
    /* The wave has run out: use it, and begin the next one where the player is now. */
    if (from_node >= 0) reading = 1 - reading;
    far = far_of[1 - reading];
    /* Who walks on the ceiling is looked for on the floor under them. */
    int under = pl.over ? clip_floor(pl.m.x, pl.m.y, player_low(), 2600) : pl.m.z;
    from_node = way_node(pl.m.x, pl.m.y, under == CLIP_NONE ? pl.m.z : under);
    /* Each allocation has NODES_MAX halfwords, an even capacity. The
     * extra halfword for an odd region is outside the active graph. */
    fill_words((unsigned*)far, (UNKNOWN << 16) | UNKNOWN, (nodes + 1) >> 1);
    head = 0;
    tail = 0;
    if (from_node < 0) return;
    far[from_node] = 0;
    queue[tail++] = (short)from_node;
    return;
  }
  int read = head;
  int write = tail;
  for (int k = 0; k < PART && read < write; ++k){
    int n = queue[read++];
    struct Nav* v = &g_region.nav[n];
    int d = far[n] + 1;
    if (d <= CHART_STEPS && !g_harder) g_chart_here[n >> 3] |= (unsigned char)(1 << (n & 7));
    if (d > FAR_MOST) continue;
    /* The links go away from a place, and creatures come towards the player: what is only
     * to be fallen down would be climbed up. They take it as it is; most ways go both ways. */
    struct NavLink* l = &g_region.links[v->link];
    for (int left = v->nlink; left > 0; --left, ++l){
      int to = l->to;
      if (far[to] != UNKNOWN || l->how != LINK_WALK) continue;
      struct Nav* dest = &g_region.nav[to];
      if ((dest->flags & NAV_DOOR) && shut(dest)) continue;
      far[to] = (short)d;
      queue[write++] = (short)to;
    }
  }
  head = read;
  tail = write;
}

int way_to_player(int node, int* x, int* y, int* z){
  short* far = far_of[reading];
  int best = -1;
  int least = UNKNOWN;
  if (node < 0 || node >= nodes) return 0;
  least = far[node];
  if (least == 0){
    *x = pl.m.x;
    *y = pl.m.y;
    *z = pl.m.z;
    return 1;
  }
  struct Nav* v = &g_region.nav[node];
  for (int i = 0; i < v->nlink; ++i){
    struct NavLink* l = &g_region.links[v->link + i];
    if (l->how == LINK_LEAP) continue;
    if (far[l->to] < least){
      least = far[l->to];
      best = l->to;
    }
  }
  if (best < 0) return 0;
  *x = FROM_UNITS(g_region.nav[best].x);
  *y = FROM_UNITS(g_region.nav[best].y);
  *z = FROM_UNITS(g_region.nav[best].z);
  return 1;
}

/* Whether one can get from one node to the other in a step. */
static int linked(int from, int to){
  struct Nav* v = &g_region.nav[from];
  for (int i = 0; i < v->nlink; ++i) if (g_region.links[v->link + i].to == to) return 1;
  return 0;
}

/* Count the steps to the goal, from it backwards, as if every way could be gone both ways:
 * with drops 0 all but those that can be jumped only the other way. */
static void route_count(int from, int to, int drops){
  int first = 0;
  int last = 0;
  for (int i = 0; i < nodes; ++i) route_far[i] = UNKNOWN;
  route_far[to] = 0;
  route_queue[last++] = (short)to;
  while (first < last && route_far[from] == UNKNOWN){
    int n = route_queue[first++];
    struct Nav* v = &g_region.nav[n];
    for (int i = 0; i < v->nlink; ++i){
      int t = g_region.links[v->link + i].to;
      if (route_far[t] != UNKNOWN || (!drops && g_region.links[v->link + i].how != LINK_WALK && !linked(t, n))) continue;
      route_far[t] = (short)(route_far[n] + 1);
      route_queue[last++] = (short)t;
    }
  }
}

int way_find(int from, int to){
  if (from < 0 || to < 0 || from >= nodes || to >= nodes) return -1;
  route_count(from, to, 0);
  if (route_far[from] == UNKNOWN) route_count(from, to, 1);
  if (route_far[from] == UNKNOWN) return -1;
  int n = from;
  route_length = 0;
  while (n != to && route_length < 256){
    struct Nav* v = &g_region.nav[n];
    int best = -1;
    int nearest = 0;
    for (int i = 0; i < v->nlink; ++i){
      int t = g_region.links[v->link + i].to;
      if (route_far[t] >= route_far[n] || (best >= 0 && route_far[t] > route_far[best])) continue;
      /* Over open ground many ways take as many steps: the one that points to the goal. */
      int away = fx_near_hypot(g_region.nav[t].x - g_region.nav[to].x, g_region.nav[t].y - g_region.nav[to].y);
      if (best >= 0 && route_far[t] == route_far[best] && away >= nearest) continue;
      best = t;
      nearest = away;
    }
    if (best < 0){
      /* The way back is not there: go to whatever node points here. */
      break;
    }
    route[route_length++] = (short)best;
    n = best;
  }
  return route_length;
}

int way_step(int k, int* x, int* y, int* z){
  if (k < 1 || k > route_length) return 0;
  struct Nav* v = &g_region.nav[route[k - 1]];
  *x = FROM_UNITS(v->x);
  *y = FROM_UNITS(v->y);
  *z = FROM_UNITS(v->z);
  return 1;
}
