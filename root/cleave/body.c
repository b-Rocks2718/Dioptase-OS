/* Collision. The space around a moving body is turned into a short list of
 * solid boxes; the body then slides along one axis at a time.
 *
 * An open pair of clefts changes that list in two ways. The wall behind each
 * hole is cut away, so that a body can sink into it, and what stands in front
 * of the other end is copied into the hole, turned to fit, so that it bumps
 * into that. All turns are quarter turns, so boxes stay boxes. Only a body that
 * comes from the front finds the hole: a wall may be no thicker than a metre,
 * or end where the hole does, and is whole for whoever is behind or beside it. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "body.h"

struct Solid {
  int lo[3];
  int hi[3];
  int who;                           /* what a body on top of it rests on, as in body.h */
};

#define MAX_SOLIDS 200
#define HOLE_DEPTH 131072            /* wall removed behind a cleft, 2 m */
#define PEEK_DEPTH 39322             /* how far bodies feel the other side, 0.6 m */
#define RIM 1311                     /* thickness of a hole's sides, 2 cm */
#define TOUCH 1024                   /* no deeper than this is not yet in the hole */

static struct Solid solids[MAX_SOLIDS];
static int nsolids;
static int found[2];                 /* the holes that are there for the body at hand */

int body_in_room(int* p){
  int box = level_box_at(p[0], p[1], p[2]);
  return box >= 0 && lv_boxes[box].cls != CELL_GLASS;
}

static int overlaps(int* alo, int* ahi, int* blo, int* bhi){
  return alo[0] < bhi[0] && ahi[0] > blo[0] && alo[1] < bhi[1] && ahi[1] > blo[1] && alo[2] < bhi[2] && ahi[2] > blo[2];
}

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

/* The space a cleft opens into the wall, `depth` deep. */
static void hole(int which, int depth, int* lo, int* hi){
  struct Cleft* c = &cleft[which];
  int a = c->dir >> 1;
  int r = c->right >> 1;
  int u = c->up >> 1;
  lo[a] = (c->dir & 1) ? c->pos[a] - depth : c->pos[a];
  hi[a] = (c->dir & 1) ? c->pos[a] : c->pos[a] + depth;
  lo[r] = c->pos[r] - CLEFT_HALF_W;
  hi[r] = c->pos[r] + CLEFT_HALF_W;
  lo[u] = c->pos[u] - CLEFT_HALF_H;
  hi[u] = c->pos[u] + CLEFT_HALF_H;
}

void warp_extent(int which, int* lo, int* hi, int* out_lo, int* out_hi){
  int p[3];
  int q[3];
  warp_point(&cleft_warp[which], lo, p);
  warp_point(&cleft_warp[which], hi, q);
  for (int a = 0; a < 3; a++){
    out_lo[a] = fx_min(p[a], q[a]);
    out_hi[a] = fx_max(p[a], q[a]);
  }
}

/* Which holes a body of this extent finds: it must be in front of the wall, or
 * partly in the hole and then nowhere beside it. */
static void find_holes(int* lo, int* hi){
  int linked = cleft_linked();
  for (int k = 0; k < 2; k++){
    struct Cleft* c = &cleft[k];
    int a = c->dir >> 1;
    int r = c->right >> 1;
    int u = c->up >> 1;
    int before = (c->dir & 1) ? hi[a] - c->pos[a] : c->pos[a] - lo[a];
    int behind = (c->dir & 1) ? c->pos[a] - lo[a] : hi[a] - c->pos[a];
    int fits = lo[r] >= c->pos[r] - CLEFT_HALF_W - TOUCH && hi[r] <= c->pos[r] + CLEFT_HALF_W + TOUCH
      && lo[u] >= c->pos[u] - CLEFT_HALF_H - TOUCH && hi[u] <= c->pos[u] + CLEFT_HALF_H + TOUCH;
    found[k] = linked && before > 0 && (behind <= TOUCH || fits);
  }
}

/* The four sides of a hole, as deep as any wall is thick. Where the wall goes
 * on beside the hole they change nothing. */
