/* Collision. The space around a moving body is turned into a short list of
 * solid boxes; the body then slides along one axis at a time.
 *
 * An open passage changes that list in two ways. The wall behind each hole is
 * cut away, so that a body can sink into it, and what stands in front of the
 * other end is copied into the hole, turned and scaled to fit, so that it bumps
 * into that. All turns are quarter turns, so boxes stay boxes. Only a body that
 * comes from the front finds the hole: a wall may be no thicker than a metre,
 * or end where the hole does, and is whole for whoever is behind or beside it. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "body.h"

/* A box of space that bodies cannot enter, and what it belongs to. */
struct Solid {
  int lo[3];
  int hi[3];
  int who;                           /* what a body on top of it rests on, as in body.h */
};

#define MAX_SOLIDS 400
#define MAX_HOLES 6                  /* a body can be near */
/* For a body of size 0: */
#define HOLE_DEPTH 131072            /* wall removed behind a cleft, 2 m */
#define PEEK_DEPTH 39322             /* how far bodies feel the other side, 0.6 m */
#define STRIDE 13107                 /* a tick's way is gone in steps of at most 0.2 m */
/* For all: */
#define RIM 1311                     /* thickness of a hole's sides, 2 cm */
#define TOUCH 1024                   /* no deeper than this is not yet in the hole */
#define NEAR_HOLE 262144             /* ends further away than 4 m are not looked at */
#define NOBODY -1                    /* the number of no thing */

static struct Solid solids[MAX_SOLIDS];
static int nsolids;
static int found[MAX_HOLES];         /* the holes that are there for the body at hand */
static int nfound;
static int body_size;                /* its size */

int body_in_room(int* p){
  struct LevelBox* box = level_box_at(p[0], p[1], p[2]);
  return box != 0 && box->cls == CELL_AIR;
}

void step_along(int* p, int dir, int d){
  p[dir >> 1] += (dir & 1) ? -d : d;
}

/* Whether two boxes of space have more than their faces in common. */
static int overlaps(int* alo, int* ahi, int* blo, int* bhi){
  return alo[0] < bhi[0] && ahi[0] > blo[0] && alo[1] < bhi[1] && ahi[1] > blo[1] && alo[2] < bhi[2] && ahi[2] > blo[2];
}

/* Remember something that bodies cannot enter: ground, or thing or player
 * `who`. Boxes without volume are left out, and so is what comes after
 * MAX_SOLIDS. */
static void add_solid(int* lo, int* hi, int who){
  if (nsolids == MAX_SOLIDS) return;
  if (lo[0] >= hi[0] || lo[1] >= hi[1] || lo[2] >= hi[2]) return;
  struct Solid* s = &solids[nsolids++];
  for (int a = 0; a < 3; a++){
    s->lo[a] = lo[a];
    s->hi[a] = hi[a];
  }
  s->who = who;
}

/* The space an end opens into the wall, from `from` to `depth` deep. */
static void hole(int which, int from, int depth, int* lo, int* hi){
  struct Cleft* c = &cleft[which];
  int a = c->dir >> 1;
  int r = c->right >> 1;
  int u = c->up >> 1;
  lo[a] = (c->dir & 1) ? c->pos[a] - depth : c->pos[a] + from;
  hi[a] = (c->dir & 1) ? c->pos[a] - from : c->pos[a] + depth;
  lo[r] = c->pos[r] - c->half_w;
  hi[r] = c->pos[r] + c->half_w;
  lo[u] = c->pos[u] - c->half_h;
  hi[u] = c->pos[u] + c->half_h;
}

void warp_extent(int which, int* lo, int* hi, int* out_lo, int* out_hi){
  int p[3];
  int q[3];
  warp_point(&cleft[which].warp, lo, p);
  warp_point(&cleft[which].warp, hi, q);
  for (int a = 0; a < 3; a++){
    out_lo[a] = fx_min(p[a], q[a]);
    out_hi[a] = fx_max(p[a], q[a]);
  }
}

/* Which holes a body of this extent finds: it must be in front of the wall, or
 * partly in the hole and then nowhere beside it. The way out of a fork only
 * those find who are on it. */
