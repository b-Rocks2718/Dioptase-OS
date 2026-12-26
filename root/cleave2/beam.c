/* What runs along a straight line: looks, hands and shots, and the beams of the
 * machines. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "body.h"
#include "parts.h"

#define SEEK_BUS 3                   /* as SEEK_*: glass and bars, but not a curtain */
#define CATCH 45875                  /* a beam counts this far from a receiver's middle: 0.7 m */
#define STILL_WIDE 13107             /* still light catches what is 0.2 m beside its middle */
#define MAX_LEGS 10                  /* pieces of a beam between passages and prisms */
#define MAX_PRISMS 4

/* Distance along a ray to an extent, or -1. dir16 is its direction in Q16, side
 * receives the face it enters by. */
static int ray_extent(int* from, int* dir16, int* lo, int* hi, int* side){
  int near = 0;
  int far = 2147483647;
  int s = -1;
  for (int a = 0; a < 3; a++){
    if (fx_abs(dir16[a]) < 16){
      if (from[a] < lo[a] || from[a] > hi[a]) return -1;
      continue;
    }
    int t0 = fx_div16(lo[a] - from[a], dir16[a]);
    int t1 = fx_div16(hi[a] - from[a], dir16[a]);
    int d = a*2;                                 /* travelling towards + */
    if (dir16[a] < 0){
      int t = t0;
      t0 = t1;
      t1 = t;
      d++;
    }
    if (t0 > near){
      near = t0;
      s = d;
    }
    if (t1 < far) far = t1;
    if (near >= far) return -1;
  }
  if (s < 0) return -1;                          /* started inside */
  *side = s;
  return near;
}

/* The part of world_trace that only looks for walls. */
static void trace_walls(int* from, int* d16, int reach, int seek, struct Trace* t){
  int c[3];
  int step[3];
  int next[3];
  int gain[3];
  for (int a = 0; a < 3; a++){
    c[a] = from[a] >> 16;
    step[a] = 0;
    next[a] = 2147483647;
    gain[a] = 0;
    if (fx_abs(d16[a]) >= 16){
      step[a] = d16[a] > 0 ? 1 : -1;
      gain[a] = fx_abs(fx_div16(ONE_M, d16[a]));
      int edge = d16[a] > 0 ? (c[a] + 1) << 16 : c[a] << 16;
      next[a] = fx_div16(edge - from[a], d16[a]);
    }
  }
  t->hit = 0;
  t->thing = -1;
  t->dist = reach;
  for (int i = 0; i < 256; i++){
    int a = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
    if (next[a] >= t->dist) break;
    c[a] += step[a];
    struct LevelBox* box = level_box(c[0], c[1], c[2]);
    if (!box || (box->cls != CELL_AIR && seek != SEEK_LIGHT && (box->cls == CELL_GLASS || seek != SEEK_SHOT))){
      t->hit = 1;
      t->dist = next[a];
      t->dir = a*2 + (step[a] < 0);
      return;
    }
    next[a] += gain[a];
  }
}

/* Where the ray ends. On a wall that is exact. */
static void trace_end(int* from, int* d16, struct Trace* t){
  for (int a = 0; a < 3; a++) t->pos[a] = from[a] + fx_mul16(d16[a], t->dist);
  if (t->hit == 1){
    int a = t->dir >> 1;
    t->pos[a] = (t->pos[a] + 32768) & ~65535;
  }
}

void world_trace(int* from, int* dir, int reach, int skip, int seek, struct Trace* t){
  int d16[3];
  struct World* here = world;
  world_of(from);
  for (int a = 0; a < 3; a++) d16[a] = dir[a] >> 14;
  trace_walls(from, d16, reach, seek, t);
  for (int i = 0; i < world->nthings; i++){
    int lo[2][3];
    int hi[2][3];
    struct Thing* o = &world->thing[i];
    if (i == skip) continue;
    int n = thing_solids(i, lo, hi);
    int meant = o->type == ENT_FLUSH && o->on ? seek < SEEK_LIGHT : seek == SEEK_HAND && (o->type == ENT_KEEP || o->type == ENT_PANEL || o->type == ENT_TOOL);
    if (meant){
      for (int a = 0; a < 3; a++){
        lo[0][a] = o->lo[a];
        hi[0][a] = o->hi[a];
      }
      n = 1;
    }
    for (int k = 0; k < n; k++){
      int side;
      int dist = ray_extent(from, d16, lo[k], hi[k], &side);
      if (dist >= 0 && dist < t->dist){
        t->hit = 2;
        t->thing = i;
        t->dist = dist;
        t->dir = side;
      }
    }
  }
  trace_end(from, d16, t);
  world = here;
}