static void add_rim(int which, int* lo, int* hi){
  int hlo[3];
  int hhi[3];
  hole(which, ONE_M, hlo, hhi);
  int a = cleft[which].dir >> 1;
  for (int b = 0; b < 3; b++){
    if (b == a) continue;
    int low = hlo[b];
    int high = hhi[b];
    hhi[b] = low;
    hlo[b] = low - RIM;
    if (overlaps(lo, hi, hlo, hhi)) add_solid(hlo, hhi, -1);
    hlo[b] = high;
    hhi[b] = high + RIM;
    if (overlaps(lo, hi, hlo, hhi)) add_solid(hlo, hhi, -1);
    hlo[b] = low;
    hhi[b] = high;
  }
}

/* Add a wall cell with the holes that were found cut out of it, starting from
 * cleft number `from`. */
static void add_wall(int* lo, int* hi, int from){
  int hlo[3];
  int hhi[3];
  int plo[3];
  int phi[3];
  for (int k = from; k < 2; k++){
    if (!found[k]) continue;
    hole(k, HOLE_DEPTH, hlo, hhi);
    if (!overlaps(lo, hi, hlo, hhi)) continue;
    int a = cleft[k].dir >> 1;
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
  add_solid(lo, hi, -1);
}

int thing_solids(int index, int lo[][3], int hi[][3]){
  struct Thing* t = &w.thing[index];
  if (t->type == ENT_NONE || !t->solid) return 0;
  for (int a = 0; a < 3; a++){
    lo[0][a] = t->lo[a];
    hi[0][a] = t->hi[a];
  }
  if (t->type != ENT_DOOR) return 1;
  /* Two leaves that draw apart along the wide side. */
  int a = t->hi[0] - t->lo[0] > t->hi[1] - t->lo[1] ? 0 : 1;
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

/* Things and bus segments that touch a region, as solids. */
static void add_things(int* lo, int* hi, int who, int skip){
  int tlo[2][3];
  int thi[2][3];
  if (skip == ALL_THINGS) return;
  for (int i = 0; i < w.nthings; i++){
    if (i == who || i == skip) continue;
    struct Thing* t = &w.thing[i];
    if (!t->solid || !overlaps(lo, hi, t->lo, t->hi)) continue;
    int n = thing_solids(i, tlo, thi);
    for (int k = 0; k < n; k++) add_solid(tlo[k], thi[k], i);
  }
  for (int i = 0; i < w.nbeams; i++){
    struct Beam* b = &w.beam[i];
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
    if (overlaps(lo, hi, tlo[0], thi[0])) add_solid(tlo[0], thi[0], GROUND_BUS - b->dir);
  }
}

/* Everything solid that touches a region, with the holes that find_holes has
 * found. */
static void gather(int* lo, int* hi, int who, int skip){
  int c[3];
  int clo[3];
  int chi[3];
  nsolids = 0;
  for (c[2] = lo[2] >> 16; c[2] <= hi[2] >> 16; c[2]++){
    for (c[1] = lo[1] >> 16; c[1] <= hi[1] >> 16; c[1]++){
      for (c[0] = lo[0] >> 16; c[0] <= hi[0] >> 16; c[0]++){
        int box = level_cell_box(c[0], c[1], c[2]);
        if (box >= 0 && lv_boxes[box].cls != CELL_GLASS) continue;
        for (int a = 0; a < 3; a++){
          clo[a] = c[a] << 16;
          chi[a] = clo[a] + ONE_M;
        }
        add_wall(clo, chi, 0);
      }
    }
  }
  add_things(lo, hi, who, skip);
  for (int k = 0; k < 2; k++){
    int hlo[3];
    int hhi[3];
    if (!found[k]) continue;
    add_rim(k, lo, hi);
    hole(k, PEEK_DEPTH, hlo, hhi);
    if (!overlaps(lo, hi, hlo, hhi)) continue;
    /* Look at the same space on the far side, and bring back what is there. */
    int flo[3];
    int fhi[3];
    int first = nsolids;
    warp_extent(k, hlo, hhi, flo, fhi);
    for (c[2] = flo[2] >> 16; c[2] <= (fhi[2] - 1) >> 16; c[2]++){
      for (c[1] = flo[1] >> 16; c[1] <= (fhi[1] - 1) >> 16; c[1]++){
        for (c[0] = flo[0] >> 16; c[0] <= (fhi[0] - 1) >> 16; c[0]++){
          int box = level_cell_box(c[0], c[1], c[2]);
          if (box >= 0 && lv_boxes[box].cls != CELL_GLASS) continue;
          for (int a = 0; a < 3; a++){
            clo[a] = c[a] << 16;
            chi[a] = clo[a] + ONE_M;
          }
          add_solid(clo, chi, -1);
        }
      }
    }
    add_things(flo, fhi, who, skip);
    for (int i = first; i < nsolids; i++){
      struct Solid* s = &solids[i];
      if (s->who <= GROUND_BUS) s->who = GROUND_BUS - cleft_turn(1 - k, GROUND_BUS - s->who);
      warp_extent(1 - k, s->lo, s->hi, clo, chi);
      for (int a = 0; a < 3; a++){
        s->lo[a] = fx_max(clo[a], hlo[a]);
        s->hi[a] = fx_min(chi[a], hhi[a]);
      }
    }
  }
}

/* What a box of space is in. */
#define IN_NOTHING 0
#define IN_BUS 1                     /* and in nothing else */
#define IN_SOLID 2

/* Returns one of these. *up is how far it is to the top of the bus. */
static int inside(int* lo, int* hi, int who, int skip, int* up){
  int in = IN_NOTHING;
  *up = 0;
  find_holes(lo, hi);
  gather(lo, hi, who, skip);
  for (int i = 0; i < nsolids; i++){
    struct Solid* s = &solids[i];
    if (!overlaps(lo, hi, s->lo, s->hi)) continue;
    if (s->who > GROUND_BUS) return IN_SOLID;
    in = IN_BUS;
    *up = fx_max(*up, s->hi[2] - lo[2]);
  }
  return in;
}

int body_free(int* lo, int* hi, int who, int skip){
  int up;
  return inside(lo, hi, who, skip, &up) == IN_NOTHING;
}

int body_stuck(int* lo, int* hi, int who, int skip){
  int up;
  return inside(lo, hi, who, skip, &up) == IN_SOLID;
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
static int step_height(int* lo, int* hi, int axis, int d, int climb){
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
    int top = solids[i].hi[2] - lo[2];
    if (top > need && top <= climb && overlaps(slo, shi, solids[i].lo, solids[i].hi)) need = top;
  }
  return need;
}

static void extent(struct Body* b, int* lo, int* hi){
  for (int a = 0; a < 3; a++){
    lo[a] = b->pos[a] - b->below[a];
    hi[a] = b->pos[a] + b->above[a];
  }
}

static void shift(int* lo, int* hi, int axis, int d){
  lo[axis] += d;
  hi[axis] += d;
}

void body_note(struct Body* b){
  int lo[3];
  int hi[3];
  extent(b, lo, hi);
  int k = cleft_touch(lo, hi);
  b->mouth[0] = 0;
  if (!k) return;
  b->mouth[0] = 1 + cleft[k-1].dir;
  b->mouth[1] = cleft[k-1].pos[cleft[k-1].dir >> 1];
}

void body_unstick(struct Body* b){
  int lo[3];
  int hi[3];
  int eye[3];
  int up;
  extent(b, lo, hi);
  int in = inside(lo, hi, b->who, b->skip, &up);
  if (in == IN_BUS && up <= STEP_UP){
    shift(lo, hi, 2, up);
    if (body_free(lo, hi, b->who, b->skip)) b->pos[2] += up;
  }
  if (in != IN_SOLID) return;
  if (b->mouth[0]){
    /* Up to its neck in the floor it may be further down than a metre. */
    int d = b->mouth[0] - 1;
    int a = d >> 1;
    b->pos[a] = (d & 1) ? b->mouth[1] + b->below[a] : b->mouth[1] - b->above[a];
    b->mouth[0] = 0;
    extent(b, lo, hi);
    if (!body_stuck(lo, hi, b->who, b->skip)) return;
  }
  eye[0] = b->pos[0];
  eye[1] = b->pos[1];
  eye[2] = b->pos[2] + b->ref;
  for (int alone = 0; alone < 2; alone++){
    int skip = alone ? ALL_THINGS : b->skip;
    if (alone && !body_stuck(lo, hi, b->who, skip)) return;
    for (int d = 1024; d <= ONE_M; d += 1024){
      for (int k = 0; k < 6; k++){
        int a = k >> 1;
        int step = (k & 1) ? -d : d;
        shift(lo, hi, a, step);
        eye[a] += step;
        if (body_in_room(eye) && !body_stuck(lo, hi, b->who, skip)){
          b->pos[a] += step;
          return;
        }
        shift(lo, hi, a, -step);
        eye[a] -= step;
      }
    }
  }
}

void body_move(struct Body* b){
  int d[3];
  int lo[3];
  int hi[3];
  int glo[3];
  int ghi[3];
  int big = 0;
  for (int a = 0; a < 3; a++){
    d[a] = b->vel[a];
    big = fx_max(big, fx_abs(d[a]));
  }
  /* Steps of at most 0.2 m, less than any body or cleft is thick. */
  int n = big / 13107 + 1;
  b->hit = 0;
  b->passed = 0;
  b->under = -2;
  for (int k = 0; k < n; k++){
    int step[3];
    int was[2];
    int r;
    int u;
    int eye[3];
    extent(b, lo, hi);
    for (int a = 0; a < 3; a++){
      step[a] = d[a]*(k+1)/n - d[a]*k/n;
      glo[a] = lo[a] + fx_min(step[a], 0) - 2048;
      ghi[a] = hi[a] + fx_max(step[a], 0) + 2048;
    }
    ghi[2] += b->climb;
    find_holes(lo, hi);
    gather(glo, ghi, b->who, b->skip);
    eye[0] = b->pos[0];
    eye[1] = b->pos[1];
    eye[2] = b->pos[2] + b->ref;
    if (cleft_linked()) for (int c = 0; c < 2; c++) cleft_local(&cleft[c], eye, &was[c], &r, &u);
    for (int a = 0; a < 3; a++){
      int who = -1;
      int go = sweep(lo, hi, a, step[a], &who);
      if (go != step[a] && a < 2 && b->climb){
        /* Try again from just above the step, then come down on it. */
        int none;
        int up = sweep(lo, hi, 2, step_height(lo, hi, a, step[a], b->climb), &none);
        shift(lo, hi, 2, up);
        int far = sweep(lo, hi, a, step[a], &none);
        if (fx_abs(far) > fx_abs(go) + 64){
          shift(lo, hi, a, far);
          int down = sweep(lo, hi, 2, -up, &none);
          shift(lo, hi, 2, down);
          b->pos[2] += up + down;
          b->pos[a] += far;
          if (far != step[a]) b->hit |= step[a] > 0 ? 1 << (a*2) : 2 << (a*2);
          continue;
        }
        shift(lo, hi, 2, -up);
      }
      if (go != step[a]){
        b->hit |= step[a] > 0 ? 1 << (a*2) : 2 << (a*2);
        if (a == 2 && step[a] < 0) b->under = who;
      }
      shift(lo, hi, a, go);
      b->pos[a] += go;
    }
    if (!cleft_linked()) continue;
    eye[0] = b->pos[0];
    eye[1] = b->pos[1];
    eye[2] = b->pos[2] + b->ref;
    for (int c = 0; c < 2; c++){
      int front;
      cleft_local(&cleft[c], eye, &front, &r, &u);
      if (front >= 0 || front < -HOLE_DEPTH || fx_abs(r) > CLEFT_HALF_W || fx_abs(u) > CLEFT_HALF_H) continue;
      /* It was in front a moment ago; or, behind the plane but not in the room
       * that may be there, in the hole without having come in this way. */
      if (was[c] < 0 && body_in_room(eye)) continue;
      int t[3];
      warp_point(&cleft_warp[c], eye, t);
      b->pos[0] = t[0];
      b->pos[1] = t[1];
      b->pos[2] = t[2] - b->ref;
      warp_vector(&cleft_warp[c], b->vel, t);
      b->vel[0] = t[0];
      b->vel[1] = t[1];
      b->vel[2] = t[2];
      b->passed = c + 1;
      b->hit = 0;
      body_note(b);
      return;
    }
  }
  body_note(b);
}