static void find_holes(int* lo, int* hi, int size){
  nfound = 0;
  body_size = size;
  for (int k = 0; k < nends && nfound < MAX_HOLES; k++){
    struct Cleft* c = &cleft[k];
    if (!c->open || !cleft_leads(k)) continue;
    int a = c->dir >> 1;
    int r = c->right >> 1;
    int u = c->up >> 1;
    int before = (c->dir & 1) ? hi[a] - c->pos[a] : c->pos[a] - lo[a];
    int behind = (c->dir & 1) ? c->pos[a] - lo[a] : hi[a] - c->pos[a];
    if (before <= 0 || behind < -NEAR_HOLE) continue;
    if (lo[r] > c->pos[r] + c->half_w + NEAR_HOLE || hi[r] < c->pos[r] - c->half_w - NEAR_HOLE) continue;
    if (lo[u] > c->pos[u] + c->half_h + NEAR_HOLE || hi[u] < c->pos[u] - c->half_h - NEAR_HOLE) continue;
    int in = 0;
    if (behind > TOUCH){
      in = lo[r] >= c->pos[r] - c->half_w - TOUCH && hi[r] <= c->pos[r] + c->half_w + TOUCH
        && lo[u] >= c->pos[u] - c->half_h - TOUCH && hi[u] <= c->pos[u] + c->half_h + TOUCH;
      if (!in) continue;
    }
    if (!cleft_lets(k, size) || (c->one_way && !in)) continue;
    found[nfound++] = k;
  }
}

/* The four sides of a hole, as deep as any wall is thick. Where the wall goes
 * on beside the hole they change nothing. */
static void add_rim(int which, int* lo, int* hi){
  int hlo[3];
  int hhi[3];
  hole(which, 0, ONE_M, hlo, hhi);
  int a = cleft[which].dir >> 1;
  for (int b = 0; b < 3; b++){
    if (b == a) continue;
    int low = hlo[b];
    int high = hhi[b];
    hhi[b] = low;
    hlo[b] = low - RIM;
    if (overlaps(lo, hi, hlo, hhi)) add_solid(hlo, hhi, ON_WALL);
    hlo[b] = high;
    hhi[b] = high + RIM;
    if (overlaps(lo, hi, hlo, hhi)) add_solid(hlo, hhi, ON_WALL);
    hlo[b] = low;
    hhi[b] = high;
  }
}

/* Add a wall cell with the holes that were found cut out of it, starting from
 * number `from` of them. */
static void add_wall(int* lo, int* hi, int from){
  int hlo[3];
  int hhi[3];
  int plo[3];
  int phi[3];
  for (int k = from; k < nfound; k++){
    hole(found[k], 0, sized(HOLE_DEPTH, body_size), hlo, hhi);
    if (!overlaps(lo, hi, hlo, hhi)) continue;
    int a = cleft[found[k]].dir >> 1;
    for (int i = 0; i < 3; i++){
      plo[i] = lo[i];
      phi[i] = hi[i];
    }
    /* What is left of the cell on each of the hole's four sides. */
    for (int b = 0; b < 3; b++){
      if (b == a) continue;
      if (plo[b] < hlo[b]){
        int keep = phi[b];
        phi[b] = hlo[b];
        add_wall(plo, phi, k + 1);
        phi[b] = keep;
        plo[b] = hlo[b];
      }
      if (phi[b] > hhi[b]){
        int keep = plo[b];
        plo[b] = hhi[b];
        add_wall(plo, phi, k + 1);
        plo[b] = keep;
        phi[b] = hhi[b];
      }
    }
    return;
  }
  add_solid(lo, hi, ON_WALL);
}

int door_axis(int index){
  struct Thing* t = &world->thing[index];
  int u = t->up >> 1;
  int best = -1;
  for (int a = 0; a < 3; a++){
    if (a == u) continue;
    if (best < 0 || t->hi[a] - t->lo[a] > t->hi[best] - t->lo[best]) best = a;
  }
  return best;
}

int thing_solids(int index, int lo[][3], int hi[][3]){
  struct Thing* t = &world->thing[index];
  if (t->type == ENT_NONE || !t->solid) return 0;
  for (int a = 0; a < 3; a++){
    lo[0][a] = t->lo[a];
    hi[0][a] = t->hi[a];
  }
  if (t->type != ENT_DOOR) return 1;
  /* Two leaves that draw apart. */
  int a = door_axis(index);
  int half = (t->hi[a] - t->lo[a]) >> 1;
  int reach = half - fx_mul16(half, t->phase);
  if (reach < 2048) return 0;
  for (int k = 0; k < 3; k++){
    lo[1][k] = t->lo[k];
    hi[1][k] = t->hi[k];
  }
  hi[0][a] = t->lo[a] + reach;
  lo[1][a] = t->hi[a] - reach;
  return 2;
}