int trace_through(int* from, int* dir, int reach, int skip, int seek, struct Trace* t){
  int p[3];
  int v[3];
  world_trace(from, dir, reach, skip, seek, t);
  if (t->hit != 1) return 0;
  int k = cleft_at(t->pos, t->dir);
  if (!k || cleft[k-1].one_way) return 0;
  struct Warp* go = &cleft[k-1].warp;
  int left = sized(reach - t->dist, go->shift);
  warp_point(go, t->pos, p);
  warp_vector(go, dir, v);
  world_trace(p, v, left, skip, seek, t);
  return k;
}

/* A beam has met a wall: if there is a passage it goes on behind it, from `at`
 * in direction *dir. Returns 0 if there is none. */
static int beam_on(struct Trace* t, int* at, int* dir, int* flat){
  int k = cleft_at(t->pos, t->dir);
  if (!k || cleft[k-1].one_way) return 0;
  struct Cleft* c = &cleft[k-1];
  if (cleft[c->mate].slot != c->slot) return 0;
  warp_point(&c->warp, t->pos, at);
  *dir = cleft_turn(k - 1, *dir);
  *flat = cleft_turn(k - 1, *flat);
  return 1;
}

/* Note down a piece of the beam of thing `source`. */
static void add_beam(int source, int kind, int* from, int* to, int dir, int flat){
  struct Beam* b = &world->beam[world->nbeams++];
  b->kind = kind;
  b->source = source;
  b->dir = dir;
  b->flat = flat;
  for (int a = 0; a < 3; a++){
    b->from[a] = from[a];
    b->to[a] = to[a];
  }
}

/* Unit vector (Q30) of a direction. */
static void unit(int dir, int* v){
  v[0] = 0;
  v[1] = 0;
  v[2] = 0;
  v[dir >> 1] = (dir & 1) ? -UNIT30 : UNIT30;
}

/* A beam from `from` to `to` hurts whoever stands in it. */
static void burn(int* from, int* to){
  int lo[3];
  int hi[3];
  int plo[3];
  int phi[3];
  for (int a = 0; a < 3; a++){
    lo[a] = fx_min(from[a], to[a]) - 2048;
    hi[a] = fx_max(from[a], to[a]) + 2048;
  }
  for (int i = 0; i < nyou; i++){
    you_extent(&you[i], plo, phi);
    if (touching(lo, hi, plo, phi)) you[i].burn += 3;
  }
}

/* The way a prism points. */
static int prism_dir(struct Thing* t){
  int q = ((t->yaw + 8192) & 65535) >> 14;       /* first axis, second, and back */
  return up_axes[t->top][q & 1] * 2 + (q >> 1);
}

/* Light the receivers that a beam reaches which ends on a wall. */
static void catch_beam(struct Trace* t){
  for (int i = 0; i < world->nthings; i++){
    struct Thing* o = &world->thing[i];
    if (o->type != ENT_RECEIVER || (o->def->dir ^ 1) != t->dir) continue;
    int d = 0;
    for (int a = 0; a < 3; a++) d = fx_max(d, fx_abs(o->pos[a] - t->pos[a]));
    if (d < CATCH) o->timer = 2;
  }
}

void cast_light(int i){
  struct Thing* s = &world->thing[i];
  int at[3];
  int v[3];
  int dir = s->def->dir;
  int flat = dir < 4 ? 4 : 0;                    /* any direction across it */
  int skip = i;
  int prisms = 0;
  for (int a = 0; a < 3; a++) at[a] = s->pos[a];
  for (int leg = 0; leg < MAX_LEGS && world->nbeams < MAX_BEAMS; leg++){
    struct Trace t;
    unit(dir, v);
    world_trace(at, v, SHOT_RANGE, skip, SEEK_LIGHT, &t);
    add_beam(i, ENT_EMITTER, at, t.pos, dir, flat);
    if (!s->def->p[1]) burn(at, t.pos);          /* p1: somebody looks there, that is all */
    if (t.hit == 2){
      struct Thing* o = &world->thing[t.thing];
      if (o->type != ENT_BOX || o->def->p[0] != 1 || prisms == MAX_PRISMS) return;
      /* A prism sends it out along the way it points. */
      prisms++;
      dir = prism_dir(o);
      for (int a = 0; a < 3; a++) at[a] = o->pos[a];
      skip = t.thing;
      o->on = 2;
      continue;
    }
    if (t.hit != 1) return;
    if (!beam_on(&t, at, &dir, &flat)){
      catch_beam(&t);
      return;
    }
    skip = -1;
  }
}

