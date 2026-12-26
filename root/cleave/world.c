/* One tick of the chamber: the player, what they carry, and the machinery. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "body.h"

/* Speeds are Q16 metres per tick, accelerations per tick again. */
#define WALK 5024                    /* 4.6 m/s */
#define GRAVITY 273                  /* 15 m/s^2 */
#define SKID 700                     /* braking from more than walking speed: 38 m/s^2 */
#define JUMP 6772                    /* 6.2 m/s, 1.25 m high */
#define FALL_MAX 32768               /* 30 m/s */
#define AIR_CAP 2730                 /* steering in the air stops at 2.5 m/s ... */
#define AIR_PUSH 364                 /* ... and gains 20 m/s^2 */
#define REACH 157286                 /* arm's length, 2.4 m */
#define CARRY 81920                  /* where a carried box floats, 1.25 m ahead */
#define SLACK 524288                 /* 8 m from there it is let go ... */
#define HIDDEN_LIMIT 24              /* ... or after so many ticks behind something */
#define BUS_SPEED 2048               /* 1/32 m, as far as its picture moves */
#define CATCH 45875                  /* a beam counts this far from a receiver's middle: 0.7 m */
#define SHOT_RANGE 3932160           /* 60 m */
#define DOOR_SPEED 3641              /* of 65536 per tick: 0.3 s */
#define BUTTON_SPEED 8192
#define BOX_RETURN 45                /* ticks before a lost box drops again */
#define BURN_LIMIT 45
#define LOST_LIMIT 5                 /* ticks inside a wall before that counts as an accident */
#define FOR_GOOD 3600                /* what stays pressed for a minute or more has done all it can */

struct World w;

static void cue(int c){
  if (w.ncues < MAX_CUES) w.cue[w.ncues++] = c;
}

/* A story event of the chamber, raised at most once per attempt. */
static void event(int n){
  if (n <= 0 || n >= 128) return;
  if (w.fired_events[n >> 5] & (1 << (n & 31))) return;
  w.fired_events[n >> 5] |= 1 << (n & 31);
  cue(CUE_EVENT + n);
}

/* Whether everything a thing listens to is on. No inputs count as on. */
static int driven(struct LevelEntity* d){
  for (int i = 0; i < 4; i++){
    int s = d->in[i];
    if (s > 0 && !w.was_signal[s]) return 0;
    if (s < 0 && w.was_signal[-s]) return 0;
  }
  return 1;
}

static void set_extent(struct Thing* t, int bx, int by, int bz, int ax, int ay, int az){
  t->lo[0] = t->pos[0] - bx;
  t->lo[1] = t->pos[1] - by;
  t->lo[2] = t->pos[2] - bz;
  t->hi[0] = t->pos[0] + ax;
  t->hi[1] = t->pos[1] + ay;
  t->hi[2] = t->pos[2] + az;
}

static void cube_extent(struct Thing* t){
  set_extent(t, CUBE_HALF, CUBE_HALF, CUBE_HALF, CUBE_HALF, CUBE_HALF, CUBE_HALF);
}

static void body_extent(int* lo, int* hi){
  lo[0] = w.me.pos[0] - BODY_HALF;
  lo[1] = w.me.pos[1] - BODY_HALF;
  lo[2] = w.me.pos[2];
  hi[0] = w.me.pos[0] + BODY_HALF;
  hi[1] = w.me.pos[1] + BODY_HALF;
  hi[2] = w.me.pos[2] + BODY_TALL;
}

static int touching(int* alo, int* ahi, int* blo, int* bhi){
  return alo[0] < bhi[0] && ahi[0] > blo[0] && alo[1] < bhi[1] && ahi[1] > blo[1] && alo[2] < bhi[2] && ahi[2] > blo[2];
}

/* Keep clefts from opening where a machine is fixed to the floor or a wall. */
static void take_space(struct Thing* t){
  int dir = 5;
  int half = 0;
  int lo[3];
  int hi[3];
  if (t->type == ENT_BUTTON) half = 32768;       /* the sizes are those of things.c */
  else if (t->type == ENT_PAD) half = 29491;
  else if (t->type == ENT_EMITTER || t->type == ENT_RECEIVER || t->type == ENT_BUS){
    half = t->type == ENT_BUS ? 40632 : 27525;
    dir = t->def->dir ^ 1;
  } else if (t->type != ENT_PEDESTAL && t->type != ENT_LIFT) return;
  for (int a = 0; a < 3; a++){
    int more = a == (dir >> 1) ? 0 : half;
    lo[a] = half ? t->pos[a] - more : t->lo[a];
    hi[a] = half ? t->pos[a] + more : t->hi[a];
  }
  cleft_avoid(dir, lo, hi);
}

void world_reset(void){
  int* z = (int*)&w;
  for (int i = sizeof(struct World) / 4; i > 0; i--) *z++ = 0;
  cleft_reset();
  w.me.holding = -1;
  w.me.ground = -2;
  w.me.recoil = 1000;
  w.me.tools = 3;
  w.last_buttons = -1;               /* what is held already does not count as pressed */
  for (int i = 0; i < lv->nent; i++){
    struct LevelEntity* d = &lv_ents[i];
    if (d->type == ENT_START){
      w.me.pos[0] = d->pos[0];
      w.me.pos[1] = d->pos[1];
      w.me.pos[2] = d->pos[2];
      w.me.yaw = d->p[0] * 182;                  /* degrees */
      w.me.tools = d->p[1] ? d->p[1] - 1 : 3;    /* 1 none, 2 first, 3 second, 4 both */
      continue;
    }
    if (w.nthings == MAX_THINGS) break;
    struct Thing* t = &w.thing[w.nthings++];
    t->type = d->type;
    t->def = d;
    t->ground = -2;
    for (int a = 0; a < 3; a++) t->pos[a] = d->pos[a];
    set_extent(t, d->size[0] >> 1, d->size[1] >> 1, 0, d->size[0] >> 1, d->size[1] >> 1, d->size[2]);
    if (d->type == ENT_DOOR) t->solid = 1;
    if (d->type == ENT_BUTTON){
      t->solid = 1;
      set_extent(t, 29491, 29491, 0, 29491, 29491, 6554);
    }
    if (d->type == ENT_PEDESTAL){
      t->solid = 1;
      set_extent(t, 9830, 9830, 0, 9830, 9830, 68813);
    }
    if (d->type == ENT_LIFT){
      t->solid = 1;
      set_extent(t, d->size[0] >> 1, d->size[1] >> 1, 13107, d->size[0] >> 1, d->size[1] >> 1, 0);
    }
    if (d->type == ENT_BOX){
      t->solid = 1;
      t->pos[2] += CUBE_HALF;
      t->yaw = d->p[1] * 182;
      cube_extent(t);
      if (d->p[2]){
        /* Waits for its signal before it drops the first time. */
        t->solid = 0;
        t->home = 1;
      }
    }
    take_space(t);
  }
}