/* Things, bus segments and other players that touch a region, as solids. */
static void add_things(int* lo, int* hi, int who, int skip){
  int tlo[2][3];
  int thi[2][3];
  if (skip == ALL_THINGS) return;
  for (int i = 0; i < world->nthings; i++){
    if (i == who || i == skip) continue;
    struct Thing* t = &world->thing[i];
    if (!t->solid || !overlaps(lo, hi, t->lo, t->hi)) continue;
    int n = thing_solids(i, tlo, thi);
    for (int k = 0; k < n; k++) add_solid(tlo[k], thi[k], i);
  }
  for (int i = 0; i < world->nbeams; i++){
    struct Beam* b = &world->beam[i];
    if (b->kind != ENT_BUS) continue;
    for (int a = 0; a < 3; a++){
      tlo[0][a] = fx_min(b->from[a], b->to[a]);
      thi[0][a] = fx_max(b->from[a], b->to[a]);
      if (a == (b->flat >> 1)){
        /* 5 cm thick, its walking side on the axis. */
        if (b->flat & 1) thi[0][a] += 3277;
        else tlo[0][a] -= 3277;
      } else if (a != (b->dir >> 1)){
        tlo[0][a] -= 32768;
        thi[0][a] += 32768;
      }
    }
    if (overlaps(lo, hi, tlo[0], thi[0])) add_solid(tlo[0], thi[0], ON_BUS - b->dir);
  }
  /* Players stop one another. A box falls past them, and they give way to it
   * (body_unstick); but whoever hangs in still light cannot, and stops it as a
   * stone would. */
  int box = who >= 0 && who < ON_YOU && world->thing[who].type == ENT_BOX;
  if (who >= ON_YOU || box) for (int i = 0; i < nyou; i++){
    if (who == ON_YOU + i || you[i].dead) continue;
    if (box && (!you[i].held || you[i].holding == who)) continue;
    you_extent(&you[i], tlo[0], thi[0]);
    if (overlaps(lo, hi, tlo[0], thi[0])) add_solid(tlo[0], thi[0], ON_YOU + i);
  }
}

/* Add the cells between two corners, the high one exclusive, that are not
 * empty; with the holes cut out, if `cut`. */
static void add_cells(int* lo, int* hi, int cut){
  int c[3];
  int clo[3];
  int chi[3];
  for (c[2] = lo[2]; c[2] < hi[2]; c[2]++){
    for (c[1] = lo[1]; c[1] < hi[1]; c[1]++){
      for (c[0] = lo[0]; c[0] < hi[0]; c[0]++){
        struct LevelBox* box = level_box(c[0], c[1], c[2]);
        if (box && box->cls == CELL_AIR){
          /* Along the rows of a room there is nothing for a while. */
          c[0] = fx_min(hi[0], box->hi[0]) - 1;
          continue;
        }
        for (int a = 0; a < 3; a++){
          clo[a] = c[a] << 16;
          chi[a] = clo[a] + ONE_M;
        }
        if (cut) add_wall(clo, chi, 0);
        else add_solid(clo, chi, ON_WALL);
      }
    }
  }
}

/* Everything solid that touches a region, with the holes that find_holes has
 * found. */
static void gather(int* lo, int* hi, int who, int skip){
  int clo[3];
  int chi[3];
  nsolids = 0;
  for (int a = 0; a < 3; a++){
    clo[a] = lo[a] >> 16;
    chi[a] = (hi[a] >> 16) + 1;
  }
  add_cells(clo, chi, 1);
  add_things(lo, hi, who, skip);
  for (int i = 0; i < nfound; i++){
    int k = found[i];
    int hlo[3];
    int hhi[3];
    add_rim(k, lo, hi);
    if (cleft[k].one_way){
      /* It ends just behind whoever comes out. */
      hole(k, sized(BODY_HALF, body_size) + 64, sized(HOLE_DEPTH, body_size), hlo, hhi);
      if (overlaps(lo, hi, hlo, hhi)) add_solid(hlo, hhi, ON_WALL);
      continue;
    }
    hole(k, 0, sized(PEEK_DEPTH, body_size), hlo, hhi);
    if (!overlaps(lo, hi, hlo, hhi)) continue;
    /* Look at the same space on the far side, and bring back what is there. */
    int back = cleft[k].mate;
    int flo[3];
    int fhi[3];
    int first = nsolids;
    struct World* here = world;
    int away = cleft[back].slot != cleft[k].slot;
    warp_extent(k, hlo, hhi, flo, fhi);
    for (int a = 0; a < 3; a++){
      clo[a] = flo[a] >> 16;
      chi[a] = ((fhi[a] - 1) >> 16) + 1;
    }
    add_cells(clo, chi, 0);
    /* Another region numbers its things from the beginning again. */
    world = &worlds[cleft[back].slot];
    add_things(flo, fhi, away && who < ON_YOU ? NOBODY : who, away && skip >= 0 ? NOBODY : skip);
    world = here;
    for (int j = first; j < nsolids; j++){
      struct Solid* s = &solids[j];
      if (s->who <= ON_BUS) s->who = ON_BUS - cleft_turn(back, ON_BUS - s->who);
      warp_extent(back, s->lo, s->hi, clo, chi);
      for (int a = 0; a < 3; a++){
        s->lo[a] = fx_max(clo[a], hlo[a]);
        s->hi[a] = fx_min(chi[a], hhi[a]);
      }
    }
  }
}