void cast_bus(int i){
  struct Thing* s = &world->thing[i];
  int at[3];
  int v[3];
  int dir = s->def->dir;
  int flat = s->up;
  int skip = i;
  for (int a = 0; a < 3; a++) at[a] = s->pos[a];
  for (int leg = 0; leg < MAX_LEGS && world->nbeams < MAX_BEAMS; leg++){
    struct Trace t;
    unit(dir, v);
    /* It is a plate below its axis: a box on top of it does not stop it. */
    step_along(at, flat, -1638);
    world_trace(at, v, SHOT_RANGE, skip, SEEK_BUS, &t);
    step_along(at, flat, 1638);
    step_along(t.pos, flat, 1638);
    add_beam(i, ENT_BUS, at, t.pos, dir, flat);
    if (t.hit != 1 || !beam_on(&t, at, &dir, &flat)) return;
    skip = -1;
  }
}

/* How far from `at` in direction dir an extent begins, or -1 if it is not in
 * the way. */
static int ahead(int* at, int dir, int* lo, int* hi, int wide){
  int d = dir >> 1;
  for (int a = 0; a < 3; a++) if (a != d && (at[a] <= lo[a] - wide || at[a] >= hi[a] + wide)) return -1;
  int near = (dir & 1) ? at[d] - hi[d] : lo[d] - at[d];
  int far = (dir & 1) ? at[d] - lo[d] : hi[d] - at[d];
  return far <= 0 ? -1 : fx_max(near, 0);
}

/* Whether still light can hold a thing of this type. */
static int holdable(int type){
  return type == ENT_BOX || type == ENT_DOOR || type == ENT_LIFT || type == ENT_PAD || type == ENT_PLATE || type == ENT_PEDESTAL || type == ENT_SOUL || type == ENT_CALL;
}

/* The first thing that still light meets within *dist; -1 for none, ON_YOU + n
 * for a player. It passes by whoever has torn loose from it. */
static int first_met(int source, int* at, int dir, int* dist){
  int lo[2][3];
  int hi[2][3];
  int found = -1;
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    int hold = holdable(t->type);
    int n = thing_solids(i, lo, hi);
    if (i == source) continue;
    if (t->type == ENT_PAD || t->type == ENT_SOUL || (t->type == ENT_CALL && !t->home)){
      /* Not solid, but there. */
      for (int a = 0; a < 3; a++){
        lo[0][a] = t->lo[a];
        hi[0][a] = t->hi[a];
      }
      n = 1;
    }
    for (int k = 0; k < n; k++){
      int d = ahead(at, dir, lo[k], hi[k], hold ? STILL_WIDE : 0);
      if (d < 0 || d >= *dist) continue;
      if (t->torn){
        t->torn = 2;
        continue;
      }
      *dist = d;
      found = i;
    }
  }
  for (int i = 0; i < nyou; i++){
    you_extent(&you[i], lo[0], hi[0]);
    int d = ahead(at, dir, lo[0], hi[0], STILL_WIDE);
    if (d < 0 || d >= *dist || you[i].dead) continue;
    if (you[i].torn){
      you[i].torn = 2;
      continue;
    }
    *dist = d;
    found = ON_YOU + i;
  }
  return found;
}

/* Still light has met something: it holds it, until two ticks after it is gone. */
static void hold(int which){
  if (which >= ON_YOU){
    struct Player* p = &you[which - ON_YOU];
    if (!p->held) cue_at(CUE_HELD, p->pos);
    p->held = 2;
    return;
  }
  struct Thing* t = &world->thing[which];
  if (!holdable(t->type)) return;
  if (!t->held) cue_at(CUE_HELD, t->pos);
  t->held = 2;
  int k = holder_of(which);
  if (k >= 0){
    /* What hands were moving has no speed of its own that it could go on with. */
    you[k].holding = -1;
    for (int a = 0; a < 3; a++) t->vel[a] = 0;
  }
}

void cast_still(int i){
  struct Thing* s = &world->thing[i];
  int at[3];
  int d16[3];
  int dir = s->def->dir;
  int flat = 0;
  for (int a = 0; a < 3; a++) at[a] = s->pos[a];
  for (int leg = 0; leg < MAX_LEGS && world->nbeams < MAX_BEAMS; leg++){
    struct Trace t;
    for (int a = 0; a < 3; a++) d16[a] = 0;
    d16[dir >> 1] = (dir & 1) ? -ONE_M : ONE_M;
    if ((flat >> 1) == (dir >> 1)) flat = flat < 4 ? 4 : 0;
    trace_walls(at, d16, SHOT_RANGE, SEEK_LIGHT, &t);
    int met = first_met(leg ? -1 : i, at, dir, &t.dist);
    if (met >= 0) t.hit = 2;
    trace_end(at, d16, &t);
    add_beam(i, ENT_STILL, at, t.pos, dir, flat);
    if (met >= 0){
      hold(met);
      return;
    }
    if (t.hit != 1 || !beam_on(&t, at, &dir, &flat)) return;
  }
}