static struct World stored;
static struct Cleft stored_cleft[2];

static void copy_words(void* to, void* from, int bytes){
  int* a = (int*)to;
  int* b = (int*)from;
  for (int i = bytes >> 2; i > 0; i--) *a++ = *b++;
}

void world_store(void){
  copy_words(&stored, &w, sizeof(struct World));
  copy_words(stored_cleft, cleft, 2 * sizeof(struct Cleft));
}

void world_recall(void){
  int time = w.time;
  int opened = w.opened;
  copy_words(&w, &stored, sizeof(struct World));
  w.time = time;
  w.opened = opened;
  w.ncues = 0;
  w.last_buttons = -1;               /* what is still held does not count as pressed */
  for (int a = 0; a < 3; a++) w.me.vel[a] = 0;
  cleft_recall(stored_cleft);
}

int world_safe(void){
  int below[3];
  if (!w.me.grounded || w.me.ground != -1 || w.me.burn || w.me.dead || w.done) return 0;
  below[2] = w.me.pos[2] - 64;
  for (int i = 0; i < 4; i++){
    below[0] = w.me.pos[0] + ((i & 1) ? BODY_HALF - 64 : 64 - BODY_HALF);
    below[1] = w.me.pos[1] + ((i & 2) ? BODY_HALF - 64 : 64 - BODY_HALF);
    if (body_in_room(below)) return 0;
  }
  return 1;
}

void world_facing(int* dir){
  int cp = fx_cos(w.me.pitch);
  dir[0] = fx_mul30(fx_cos(w.me.yaw), cp);
  dir[1] = fx_mul30(fx_sin(w.me.yaw), cp);
  dir[2] = fx_sin(w.me.pitch);
}

void world_camera(int* pos, int* yaw, int* pitch, int* roll){
  pos[0] = w.me.pos[0] + w.me.sag[0];
  pos[1] = w.me.pos[1] + w.me.sag[1];
  pos[2] = w.me.pos[2] + w.me.sag[2] + EYE_HIGH;
  *yaw = w.me.yaw;
  *pitch = w.me.pitch;
  *roll = w.me.roll;
  if (w.me.dead){
    /* Keel over. */
    int fall = fx_min(w.me.dead, 24);
    pos[2] -= fall * fall * (ONE_M * 9 / 8 / 576);
    *roll += fall * (48 - fall) * 14;
  }
}

/* Distance along a ray to an extent, or -1. side receives the face it enters
 * by. inv holds 1/dir in Q16, 0 where the ray does not move. */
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