/* How far the top of a solid is above the bottom of an extent. */
static int top_over(struct Solid* s, int* lo, int* hi, int up){
  int a = up >> 1;
  return (up & 1) ? hi[a] - s->lo[a] : s->hi[a] - lo[a];
}

/* What a box of space is in. */
#define IN_NOTHING 0
#define IN_BUS 1                     /* and in nothing else */
#define IN_SOLID 2

/* Returns one of these. *rise is how far it is to the top of the bus, for whom
 * `up` is up. */
static int inside(int* lo, int* hi, int who, int skip, int size, int up, int* rise){
  int in = IN_NOTHING;
  *rise = 0;
  find_holes(lo, hi, size);
  gather(lo, hi, who, skip);
  for (int i = 0; i < nsolids; i++){
    struct Solid* s = &solids[i];
    if (!overlaps(lo, hi, s->lo, s->hi)) continue;
    if (s->who > ON_BUS) return IN_SOLID;
    in = IN_BUS;
    *rise = fx_max(*rise, top_over(s, lo, hi, up));
  }
  return in;
}

int body_free(int* lo, int* hi, int who, int skip, int size){
  int rise;
  return inside(lo, hi, who, skip, size, 4, &rise) == IN_NOTHING;
}

int body_stuck(int* lo, int* hi, int who, int skip, int size){
  int rise;
  return inside(lo, hi, who, skip, size, 4, &rise) == IN_SOLID;
}

/* How far an extent can move by d along an axis before it touches a solid.
 * Solids it is already inside do not count. */
static int sweep(int* lo, int* hi, int axis, int d, int* who){
  int b = axis == 0 ? 1 : 0;
  int c = axis == 2 ? 1 : 2;
  for (int i = 0; i < nsolids; i++){
    struct Solid* s = &solids[i];
    if (hi[b] <= s->lo[b] || lo[b] >= s->hi[b] || hi[c] <= s->lo[c] || lo[c] >= s->hi[c]) continue;
    if (d > 0){
      int gap = s->lo[axis] - hi[axis];
      if (gap >= 0 && gap < d){
        d = gap;
        *who = s->who;
      }
    } else if (d < 0){
      int gap = s->hi[axis] - lo[axis];
      if (gap <= 0 && gap > d){
        d = gap;
        *who = s->who;
      }
    }
  }
  return d;
}

/* How high a body has to rise to clear everything in its way that is no
 * higher than climb. */
static int step_height(int* lo, int* hi, int axis, int d, int up, int climb){
  int slo[3];
  int shi[3];
  int need = 0;
  for (int a = 0; a < 3; a++){
    slo[a] = lo[a];
    shi[a] = hi[a];
  }
  if (d > 0) shi[axis] += d;
  else slo[axis] += d;
  for (int i = 0; i < nsolids; i++){
    int top = top_over(&solids[i], lo, hi, up);
    if (top > need && top <= climb && overlaps(slo, shi, solids[i].lo, solids[i].hi)) need = top;
  }
  return need;
}

void body_extent(struct Body* b, int* lo, int* hi){
  for (int a = 0; a < 3; a++){
    lo[a] = b->pos[a] - b->half;
    hi[a] = b->pos[a] + b->half;
  }
  int u = b->up >> 1;
  lo[u] = b->pos[u] - ((b->up & 1) ? b->tall : b->low);
  hi[u] = b->pos[u] + ((b->up & 1) ? b->low : b->tall);
}

