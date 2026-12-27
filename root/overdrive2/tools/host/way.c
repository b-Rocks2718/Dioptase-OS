/* The way to a place over all junctions (way.h).
 *
 * A state is an edge and the direction in which one drives on it. From the goal backwards every state gets
 * the metres that are left when one comes onto the edge that way; the links over its far end say which
 * states follow, and one can turn round. A few dozen edges: going over all of them until nothing changes is quick enough. */
#include "host.h"
#include "../../game.h"
#include "../../thing.h"
#include "way.h"

#define NO_WAY 0x3FFFFFFF
#define TURN -2                      /* instead of a link: turn round in the road */
#define TURN_COSTS 8000              /* metres one would rather drive than do that */
#define NEAR_END 320                 /* metres before a junction from which on the lane matters; on a road as
                                        wide as a lake, four more for each that lies between */

static int left_to_go[EDGES_MAX][2];
static int chosen[EDGES_MAX][2];     /* the link over its far end, or TURN */
static int goal_edge;
static int goal_along;               /* metres */

static int metres(int edge){ return edge_length(edge) >> 16; }

/* Whether a block is a container that a crane keeps lifting out of the way (things called lift0, lift1). */
static int lifted(struct Block* b){
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->edge == b->edge && fx_abs(t->along - b->along) < UNITS_PER_M && t->name >= 0 && !strncmp(region_name(t->name), "lift", 4)) return 1;
  }
  return 0;
}

/* Whether something solid that nothing of ours moves closes the whole width of an edge between two places. */
static int closed(int edge, int from, int to){
  struct Edge* e = &g_region.edges[edge];
  if (e->flags & EDGE_OLD && !(st.parts & PART_OLD_LAMPS)) return 1;
  int nblock = g_region.head->nblock;
  for (int i = 0; i < nblock; ++i){
    struct Block* b = &g_region.blocks[i];
    int at = b->along / UNITS_PER_M;
    if (b->edge != edge || at < from || at > to || b->low > UNITS_PER_M || lifted(b)) continue;
    if (b->kind == BLOCK_LIGHT || b->kind == BLOCK_BREAKS || (b->kind == BLOCK_MESH && st.parts & PART_SHUNT)) continue;
    if (b->thing >= 0 && st.thing[st.region * THINGS_MAX + b->thing] & 1) continue;
    /* What is left of the road beside it and beside its neighbours at the same place. */
    struct Spot s = {edge, FROM_UNITS(b->along), 0, 0, 0};
    struct Lie lie;
    road_lie(&lie, &s);
    int open = 0, at_cm = -(lie.left_side / 655), end = lie.right_side / 655;
    while (at_cm < end){
      int here = at_cm, next = end;
      for (int k = 0; k < nblock; ++k){
        struct Block* o = &g_region.blocks[k];
        if (o->edge != edge || fx_abs(o->along - b->along) > o->half + b->half + UNITS_PER_M * 2 || o->low > UNITS_PER_M) continue;
        if (o->thing >= 0 && st.thing[st.region * THINGS_MAX + o->thing] & 1) continue;
        int l = (o->across - o->wide) * 25 / 64, r = (o->across + o->wide) * 25 / 64;
        if (l <= here && r > here) here = r;
        else if (l > here && l < next) next = l;
      }
      if (here > at_cm){ at_cm = here; continue; }
      open = fx_max(open, next - at_cm);
      at_cm = next + 1;
    }
    if (open < 230) return 1;
  }
  return 0;
}