void world_trace(int* from, int* dir, int reach, int skip, struct Trace* t){
  int d16[3];
  int c[3];
  int step[3];
  int next[3];
  int gain[3];
  for (int a = 0; a < 3; a++){
    d16[a] = dir[a] >> 14;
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
    int n[3];
    n[0] = c[0];
    n[1] = c[1];
    n[2] = c[2];
    n[a] += step[a];
    int box = level_cell_box(n[0], n[1], n[2]);
    if (box < 0 || lv_boxes[box].cls == CELL_GLASS){
      t->hit = 1;
      t->dist = next[a];
      t->dir = a*2 + (step[a] < 0);
      break;
    }
    c[a] = n[a];
    next[a] += gain[a];
  }
  for (int i = 0; i < w.nthings; i++){
    int lo[2][3];
    int hi[2][3];
    if (i == skip) continue;
    int n = thing_solids(i, lo, hi);
    if (w.thing[i].type == ENT_FLUSH && w.thing[i].on){
      for (int a = 0; a < 3; a++){
        lo[0][a] = w.thing[i].lo[a];
        hi[0][a] = w.thing[i].hi[a];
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
  for (int a = 0; a < 3; a++) t->pos[a] = from[a] + fx_mul16(d16[a], t->dist);
  if (t->hit == 1){
    /* Exactly on the wall. */
    int a = t->dir >> 1;
    t->pos[a] = (t->pos[a] + 32768) & ~65535;
  }
}

/* The eye without the camera's sway, which is where shots come from. */
static void eye_point(int* p){
  p[0] = w.me.pos[0];
  p[1] = w.me.pos[1];
  p[2] = w.me.pos[2] + EYE_HIGH;
}

/* Like world_trace, but if it meets an open end of the cleft it goes on behind
 * the other. Returns 1 + the end it went into, or 0. */
static int trace_through(int* from, int* dir, int reach, int skip, struct Trace* t){
  world_trace(from, dir, reach, skip, t);
  if (t->hit != 1 || !cleft_linked()) return 0;
  for (int k = 0; k < 2; k++){
    int f;
    int r;
    int u;
    int p[3];
    int v[3];
    if (cleft[k].dir != t->dir) continue;
    cleft_local(&cleft[k], t->pos, &f, &r, &u);
    if (fx_abs(f) > 64 || fx_abs(r) > CLEFT_HALF_W || fx_abs(u) > CLEFT_HALF_H) continue;
    warp_point(&cleft_warp[k], t->pos, p);
    warp_vector(&cleft_warp[k], dir, v);
    world_trace(p, v, reach - t->dist, skip, t);
    return k + 1;
  }
  return 0;
}

/* Whether a hand can do something with a thing: carry it or press it. */
static int usable(struct Thing* t){
  if (t->type == ENT_BOX) return 1;
  return t->type == ENT_PEDESTAL && !(t->on && t->def->p[0] >= FOR_GOOD);
}

/* The usable thing a hand reaches from a point along dir, also through a
 * cleft, or -1. */
static int reach_for(int* from, int* dir){
  struct Trace t;
  trace_through(from, dir, REACH, -1, &t);
  return t.hit == 2 && usable(&w.thing[t.thing]) ? t.thing : -1;
}

int world_target(void){
  int from[3];
  int dir[3];
  if (w.me.dead || w.me.holding >= 0) return -1;
  eye_point(from);
  world_facing(dir);
  int found = reach_for(from, dir);
  if (found >= 0) return found;
  /* Nothing right ahead: take what is nearest to the line of sight. */
  int best = 55000;                              /* cosine, Q16: 33 degrees */
  for (int i = 0; i < w.nthings; i++){
    struct Thing* t = &w.thing[i];
    int v[3];
    int d[3];
    if (!usable(t) || !t->solid) continue;
    for (int a = 0; a < 3; a++) v[a] = (t->lo[a] + t->hi[a]) / 2 - from[a];
    if (t->type == ENT_PEDESTAL) v[2] = t->hi[2] - 6554 - from[2];
    int far = fx_max(fx_max(fx_abs(v[0]), fx_abs(v[1])), fx_abs(v[2]));
    if (far > REACH) continue;
    int len = fx_isqrt((v[0] >> 4)*(v[0] >> 4) + (v[1] >> 4)*(v[1] >> 4) + (v[2] >> 4)*(v[2] >> 4)) << 4;
    if (len < 1024 || len > REACH) continue;
    for (int a = 0; a < 3; a++) d[a] = fx_div16(v[a], len) << 14;
    int c = (MULH(d[0], dir[0]) + MULH(d[1], dir[1]) + MULH(d[2], dir[2])) >> 12;
    if (c > best && reach_for(from, d) == i){
      best = c;
      found = i;
    }
  }
  return found;
}

/* The direction a cleft's top points when it opens on side dir of a wall. */
static int cleft_top(int dir){
  if ((dir >> 1) != 2) return 4;
  int yaw = (w.me.yaw + 8192) & 65535;
  int q = yaw >> 14;                             /* +x, +y, -x, -y */
  return q == 0 ? 0 : (q == 1 ? 2 : (q == 2 ? 1 : 3));
}

int world_can_open(void){
  int from[3];
  int dir[3];
  struct Trace t;
  int can = 0;
  if (!w.me.tools || w.me.dead) return 0;
  eye_point(from);
  world_facing(dir);
  world_trace(from, dir, SHOT_RANGE, w.me.holding, &t);
  if (t.hit != 1) return 0;
  for (int k = 0; k < 2; k++){
    if (!(w.me.tools & (1 << k)) || (cleft[k].open && cleft[k].fixed)) continue;
    if (cleft_fits(k, t.pos, t.dir, cleft_top(t.dir))) can |= 1 << k;
  }
  return can;
}

static void fire(int which){
  int from[3];
  int dir[3];
  struct Trace t;
  if (!(w.me.tools & (1 << which))) return;
  if (cleft[which].open && cleft[which].fixed) return;
  w.me.recoil = 0;
  w.me.last_fired = which;
  cue(which ? CUE_FIRE1 : CUE_FIRE0);
  eye_point(from);
  world_facing(dir);
  world_trace(from, dir, SHOT_RANGE, w.me.holding, &t);
  for (int a = 0; a < 3; a++) w.shot[a] = t.pos[a];
  w.shot_dir = t.dir ^ 1;
  if (t.hit == 1 && cleft_place(which, t.pos, t.dir, cleft_top(t.dir))){
    w.opened++;
    cue(CUE_OPEN);
  } else {
    cue(CUE_FIZZLE);
  }
}

static void die(int cause){
  if (w.me.dead || w.done) return;
  w.me.dead = 1;
  w.me.cause = cause;
  w.me.holding = -1;
  cue(CUE_DIE);
}

/* Send a box back to where it is dropped from. */
static void dissolve(int i){
  struct Thing* t = &w.thing[i];
  if (t->home) return;
  if (w.me.holding == i) w.me.holding = -1;
  t->solid = 0;
  t->home = BOX_RETURN;
  cue(CUE_GONE);
}

/* Turn the player's angles into those seen through a cleft. */
static void turn_view(int which){
  struct Eye e;
  int m[3][3];
  int up0[3];
  scene_eye(&e, 0, 0, 0, w.me.yaw, w.me.pitch, w.me.roll);
  for (int r = 0; r < 3; r++) warp_vector(&cleft_warp[which], e.m[r], m[r]);
  int fx = m[2][0] >> 15;
  int fy = m[2][1] >> 15;
  int flat = fx_isqrt(fx*fx + fy*fy);
  w.me.pitch = fx_atan2(m[2][2] >> 15, flat);
  if (w.me.pitch > 32768) w.me.pitch -= 65536;
  if (flat < 1000){
    /* Straight up or down: the top of the picture gives the heading. */
    int s = m[2][2] < 0 ? -1 : 1;
    w.me.yaw = fx_atan2(s * (m[1][1] >> 15), s * (m[1][0] >> 15));
    w.me.roll = 0;
    return;
  }
  w.me.yaw = fx_atan2(fy, fx);
  int sy = fx_sin(w.me.yaw);
  int cy = fx_cos(w.me.yaw);
  int sp = fx_sin(w.me.pitch);
  up0[0] = fx_mul30(cy, sp);
  up0[1] = fx_mul30(sy, sp);
  up0[2] = -fx_cos(w.me.pitch);
  int c = fx_mul30(m[0][0], sy) - fx_mul30(m[0][1], cy);
  int s = fx_mul30(m[0][0], up0[0]) + fx_mul30(m[0][1], up0[1]) + fx_mul30(m[0][2], up0[2]);
  w.me.roll = fx_atan2(s, c);
  if (w.me.roll > 32768) w.me.roll -= 65536;
}

/* After passing through a cleft: stand the body upright wherever it fits, or
 * if things are in its way everywhere, wherever the walls let it, without
 * moving the camera; the difference becomes sag and fades out. */
static void settle(int which){
  int lo[3];
  int hi[3];
  int eye[3];
  struct Cleft* to = &cleft[1 - which];
  int out = to->dir ^ 1;                         /* direction out of the wall */
  int a = out >> 1;
  int plane = to->pos[a];
  eye[0] = w.me.pos[0];
  eye[1] = w.me.pos[1];
  eye[2] = w.me.pos[2] + EYE_HIGH;
  if (out == 4){
    /* Out of a floor. The eye is at the plane now and the feet will be, as if
     * they had come up all the way: that costs its share of the speed, or
     * whoever falls from floor to floor would rise higher every time. */
    int left = w.me.vel[2] * w.me.vel[2] - 2 * GRAVITY * EYE_HIGH;
    w.me.pos[2] = plane;
    w.me.vel[2] = left > 0 ? fx_isqrt(left) : 0;
    if (w.me.vel[2] < 5461) w.me.vel[2] = 5461;  /* 5 m/s: enough to step off */
  }
  if (out == 5) w.me.pos[2] = plane - BODY_TALL - 64;
  int found = 0;
  for (int round = 0; round < 4 && !found; round++){
    int push = round & 1;                        /* clear of the plane */
    int skip = round < 2 ? w.me.holding : ALL_THINGS;
    for (int d = 0; d <= 163840 && !found; d += 2048){
      for (int k = 0; k < 2 && !found; k++){
        body_extent(lo, hi);
        int dz = k ? -d : d;
        lo[2] += dz;
        hi[2] += dz;
        if (push && a != 2){
          int at = (out & 1) ? plane - BODY_HALF - 64 : plane + BODY_HALF + 64;
          lo[a] = at - BODY_HALF;
          hi[a] = at + BODY_HALF;
        }
        if (body_free(lo, hi, -1, skip)){
          found = 1;
          w.me.pos[2] += dz;
          if (push && a != 2) w.me.pos[a] = (lo[a] + hi[a]) >> 1;
        }
      }
    }
  }
  w.me.sag[0] = eye[0] - w.me.pos[0];
  w.me.sag[1] = eye[1] - w.me.pos[1];
  w.me.sag[2] = eye[2] - w.me.pos[2] - EYE_HIGH;
}

/* Keep someone who walks at a cleft from catching on its rim, and draw in
 * someone who drops towards one in the floor: from a small height only if they
 * do not steer, from a great one in any case. */
static void funnel(int steering){
  int eye[3];
  if (!cleft_linked()) return;
  eye_point(eye);
  for (int k = 0; k < 2; k++){
    struct Cleft* c = &cleft[k];
    int front;
    int r;
    int u;
    cleft_local(c, eye, &front, &r, &u);
    int into = -w.me.vel[c->dir >> 1];
    if (c->dir & 1) into = -into;
    into = -into;                                /* speed towards the wall */
    int side = c->right >> 1;
    if (side == 2) side = c->up >> 1;
    if ((c->dir >> 1) == 2){
      if (front < 0 || front > 10*ONE_M || into < (steering ? 8000 : 4000)) continue;
      if (fx_abs(r) > 114688 || fx_abs(u) > 163840) continue;
      int ar = c->right >> 1;
      int au = c->up >> 1;
      /* Someone thrown across it is only passing by. */
      if (fx_abs(w.me.vel[ar]) > 7000 || fx_abs(w.me.vel[au]) > 7000) continue;
      int dr = w.me.pos[ar] - c->pos[ar];
      int du = w.me.pos[au] - c->pos[au];
      w.me.vel[ar] += fx_clamp(-dr / 12 - w.me.vel[ar], -500, 500);
      w.me.vel[au] += fx_clamp(-du / 12 - w.me.vel[au], -500, 500);
      continue;
    }
    if (front < 0 || front > BODY_HALF + 6554 || into < 200) continue;
    if (fx_abs(r) > 42598 || fx_abs(u) > CLEFT_HALF_H) continue;
    int d = w.me.pos[side] - c->pos[side];
    int slack = CLEFT_HALF_W - BODY_HALF - 1024;
    if (d > slack) w.me.vel[side] -= fx_min(d - slack, 2600);
    if (d < -slack) w.me.vel[side] += fx_min(-slack - d, 2600);
  }
}

/* What the ground does to whoever stands on it: a bus moves them along. v is
 * its speed on the x and y axes. */
static void ground_speed(int ground, int* v){
  int d = GROUND_BUS - ground;
  v[0] = 0;
  v[1] = 0;
  if (d >= 0 && d < 4) v[d >> 1] = (d & 1) ? -BUS_SPEED : BUS_SPEED;
}

/* Walking, jumping, falling, and going through clefts. */
static void move_player(struct Input* in){
  struct Player* p = &w.me;
  int wish[2];
  int belt[2];
  int sy = fx_sin(p->yaw) >> 14;
  int cy = fx_cos(p->yaw) >> 14;
  int f = ((in->buttons & IN_FORWARD) != 0) - ((in->buttons & IN_BACK) != 0);
  int r = ((in->buttons & IN_RIGHT) != 0) - ((in->buttons & IN_LEFT) != 0);
  int speed = f && r ? 46341 : ONE_M;            /* diagonals are not faster */
  wish[0] = fx_mul16(cy*f + sy*r, speed);        /* Q16 unit vector, or 0 */
  wish[1] = fx_mul16(sy*f - cy*r, speed);
  ground_speed(p->grounded ? p->ground : -1, belt);
  if (p->grounded){
    for (int a = 0; a < 2; a++){
      int want = fx_mul16(wish[a], WALK) + belt[a];
      int change = (want - p->vel[a]) * 7 / 32;
      /* Someone who lands at speed skids. */
      if (fx_abs(p->vel[a] - belt[a]) > WALK) change = fx_clamp(change, -SKID, SKID);
      p->vel[a] += change;
      if (!f && !r && fx_abs(p->vel[a] - belt[a]) < 40) p->vel[a] = belt[a];
    }
    if (in->buttons & IN_JUMP){
      p->vel[2] = JUMP;
      p->grounded = 0;
      cue(CUE_JUMP);
    }
  } else if ((f || r) && !p->thrown){
    int along = fx_mul16(p->vel[0], wish[0]) + fx_mul16(p->vel[1], wish[1]);
    int add = fx_min(AIR_CAP - along, AIR_PUSH);
    if (add > 0){
      p->vel[0] += fx_mul16(wish[0], add);
      p->vel[1] += fx_mul16(wish[1], add);
    }
  }
  p->vel[2] -= GRAVITY;
  for (int a = 0; a < 3; a++) p->vel[a] = fx_clamp(p->vel[a], -FALL_MAX, FALL_MAX);
  funnel(f || r);

  struct Body b;
  b.pos = p->pos;
  b.vel = p->vel;
  b.below[0] = BODY_HALF;
  b.below[1] = BODY_HALF;
  b.below[2] = 0;
  b.above[0] = BODY_HALF;
  b.above[1] = BODY_HALF;
  b.above[2] = BODY_TALL;
  b.ref = EYE_HIGH;
  b.who = -1;
  b.mouth = p->mouth;
  b.skip = p->holding;
  b.climb = p->grounded ? STEP_UP : 0;
  for (int a = 0; a < 3; a++) p->sag[a] += p->pos[a];
  body_unstick(&b);
  for (int a = 0; a < 3; a++) p->sag[a] -= p->pos[a];
  int falling = p->vel[2];
  int from_z = p->pos[2];
  int was_grounded = p->grounded;
  body_move(&b);
  if (p->thrown > 0) p->thrown--;
  if (b.passed){
    int which = b.passed - 1;
    p->thrown = 0;
    turn_view(which);
    int t[3];
    warp_vector(&cleft_warp[which], p->sag, t);
    settle(which);
    body_note(&b);
    p->grounded = 0;
    p->ground = -2;
    w.warps++;
    cue(CUE_WARP);
    return;
  }
  for (int a = 0; a < 2; a++) if (b.hit & (3 << (a*2))) p->vel[a] = 0;
  if (b.hit & 48) p->vel[2] = 0;
  int landed = (b.hit & 32) != 0;
  if (!landed && was_grounded && p->vel[2] <= 0){
    /* Walking down a step: stay on the ground if it is close. */
    int lo[3];
    int hi[3];
    body_extent(lo, hi);
    lo[2] -= STEP_UP;
    if (!body_free(lo, hi, -1, p->holding)){
      int down[3];
      int still[3];
      down[0] = 0;
      down[1] = 0;
      down[2] = -STEP_UP;
      still[0] = p->vel[0];
      still[1] = p->vel[1];
      b.vel = down;
      b.climb = 0;
      body_move(&b);
      p->vel[0] = still[0];
      p->vel[1] = still[1];
      p->vel[2] = 0;
      if (b.passed){
        turn_view(b.passed - 1);
        settle(b.passed - 1);
        body_note(&b);
        p->grounded = 0;
        cue(CUE_WARP);
        return;
      }
      landed = 1;
    }
  }
  if (p->grounded || landed){
    /* Steps up and down are smoothed for the camera. */
    int rise = p->pos[2] - from_z;
    if (was_grounded && landed && fx_abs(rise) > 1000) p->sag[2] -= rise;
  }
  p->ground = landed ? b.under : -2;
  if (landed){
    if (!p->grounded && falling < -3000){
      cue(CUE_LAND);
      p->sag[2] += fx_max(falling * 2, -20000);
    }
    p->grounded = 1;
    p->air_ticks = 0;
    p->thrown = 0;
    /* Steps are taken by walking, not by being moved or held up. */
    int go[2];
    for (int a = 0; a < 2; a++) go[a] = fx_min(fx_abs(p->vel[a]), fx_abs(p->vel[a] - belt[a]));
    int run = fx_max(go[0], go[1]) + (fx_min(go[0], go[1]) >> 1);
    int before = p->stride / 131072;
    p->stride += run;
    if (p->stride / 131072 != before) cue(CUE_STEP);
  } else {
    p->grounded = 0;
    p->air_ticks++;
  }
}

/* Let the camera drift back to where it belongs. */
static void ease_view(void){
  struct Player* p = &w.me;
  for (int a = 0; a < 3; a++){
    p->sag[a] -= p->sag[a] / 7;
    if (fx_abs(p->sag[a]) < 40) p->sag[a] = 0;
  }
  p->roll -= p->roll / 9;
  if (fx_abs(p->roll) < 30) p->roll = 0;
}

/* Move point p, which lies behind the plane of a cleft, sideways so far that a
 * box on its way there fits through the opening. */
static void aim_through(struct Cleft* c, int* p){
  int front;
  int r;
  int u;
  cleft_local(c, p, &front, &r, &u);
  int dr = fx_clamp(r, CUBE_HALF + 1024 - CLEFT_HALF_W, CLEFT_HALF_W - CUBE_HALF - 1024) - r;
  int du = fx_clamp(u, CUBE_HALF + 1024 - CLEFT_HALF_H, CLEFT_HALF_H - CUBE_HALF - 1024) - u;
  p[c->right >> 1] += (c->right & 1) ? -dr : dr;
  p[c->up >> 1] += (c->up & 1) ? -du : du;
}

/* Whether nothing is between the eye and the box in the player's hands, seen
 * either straight or through one of the ends. */
static int box_in_sight(int i){
  int from[3];
  eye_point(from);
  for (int k = 0; k < (cleft_linked() ? 3 : 1); k++){
    struct Trace t;
    int p[3];
    int d[3];
    for (int a = 0; a < 3; a++) p[a] = w.thing[i].pos[a];
    /* Where it seems to be, behind end k - 1. */
    if (k) warp_point(&cleft_warp[2 - k], w.thing[i].pos, p);
    for (int a = 0; a < 3; a++) d[a] = (p[a] - from[a]) >> 6;
    int far = fx_max(fx_max(fx_abs(d[0]), fx_abs(d[1])), fx_abs(d[2]));
    if (far > 2 * SLACK >> 6) continue;
    int len = fx_isqrt(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]) << 6;
    if (len < 1024) return 1;
    for (int a = 0; a < 3; a++) d[a] = fx_div16(d[a] << 6, len) << 14;
    if (trace_through(from, d, len, i, &t) == k && !t.hit) return 1;
  }
  return 0;
}

/* The box in the player's hands floats ahead of them, also when "ahead" is on
 * the far side of a cleft. They lose it if they leave it behind something. */
static void carry(void){
  struct Player* p = &w.me;
  struct Thing* t = &w.thing[p->holding];
  int want[3];
  int dir[3];
  int best = 0;
  int bestd = 2147483647;
  int cand[3][3];
  eye_point(want);
  world_facing(dir);
  int down = dir[2];
  /* Looking far down would push the box into the feet. */
  if (down < -644245094) down = -644245094;
  want[0] += fx_mul30(CARRY, dir[0]);
  want[1] += fx_mul30(CARRY, dir[1]);
  want[2] += fx_mul30(CARRY, down) - 6554;
  int n = 1;
  for (int a = 0; a < 3; a++) cand[0][a] = want[a];
  if (cleft_linked()){
    warp_point(&cleft_warp[0], want, cand[1]);
    warp_point(&cleft_warp[1], want, cand[2]);
    n = 3;
  }
  for (int k = 0; k < n; k++){
    int d = 0;
    for (int a = 0; a < 3; a++) d += fx_abs(cand[k][a] - t->pos[a]);
    if (d < bestd){
      bestd = d;
      best = k;
    }
  }
  if (best) aim_through(&cleft[2 - best], cand[best]);
  for (int a = 0; a < 3; a++) t->vel[a] = fx_clamp((cand[best][a] - t->pos[a]) * 3 / 8, -13107, 13107);
  p->hidden = box_in_sight(p->holding) ? 0 : p->hidden + 1;
  if (bestd > SLACK || p->hidden > HIDDEN_LIMIT || p->ground == p->holding){
    p->holding = -1;
    cue(CUE_DROP);
    return;
  }
  if (best == 0) t->yaw = p->yaw;
}

static void use(void){
  struct Player* p = &w.me;
  if (p->holding >= 0){
    struct Thing* t = &w.thing[p->holding];
    /* Put down square to the walls, so that a prism aims along the grid. */
    t->yaw = (t->yaw + 8192) & 49152;
    for (int a = 0; a < 3; a++) t->vel[a] = t->vel[a] / 4 + p->vel[a] / 2;
    p->holding = -1;
    cue(CUE_DROP);
    return;
  }
  int i = world_target();
  if (i < 0){
    cue(CUE_DENIED);
    return;
  }
  struct Thing* t = &w.thing[i];
  if (t->type == ENT_BOX){
    p->holding = i;
    p->hidden = 0;
    cue(CUE_GRAB);
  } else {
    t->on = 1;
    t->timer = t->def->p[0] ? t->def->p[0] : 60;
    cue(CUE_BUTTON_ON);
  }
}

static void move_box(int i){
  struct Thing* t = &w.thing[i];
  if (t->home){
    /* Gone: count down, then drop from the place it started. */
    if (!driven(t->def)) return;
    if (--t->home) return;
    for (int a = 0; a < 3; a++){
      t->pos[a] = t->def->pos[a];
      t->vel[a] = 0;
    }
    t->pos[2] += CUBE_HALF;
    t->yaw = t->def->p[1] * 182;
    t->solid = 1;
    t->ground = -2;
    t->mouth[0] = 0;
    t->lost = 0;
    cube_extent(t);
    return;
  }
  int held = w.me.holding == i;
  if (held) carry();
  else {
    if (t->ground != -2){
      int belt[2];
      ground_speed(t->ground, belt);
      for (int a = 0; a < 2; a++){
        int left = belt[a] - t->vel[a];
        /* The last bit at once: a fifth of it is nothing, and it would creep on. */
        t->vel[a] = fx_abs(left) < 5 ? belt[a] : t->vel[a] + left / 5;
      }
    }
    t->vel[2] = fx_max(t->vel[2] - GRAVITY, -FALL_MAX);
  }
  struct Body b;
  b.pos = t->pos;
  b.vel = t->vel;
  for (int a = 0; a < 3; a++){
    b.below[a] = CUBE_HALF;
    b.above[a] = CUBE_HALF;
  }
  b.ref = 0;
  b.who = i;
  b.mouth = t->mouth;
  b.skip = -1;
  b.climb = 0;
  body_unstick(&b);
  int falling = t->vel[2];
  body_move(&b);
  if (b.passed) t->yaw = (t->yaw + (cleft_turn(b.passed - 1, 0) == 2 ? 16384 : 0)) & 65535;
  for (int a = 0; a < 3; a++) if (b.hit & (3 << (a*2))) t->vel[a] = 0;
  t->ground = (b.hit & 32) ? b.under : -2;
  if ((b.hit & 32) && falling < -4000 && !held) cue(CUE_THUD);
  cube_extent(t);
  /* The bottom of a pit takes boxes too. */
  if (t->ground == -1){
    int below = t->pos[2] - CUBE_HALF - 64;
    int c = below >> 16;
    if (level_cell_box(t->pos[0] >> 16, t->pos[1] >> 16, c) < 0 &&
        level_wall_mat(t->pos[0] >> 16, t->pos[1] >> 16, c + 1, 5) == MAT_VOID) dissolve(i);
  }
  t->lost = body_in_room(t->pos) ? 0 : t->lost + 1;
  if (t->lost > LOST_LIMIT) dissolve(i);
}

/* Whether the player or a box is inside an extent. */
static int occupied(int* lo, int* hi){
  int blo[3];
  int bhi[3];
  body_extent(blo, bhi);
  if (!w.me.dead && touching(lo, hi, blo, bhi)) return 1;
  for (int i = 0; i < w.nthings; i++){
    struct Thing* t = &w.thing[i];
    if (t->type == ENT_BOX && t->solid && touching(lo, hi, t->lo, t->hi)) return 1;
  }
  return 0;
}

static void approach(int* v, int target, int step){
  if (*v < target) *v = fx_min(*v + step, target);
  else *v = fx_max(*v - step, target);
}

/* Whether a lift at lo..hi would be in somebody who does not stand on it. */
static int in_the_way(int i, int* lo, int* hi){
  int blo[3];
  int bhi[3];
  body_extent(blo, bhi);
  if (!w.me.dead && w.me.ground != i && touching(lo, hi, blo, bhi)) return 1;
  for (int k = 0; k < w.nthings; k++){
    struct Thing* t = &w.thing[k];
    if (t->type == ENT_BOX && t->solid && t->ground != i && touching(lo, hi, t->lo, t->hi)) return 1;
  }
  return 0;
}

/* Move a lift, and whoever stands on it along with it. It waits for those who
 * are below. */
static void move_lift(int i){
  struct Thing* t = &w.thing[i];
  struct LevelEntity* d = t->def;
  int go[3];
  int goal = driven(d) ? 65536 : 0;
  int len = 0;
  for (int a = 0; a < 3; a++) len = fx_max(len, fx_abs(d->p[a] - d->pos[a]));
  int speed = d->p[3] ? d->p[3] : 2*ONE_M;       /* metres per second */
  int step = fx_max(fx_div16(speed / TICKS, fx_max(len, 1)), 1);
  if (d->p[4]){
    /* Shuttles back and forth while driven, resting p4 ticks at each end. */
    if (goal == 0) goal = t->phase;
    else if (t->timer > 0){
      t->timer--;
      goal = t->phase;
    } else {
      goal = t->on ? 0 : 65536;
      if (t->phase == goal){
        t->on = 1 - t->on;
        t->timer = d->p[4];
      }
    }
  }
  /* Ease in and out: 3p^2 - 2p^3. */
  int p = t->phase;
  approach(&p, goal, step);
  int p2 = fx_mul16(p, p);
  int s = 3*p2 - 2*fx_mul16(p2, p);
  int lo[3];
  int hi[3];
  for (int a = 0; a < 3; a++){
    go[a] = d->pos[a] + fx_mul16(d->p[a] - d->pos[a], s) - t->pos[a];
    lo[a] = t->lo[a] + go[a];
    hi[a] = t->hi[a] + go[a];
  }
  int still = !go[0] && !go[1] && !go[2];
  if (!still && in_the_way(i, lo, hi)) return;
  t->phase = p;
  if (still) return;
  for (int a = 0; a < 3; a++){
    t->pos[a] += go[a];
    t->lo[a] = lo[a];
    t->hi[a] = hi[a];
  }
  if (w.me.ground == i && !w.me.dead) for (int a = 0; a < 3; a++) w.me.pos[a] += go[a];
  for (int k = 0; k < w.nthings; k++){
    struct Thing* o = &w.thing[k];
    if (o->type != ENT_BOX || o->ground != i || w.me.holding == k || !o->solid) continue;
    for (int a = 0; a < 3; a++) o->pos[a] += go[a];
    cube_extent(o);
  }
}

/* Send a beam or a bus along an axis from p, through clefts and prisms, until
 * something stops it. */
static void cast_beam(int source, int kind, int* p, int dir, int flat){
  int at[3];
  int skip = source;
  int prisms = 0;
  for (int a = 0; a < 3; a++) at[a] = p[a];
  for (int leg = 0; leg < 10 && w.nbeams < MAX_BEAMS; leg++){
    struct Trace t;
    int v[3];
    v[0] = 0;
    v[1] = 0;
    v[2] = 0;
    v[dir >> 1] = (dir & 1) ? -UNIT30 : UNIT30;
    /* A bus is a plate below its axis: a box on top of it does not stop it. */
    int sink = kind == ENT_BUS ? ((flat & 1) ? 1638 : -1638) : 0;
    at[flat >> 1] += sink;
    world_trace(at, v, SHOT_RANGE, skip, &t);
    at[flat >> 1] -= sink;
    t.pos[flat >> 1] -= sink;
    struct Beam* b = &w.beam[w.nbeams++];
    b->kind = kind;
    b->dir = dir;
    b->flat = flat;
    for (int a = 0; a < 3; a++){
      b->from[a] = at[a];
      b->to[a] = t.pos[a];
    }
    if (kind == ENT_EMITTER){
      /* A body in the way is hurt but does not stop it. */
      int lo[3];
      int hi[3];
      int plo[3];
      int phi[3];
      for (int a = 0; a < 3; a++){
        lo[a] = fx_min(at[a], t.pos[a]) - 2048;
        hi[a] = fx_max(at[a], t.pos[a]) + 2048;
      }
      body_extent(plo, phi);
      if (touching(lo, hi, plo, phi)) w.me.burn += 3;
    }
    if (t.hit == 2 && kind == ENT_EMITTER){
      struct Thing* o = &w.thing[t.thing];
      if (o->type == ENT_BOX && o->def->p[0] == 1 && prisms < 4){
        /* A prism sends it out along the way it points. */
        prisms++;
        int q = ((o->yaw + 8192) & 65535) >> 14;
        dir = q == 0 ? 0 : (q == 1 ? 2 : (q == 2 ? 1 : 3));
        for (int a = 0; a < 3; a++) at[a] = o->pos[a];
        skip = t.thing;
        o->on = 2;
        continue;
      }
      return;
    }
    if (t.hit != 1) return;
    int next = 0;
    if (cleft_linked()) for (int k = 0; k < 2 && !next; k++){
      int f;
      int r;
      int u;
      if (cleft[k].dir != t.dir) continue;
      cleft_local(&cleft[k], t.pos, &f, &r, &u);
      if (fx_abs(f) > 64 || fx_abs(r) > CLEFT_HALF_W || fx_abs(u) > CLEFT_HALF_H) continue;
      warp_point(&cleft_warp[k], t.pos, at);
      dir = cleft_turn(k, dir);
      flat = cleft_turn(k, flat);
      next = 1;
    }
    if (next){
      skip = -1;
      continue;
    }
    /* Ends on a wall: does a receiver sit there? */
    for (int i = 0; i < w.nthings; i++){
      struct Thing* o = &w.thing[i];
      if (o->type != ENT_RECEIVER || kind != ENT_EMITTER) continue;
      if ((o->def->dir ^ 1) != t.dir) continue;
      int d = 0;
      for (int a = 0; a < 3; a++) d = fx_max(d, fx_abs(o->pos[a] - t.pos[a]));
      if (d < CATCH) o->timer = 2;
    }
    return;
  }
}

/* Work every machine once. Signals written now are read next tick. */
static void run_things(void){
  int plo[3];
  int phi[3];
  body_extent(plo, phi);
  w.nbeams = 0;
  for (int i = 0; i < w.nthings; i++){
    struct Thing* t = &w.thing[i];
    struct LevelEntity* d = t->def;
    int was = t->on;
    if (t->type == ENT_BOX){
      move_box(i);
      if (t->on > 0) t->on--;
    } else if (t->type == ENT_DOOR){
      int want = driven(d);
      if (want != was){
        t->on = want;
        cue(CUE_DOOR);
        if (want) event(d->event);
      }
      if (!t->on && t->phase > 0 && occupied(t->lo, t->hi)) want = 1;
      approach(&t->phase, want ? 65536 : 0, DOOR_SPEED);
      if (d->id) w.signal[d->id] = t->phase == 65536;
    } else if (t->type == ENT_BUTTON){
      /* Whatever rests on the plate presses it, however little of it. */
      int lo[3];
      int hi[3];
      for (int a = 0; a < 3; a++){
        lo[a] = t->pos[a] - (a == 2 ? 0 : 28836);
        hi[a] = t->pos[a] + (a == 2 ? 14746 : 28836);
      }
      t->on = occupied(lo, hi);
      if (t->on != was) cue(t->on ? CUE_BUTTON_ON : CUE_BUTTON_OFF);
      if (t->on) event(d->event);
      approach(&t->phase, t->on ? 65536 : 0, BUTTON_SPEED);
      t->hi[2] = t->pos[2] + 6554 - fx_mul16(4588, t->phase);
      if (d->id) w.signal[d->id] |= t->on;
    } else if (t->type == ENT_PEDESTAL){
      if (t->on){
        if (--t->timer <= 0){
          t->on = 0;
          cue(CUE_BUTTON_OFF);
        } else if (d->p[0] < FOR_GOOD && t->timer % (t->timer < 120 ? 15 : 30) == 0) cue(CUE_TICK);
        event(d->event);
      }
      approach(&t->phase, t->on ? 65536 : 0, BUTTON_SPEED);
      if (d->id) w.signal[d->id] |= t->on;
    } else if (t->type == ENT_FLUSH){
      int any = 0;
      t->on = driven(d);
      if (t->on && touching(t->lo, t->hi, plo, phi) && !w.me.dead){
        for (int k = 0; k < 2; k++) if (cleft[k].open && !cleft[k].fixed){
          cleft_close(k);
          any = 1;
        }
        if (any) cue(CUE_FLUSH);
      }
      if (t->on) for (int k = 0; k < w.nthings; k++){
        struct Thing* o = &w.thing[k];
        if (o->type != ENT_BOX || !o->solid || !touching(t->lo, t->hi, o->lo, o->hi)) continue;
        dissolve(k);
        any = 1;
      }
      if (any) event(d->event);
    } else if (t->type == ENT_EMITTER || t->type == ENT_BUS){
      t->on = driven(d);
      if (t->on != was && t->type == ENT_BUS) cue(CUE_DOOR);
      if (t->on) cast_beam(i, t->type, t->pos, d->dir, 4);
    } else if (t->type == ENT_RECEIVER){
      t->on = t->timer > 0;
      if (t->timer > 0) t->timer--;
      if (t->on != was) cue(t->on ? CUE_LIT : CUE_UNLIT);
      if (t->on) event(d->event);
      if (d->id) w.signal[d->id] |= t->on;
    } else if (t->type == ENT_LIFT){
      move_lift(i);
    } else if (t->type == ENT_PAD){
      t->on = driven(d);
      if (t->timer > 0) t->timer--;
      if (!t->on) continue;
      int lo[3];
      int hi[3];
      for (int a = 0; a < 3; a++){
        lo[a] = t->pos[a] - (a == 2 ? 0 : 29491);
        hi[a] = t->pos[a] + (a == 2 ? 9830 : 29491);
      }
      /* Speed that lands on the target after p3 ticks of flight. */
      int n = d->p[3] ? d->p[3] : 70;
      if (touching(lo, hi, plo, phi) && !w.me.dead && w.me.vel[2] <= 0){
        for (int a = 0; a < 3; a++) w.me.vel[a] = (d->p[a] - w.me.pos[a]) / n;
        w.me.vel[2] += GRAVITY * (n + 1) / 2;
        w.me.grounded = 0;
        w.me.thrown = n;
        w.me.pos[2] += 2048;
        t->timer = 20;
        cue(CUE_PAD);
        event(d->event);
      }
      for (int k = 0; k < w.nthings; k++){
        struct Thing* o = &w.thing[k];
        if (o->type != ENT_BOX || !o->solid || w.me.holding == k || o->ground == -2) continue;
        if (!touching(lo, hi, o->lo, o->hi)) continue;
        for (int a = 0; a < 3; a++) o->vel[a] = (d->p[a] - o->pos[a]) / n;
        o->vel[2] = (d->p[2] + CUBE_HALF - o->pos[2]) / n + GRAVITY * (n + 1) / 2;
        o->pos[2] += 2048;
        o->ground = -2;
        t->timer = 20;
        cue(CUE_PAD);
      }
    } else if (t->type == ENT_TRIGGER){
      int in = touching(t->lo, t->hi, plo, phi) && !w.me.dead && driven(d);
      if (in){
        event(d->event);
        t->on = 1;
      } else if (!d->p[0]) t->on = 0;            /* p0: stays on once entered */
      if (d->id) w.signal[d->id] |= t->on;
    } else if (t->type == ENT_CLEFT){
      t->on = driven(d);
      int k = d->p[0];
      if (t->on && !was){
        cleft_force(k, d->pos, d->dir, (d->dir >> 1) == 2 ? d->p[1] : 4);
        cleft[k].fixed = !d->p[2];                 /* p2: the player may move it */
        if (w.time > 1) cue(CUE_OPEN);
      } else if (!t->on && was && cleft[k].fixed){
        cleft_close(k);
        cue(CUE_FLUSH);
      }
    } else if (t->type == ENT_TOOL){
      int near = 0;
      for (int a = 0; a < 3; a++) near = fx_max(near, fx_abs(w.me.pos[a] - t->pos[a]));
      if (near < 65536 && !w.me.dead){
        w.me.tools |= d->p[0] ? d->p[0] : 3;
        t->type = ENT_NONE;
        cue(CUE_TOOL);
        event(d->event);
      }
    } else if (t->type == ENT_GATE){
      /* p0: 0 and, 1 stays on once set, 2 or, 3 on after p1 ticks, 4 clock,
       * 5 counts how many are on. */
      int in = driven(d);
      if (d->p[0] == 1) in |= was;
      if (d->p[0] == 2){
        in = 0;
        for (int k = 0; k < 4; k++) if (d->in[k] > 0) in |= w.was_signal[d->in[k]];
      }
      if (d->p[0] == 5){
        in = 0;
        for (int k = 0; k < 4; k++) if (d->in[k] > 0) in += w.was_signal[d->in[k]] != 0;
      }
      if (d->p[0] == 3){
        t->timer = in ? fx_min(t->timer + 1, d->p[1]) : 0;
        in = in && t->timer >= d->p[1];
      }
      if (d->p[0] == 4) in = in && (w.time + d->p[3]) % d->p[1] < d->p[2];
      t->on = in;
      if (in && !was) event(d->event);
      if (d->id) w.signal[d->id] |= in;
    } else if (t->type == ENT_EXIT){
      /* p0: reached by its signals, not by walking into it. */
      if ((d->p[0] ? driven(d) : touching(t->lo, t->hi, plo, phi)) && !w.me.dead && !w.done){
        w.done = 1;
        cue(CUE_DONE);
        event(d->event);
      }
    }
  }
}

/* The floor of a pit is memory nobody mapped. */
static void check_ground(void){
  if (w.me.ground != -1 || !w.me.grounded) return;
  int c = (w.me.pos[2] - 64) >> 16;
  int x = w.me.pos[0] >> 16;
  int y = w.me.pos[1] >> 16;
  if (level_cell_box(x, y, c) < 0 && level_wall_mat(x, y, c + 1, 5) == MAT_VOID) die(DEATH_VOID);
}

/* Nobody can get into a wall, as far as anybody knows. If someone does all the
 * same, that is memory nobody mapped, too: they are put back. */
static void check_lost(void){
  int eye[3];
  eye_point(eye);
  w.me.lost = body_in_room(eye) ? 0 : w.me.lost + 1;
  if (w.me.lost > LOST_LIMIT) die(DEATH_VOID);
}

void world_tick(struct Input* in){
  int pressed = in->buttons & ~w.last_buttons;
  w.last_buttons = in->buttons;
  w.ncues = 0;
  w.time++;
  for (int i = 0; i < MAX_SIGNALS; i++){
    w.was_signal[i] = w.signal[i];
    w.signal[i] = 0;
  }
  cleft_tick();
  if (w.done) w.done++;
  if (w.me.dead) w.me.dead++;
  else {
    w.me.yaw = (w.me.yaw + in->turn) & 65535;
    int limit = 15800;                           /* just short of straight up */
    int p = w.me.pitch + in->look;
    if (fx_abs(w.me.pitch) <= limit) p = fx_clamp(p, -limit, limit);
    else if (fx_abs(p) > fx_abs(w.me.pitch)) p = w.me.pitch;
    w.me.pitch = p;
    w.me.recoil++;
    if (pressed & IN_FIRE0) fire(0);
    if (pressed & IN_FIRE1) fire(1);
    if (pressed & IN_USE) use();
    move_player(in);
    check_ground();
    check_lost();
  }
  ease_view();
  if (w.me.burn > 0) w.me.burn--;
  run_things();
  if (w.me.burn > BURN_LIMIT) die(DEATH_BEAM);
}