/* Move a box of space along an axis. */
static void shift(int* lo, int* hi, int axis, int d){
  lo[axis] += d;
  hi[axis] += d;
}

void body_note(struct Body* b){
  int lo[3];
  int hi[3];
  body_extent(b, lo, hi);
  int k = cleft_touch(lo, hi);
  b->mouth[0] = 0;
  if (!k) return;
  b->mouth[0] = 1 + cleft[k-1].dir;
  b->mouth[1] = cleft[k-1].pos[cleft[k-1].dir >> 1];
}

/* The point of a body that decides on which side of a cleft it is. */
static void ref_point(struct Body* b, int* p){
  for (int a = 0; a < 3; a++) p[a] = b->pos[a];
  step_along(p, b->up, b->ref);
}

/* Whether a point is inside of something solid that an extent did not touch. */
static int behind_another(int* p, int* lo, int* hi, int who, int skip){
  int tlo[2][3];
  int thi[2][3];
  if (skip == ALL_THINGS) return 0;
  for (int i = 0; i < world->nthings; i++){
    if (i == who || i == skip) continue;
    int n = thing_solids(i, tlo, thi);
    for (int k = 0; k < n; k++){
      if (overlaps(lo, hi, tlo[k], thi[k])) continue;
      if (p[0] > tlo[k][0] && p[0] < thi[k][0] && p[1] > tlo[k][1] && p[1] < thi[k][1] && p[2] > tlo[k][2] && p[2] < thi[k][2]) return 1;
    }
  }
  return 0;
}

/* How far somebody has to go at most who is in a thing, to be beside it or on top
 * of it. Call right after inside(). */
static int way_out_of_things(int* lo, int* hi, int half){
  int most = 0;
  for (int i = 0; i < nsolids; i++){
    struct Solid* s = &solids[i];
    if (s->who < 0 || s->who >= ON_YOU || !overlaps(lo, hi, s->lo, s->hi)) continue;
    int thin = fx_min(s->hi[0] - s->lo[0], fx_min(s->hi[1] - s->lo[1], s->hi[2] - s->lo[2]));
    most = fx_max(most, thin + 2 * half);
  }
  return most;
}

void body_unstick(struct Body* b){
  int lo[3];
  int hi[3];
  int was_lo[3];
  int was_hi[3];
  int eye[3];
  int rise;
  int u = b->up >> 1;
  int s = (b->up & 1) ? -1 : 1;
  body_extent(b, lo, hi);
  int in = inside(lo, hi, b->who, b->skip, b->size, b->up, &rise);
  if (in == IN_BUS && rise <= sized(STEP_UP, b->size)){
    shift(lo, hi, u, s * rise);
    if (body_free(lo, hi, b->who, b->skip, b->size)) b->pos[u] += s * rise;
  }
  if (in != IN_SOLID) return;
  int far = way_out_of_things(lo, hi, b->half);
  if (b->mouth[0]){
    /* Up to its neck in the floor it may be further down than a metre. */
    int d = b->mouth[0] - 1;
    int a = d >> 1;
    b->pos[a] = (d & 1) ? b->mouth[1] + (b->pos[a] - lo[a]) : b->mouth[1] - (hi[a] - b->pos[a]);
    b->mouth[0] = 0;
    body_extent(b, lo, hi);
    if (!body_stuck(lo, hi, b->who, b->skip, b->size)) return;
  }
  ref_point(b, eye);
  int most = fx_max(ONE_M, sized(ONE_M, b->size));
  for (int a = 0; a < 3; a++){
    was_lo[a] = lo[a];
    was_hi[a] = hi[a];
  }
  int shut = 0;                      /* the ways that lead through a door or a wall, bits */
  for (int alone = 0; alone < 2; alone++){
    int skip = alone ? ALL_THINGS : b->skip;
    if (alone && !body_stuck(lo, hi, b->who, skip, b->size)) return;
    for (int d = most >> 6; d <= (alone ? most : fx_max(most, far)); d += most >> 6){
      for (int k = 0; k < 6; k++){
        int a = k >> 1;
        int step = (k & 1) ? -d : d;
        if ((shut >> k) & 1) continue;
        shift(lo, hi, a, step);
        eye[a] += step;
        /* Beyond a metre there may be another room behind the wall. */
        if (d > most && !body_in_room(eye)) shut |= 1 << k;
        else if (behind_another(eye, was_lo, was_hi, b->who, b->skip)) shut |= 1 << k;
        else if (body_in_room(eye) && !body_stuck(lo, hi, b->who, skip, b->size)){
          b->pos[a] += step;
          return;
        }
        shift(lo, hi, a, -step);
        eye[a] -= step;
      }
    }
  }
}