int way_find(struct Car* c, int edge, int along){
  int nedge = g_region.head->nedge;
  goal_edge = edge;
  goal_along = along >> 16;
  for (int e = 0; e < nedge; ++e)
    for (int back = 0; back < 2; ++back){
      left_to_go[e][back] = NO_WAY;
      chosen[e][back] = -1;
    }
  if (!closed(edge, 0, goal_along)) left_to_go[edge][0] = goal_along;
  if (!closed(edge, goal_along, metres(edge))) left_to_go[edge][1] = metres(edge) - goal_along;
  static unsigned char shut[EDGES_MAX];
  for (int e = 0; e < nedge; ++e) shut[e] = (unsigned char)closed(e, 0, metres(e));
  for (int changes = 1; changes;){
    changes = 0;
    for (int e = 0; e < nedge; ++e)
      for (int back = 0; back < 2; ++back){
        struct EdgeLink* l = g_region.edges[e].link[!back];
        for (int i = 0; i < LINKS; ++i){
          if (l[i].edge < 0) continue;
          int then = left_to_go[l[i].edge][l[i].into != 0];
          if (then == NO_WAY) continue;
          int way = metres(e) + then;
          if (shut[e] || e == goal_edge || way >= left_to_go[e][back]) continue;
          left_to_go[e][back] = way;
          chosen[e][back] = i;
          changes = 1;
        }
        int turned = left_to_go[e][!back];
        if (turned == NO_WAY || g_region.edges[e].flags & EDGE_OLD || turned + TURN_COSTS >= left_to_go[e][back]) continue;
        left_to_go[e][back] = turned + TURN_COSTS;
        chosen[e][back] = TURN;
        changes = 1;
      }
  }
  /* The edge on which the car is one leaves by what lies ahead, whether it is shut behind us or not, or
   * by what lies behind after turning round. */
  int back = fx_cos(c->course) < 0;
  int here = c->at.edge, at = c->at.along >> 16;
  int least = NO_WAY;
  chosen[here][back] = NONE;
  for (int turn = 0; turn < 2; ++turn){
    int dir = turn ? !back : back;
    int way = (dir ? at : metres(here) - at) + turn * TURN_COSTS;
    if (turn && g_region.edges[here].flags & EDGE_OLD) break;
    if (here == goal_edge && (dir ? at >= goal_along : at <= goal_along)){
      if (!turn) return 0;
      if (fx_abs(at - goal_along) + TURN_COSTS >= least) break;
      least = fx_abs(at - goal_along) + TURN_COSTS;
      chosen[here][back] = TURN;
      break;
    }
    struct EdgeLink* l = g_region.edges[here].link[!dir];
    for (int i = 0; i < LINKS; ++i){
      if (l[i].edge < 0) continue;
      int then = left_to_go[l[i].edge][l[i].into != 0];
      if (then == NO_WAY || way + then >= least) continue;
      least = way + then;
      chosen[here][back] = turn ? TURN : i;
    }
  }
  return least == NO_WAY ? -1 : 0;
}

int way_turns(struct Car* c){ return chosen[c->at.edge][fx_cos(c->course) < 0] == TURN; }

int way_lane(struct Car* c, int* left, int* right, int* speed){
  *speed = SPEED(110);
  int back = fx_cos(c->course) < 0;
  int at = c->at.along >> 16;
  int edge = c->at.edge;
  if (edge == goal_edge && (back ? at >= goal_along : at <= goal_along)) return 0;
  /* Junction after junction, as long as they are near: a place `across` here is flip * across + off there.
   * What the next one wants counts; what those behind it want as far as it fits. */
  int way = back ? at : metres(edge) - at;
  int flip = 1, off = 0, found = 0;
  for (int hop = 0; hop < 6 && way <= NEAR_END + 4 * (fx_max(c->lie.left_side, c->lie.right_side) >> 16); ++hop){
    int link = chosen[edge][back];
    if (link < 0) break;
    struct EdgeLink* l = &g_region.edges[edge].link[!back][link];
    int from = l->from, to = l->to;
    /* Where two overlap the first of them leads on. */
    for (int k = 0; k < link; ++k){
      struct EdgeLink* o = &g_region.edges[edge].link[!back][k];
      if (o->edge < 0 || o->to <= from || o->from >= to) continue;
      if (o->from - from > to - o->to) to = o->from;
      else from = o->to;
    }
    int a = (FROM_UNITS(from) + CM(130) - off) * flip;
    int b = (FROM_UNITS(to) - CM(130) - off) * flip;
    if (a > b){ int t = a; a = b; b = t; }
    if (!found){ *left = a; *right = b; found = 1; }
    else {
      if (a > *right || b < *left){
        /* It takes a turn of its own on that edge: from the near side, and slowly if it is short. */
        int more = a > *right ? a - *right : *left - b;
        if (a > *right) *left = *right;
        else *right = *left;
        if (metres(edge) < 14 * (more >> 16) && way < metres(edge) + 90) *speed = SPEED(12);
        break;
      }
      a = fx_max(a, *left);
      b = fx_min(b, *right);
      *left = a;
      *right = b;
    }
    off += FROM_UNITS(l->shift);
    if (l->turned){ flip = -flip; off = -off; }
    edge = l->edge;
    back = l->into != 0;
    if (edge == goal_edge) break;
    way += metres(edge);
  }
  if (found){
    int beyond = fx_max(fx_max(*left - c->at.across, c->at.across - *right), 0);
    int still = back ? at : metres(c->at.edge) - at;
    if (still < 6 * (beyond >> 16)) *speed = fx_min(*speed, SPEED(14));
  }
  return found;
}

int way_next(struct Car* c, int* left){
  int back = fx_cos(c->course) < 0;
  int at = c->at.along >> 16;
  int link = chosen[c->at.edge][back];
  *left = back ? at : metres(c->at.edge) - at;
  if (link < 0 || c->at.edge == goal_edge) return NONE;
  return g_region.edges[c->at.edge].link[!back][link].edge;
}