/* Carry a body through end c, its deciding point at `eye`. */
static void pass(struct Body* b, int c, int* eye){
  int t[3];
  struct Warp* go = &cleft[c].warp;
  warp_point(go, eye, t);
  b->ref = sized(b->ref, go->shift);
  b->half = sized(b->half, go->shift);
  b->low = sized(b->low, go->shift);
  b->tall = sized(b->tall, go->shift);
  b->climb = sized(b->climb, go->shift);
  b->size += go->shift;
  b->up = cleft_turn(c, b->up);
  for (int a = 0; a < 3; a++) b->pos[a] = t[a];
  step_along(b->pos, b->up, -b->ref);
  warp_scaled(go, b->vel, t);
  for (int a = 0; a < 3; a++) b->vel[a] = t[a];
  b->passed = c + 1;
  b->hit = 0;
  body_note(b);
}

void body_move(struct Body* b){
  int d[3];
  int lo[3];
  int hi[3];
  int glo[3];
  int ghi[3];
  int big = 0;
  int u = b->up >> 1;
  for (int a = 0; a < 3; a++){
    d[a] = b->vel[a];
    big = fx_max(big, fx_abs(d[a]));
  }
  int n = big / sized(STRIDE, b->size) + 1;
  b->hit = 0;
  b->passed = 0;
  b->under = ON_NOTHING;
  for (int k = 0; k < n; k++){
    int step[3];
    int was[MAX_HOLES];
    int right;
    int top;
    int eye[3];
    body_extent(b, lo, hi);
    for (int a = 0; a < 3; a++){
      step[a] = d[a]*(k+1)/n - d[a]*k/n;
      glo[a] = lo[a] + fx_min(step[a], 0) - 2048;
      ghi[a] = hi[a] + fx_max(step[a], 0) + 2048;
    }
    if (b->up & 1) glo[u] -= b->climb;
    else ghi[u] += b->climb;
    find_holes(lo, hi, b->size);
    gather(glo, ghi, b->who, b->skip);
    ref_point(b, eye);
    for (int c = 0; c < nfound; c++) cleft_local(&cleft[found[c]], eye, &was[c], &right, &top);
    /* The two level axes first, then up and down. */
    for (int i = 0; i < 3; i++){
      int a = i < 2 ? up_axes[b->up][i] : u;
      int who = ON_WALL;
      int go = sweep(lo, hi, a, step[a], &who);
      if (go != step[a] && i < 2 && b->climb){
        /* Try again from just above the step, then come down on it. */
        int none;
        int rise = step_height(lo, hi, a, step[a], b->up, b->climb);
        rise = sweep(lo, hi, u, (b->up & 1) ? -rise : rise, &none);
        shift(lo, hi, u, rise);
        int far = sweep(lo, hi, a, step[a], &none);
        if (fx_abs(far) > fx_abs(go) + 64){
          shift(lo, hi, a, far);
          int down = sweep(lo, hi, u, -rise, &none);
          shift(lo, hi, u, down);
          b->pos[u] += rise + down;
          b->pos[a] += far;
          if (far != step[a]) b->hit |= step[a] > 0 ? 1 << (a*2) : 2 << (a*2);
          continue;
        }
        shift(lo, hi, u, -rise);
      }
      if (go != step[a]){
        b->hit |= step[a] > 0 ? 1 << (a*2) : 2 << (a*2);
        if (i == 2 && (step[a] < 0) == ((b->up & 1) == 0)) b->under = who;
      }
      shift(lo, hi, a, go);
      b->pos[a] += go;
    }
    ref_point(b, eye);
    for (int c = 0; c < nfound; c++){
      int front;
      struct Cleft* e = &cleft[found[c]];
      if (e->one_way) continue;
      cleft_local(e, eye, &front, &right, &top);
      if (front >= 0 || front < -sized(HOLE_DEPTH, b->size) || fx_abs(right) > e->half_w || fx_abs(top) > e->half_h) continue;
      /* It was in front a moment ago; or, behind the plane but not in the room
       * that may be there, in the hole without having come in this way. */
      if (was[c] < 0 && body_in_room(eye)) continue;
      pass(b, found[c], eye);
      return;
    }
  }
  body_note(b);
}
