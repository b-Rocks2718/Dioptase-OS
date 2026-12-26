/* The players: looking, walking, falling, passing through clefts, and what
 * their hands do.
 *
 * Whoever they are, whichever way is up for them and however large they are,
 * they move alike: speeds are worked out along their own two level axes and
 * their own up (to_frame), in metres that grow with them (sized). */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "body.h"
#include "parts.h"

#define WALK 5024                    /* 4.6 m/s */
#define SKID 700                     /* braking from more than walking speed: 38 m/s^2 */
#define JUMP 6772                    /* 6.2 m/s, 1.23 m high */
/* Whom a passage has made look steeply up or down looks ahead again soon, unless
 * they look around themselves. */
#define STEEP 8192                   /* 45 degrees */
#define LEVEL_TICKS 50
#define LIFT_OFF 900                 /* 0.8 m/s, off the floor when a hush comes with a draught */
#define SWIM 24                      /* without weight: 1.3 m/s^2, */
#define SWIM_CAP 1420                /* up to 1.3 m/s */
#define AIR_CAP 2730                 /* steering in the air stops at 2.5 m/s ... */
#define AIR_PUSH 364                 /* ... and gains 20 m/s^2 */
#define STEP_OFF 5461                /* 5 m/s: enough to get out of a hole in the floor */
#define REACH 157286                 /* arm's length, 2.4 m */
#define CARRY 81920                  /* where a carried box floats, 1.25 m ahead */
#define CARRY_SPEED 13107            /* at most, while it follows the hands */
#define SLACK 524288                 /* 8 m from there it is let go ... */
#define HIDDEN_LIMIT 24              /* ... or after so many ticks behind something */
#define BUS_SPEED 2048               /* 1/32 m, as far as its picture moves */
#define AIM 55000                    /* a hand finds things within 33 degrees: cosine, Q16 */
#define LOOK_LIMIT 15800             /* pitch just short of straight up */
#define LOOK_DOWN -644245094         /* a carried box goes no lower than this, Q30 */
#define SEAT_HIGH 75366              /* eyes above the floor on a bench: 1.15 m */
#define SEAT_WAIT 1080               /* ticks before anything happens there */

struct Player you[MAX_YOU];
int nyou;
int eyes;
int tools;
int opened;
int warps;
int shot[3];
int shot_dir;
int shot_opened;

int last_number;

/* The player as others see them in struct Body. */
static int who_is(struct Player* p){ return ON_YOU + (p == &you[1]); }

void you_eye(struct Player* p, int* at){
  for (int a = 0; a < 3; a++) at[a] = p->pos[a];
  step_along(at, p->up, sized(EYE_HIGH, p->size));
}

void you_facing(struct Player* p, int* dir){
  int v[3];
  int cp = fx_cos(p->pitch);
  v[0] = fx_mul30(fx_cos(p->yaw), cp);
  v[1] = fx_mul30(fx_sin(p->yaw), cp);
  v[2] = fx_sin(p->pitch);
  from_frame(p->up, v, dir);
}

/* How far below their eyes somebody reaches who floats. */
#define CURL BODY_HALF

void you_extent(struct Player* p, int* lo, int* hi){
  int half = sized(BODY_HALF, p->size);
  int tall = sized(BODY_TALL, p->size);
  int low = p->adrift ? sized(EYE_HIGH - CURL, p->size) : 0;
  int u = p->up >> 1;
  for (int a = 0; a < 3; a++){
    lo[a] = p->pos[a] - half;
    hi[a] = p->pos[a] + half;
  }
  lo[u] = p->pos[u] + ((p->up & 1) ? -tall : low);
  hi[u] = p->pos[u] + ((p->up & 1) ? -low : tall);
}

void world_camera(int who, int* pos, int* up, int* yaw, int* pitch, int* roll){
  struct Player* p = &you[who];
  you_eye(p, pos);
  for (int a = 0; a < 3; a++) pos[a] += p->sag[a];
  *up = p->up;
  *yaw = p->yaw;
  *pitch = p->pitch;
  *roll = p->roll;
  if (p->dead){
    /* Keel over. */
    int fall = fx_min(p->dead, 24);
    step_along(pos, p->up, -sized(fall * fall * (ONE_M * 9 / 8 / 576), p->size));
    *roll += fall * (48 - fall) * 14;
  }
}

void player_die(int cause){
  if (you[0].dead) return;
  for (int i = 0; i < nyou; i++){
    you[i].dead = 1;
    you[i].cause = cause;
    you[i].holding = -1;
  }
  cue_at(CUE_DIE, you[eyes].pos);
}

/* ---- hands ---- */

/* Whether a hand of p can do something with thing i: carry it, press it, sit
 * on it. `shift` doublings make it appear larger than it is. */
static int usable(struct Player* p, int i, int shift){
  struct Thing* t = &world->thing[i];
  if (t->type == ENT_BOX) return t->solid && t->size + shift <= p->size && holder_of(i) < 0;
  if (t->type == ENT_BENCH && t->size + shift != p->size) return 0;
  if (t->type == ENT_BENCH || t->type == ENT_PANEL || t->type == ENT_KEEP || t->type == ENT_TOOL) return driven(t->def);
  return t->type == ENT_PEDESTAL && !t->held && !(t->on && t->def->p[0] >= FOR_GOOD);
}

/* The usable thing that p's hand reaches from a point along dir, also through a
 * cleft, or -1. */
static int reach_for(struct Player* p, int* from, int* dir){
  struct Trace t;
  int k = trace_through(from, dir, sized(REACH, p->size), -1, SEEK_HAND, &t);
  if (t.hit != 2 || SLOT_OF(t.pos[0]) != SLOT_OF(from[0])) return -1;
  return usable(p, t.thing, k ? -cleft[k-1].warp.shift : 0) ? t.thing : -1;
}

/* A point of a thing for a hand to go to: its middle, or its button; and since one
 * can sit down anywhere on a bench, k = -1 and 1 are places nearer to its ends.
 * Returns 0 if there is no such point. */
static int hold_of(struct Thing* t, int k, int* v){
  int longest = 0;
  for (int a = 0; a < 3; a++){
    v[a] = (t->lo[a] + t->hi[a]) / 2;
    if (t->hi[a] - t->lo[a] > t->hi[longest] - t->lo[longest]) longest = a;
  }
  if (t->type == ENT_BENCH) v[longest] += (t->hi[longest] - t->lo[longest]) * 3 / 8 * k;
  else if (k) return 0;
  if (t->type == ENT_PEDESTAL){
    int u = t->up >> 1;
    v[u] = (t->up & 1) ? t->lo[u] : t->hi[u];
    step_along(v, t->up, -6554);
  }
  return 1;
}

/* How much a look along dir goes towards a place at v from the eye: the cosine
 * between them, Q16; and in d the direction of the place, Q30.
 * 0 if it is out of reach. */
static int towards(int* dir, int* v, int* d){
  int len = fx_isqrt((v[0] >> 4)*(v[0] >> 4) + (v[1] >> 4)*(v[1] >> 4) + (v[2] >> 4)*(v[2] >> 4)) << 4;
  if (len < 1024 || len > REACH) return 0;
  for (int a = 0; a < 3; a++) d[a] = fx_div16(v[a], len) << 14;
  return fx_max((MULH(d[0], dir[0]) + MULH(d[1], dir[1]) + MULH(d[2], dir[2])) >> 12, 0);
}

/* The thing p would use right now, or -1. */
static int target_of(struct Player* p){
  int from[3];
  int dir[3];
  you_eye(p, from);
  you_facing(p, dir);
  int ahead = reach_for(p, from, dir);
  if (ahead >= 0 && world->thing[ahead].type != ENT_BENCH) return ahead;
  /* Nothing right ahead, or something to sit on: what is nearest to the line of
   * sight, and before anything else a small thing that somebody has left. */
  int found = ahead;
  int best = AIM;
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (!usable(p, i, 0) || (!t->solid && t->type != ENT_PANEL && t->type != ENT_KEEP && t->type != ENT_TOOL)) continue;
    for (int k = -1; k <= 1; k++){
      int v[3];
      int d[3];
      int far = 0;
      if (!hold_of(t, k, v)) continue;
      for (int a = 0; a < 3; a++){
        v[a] = sized(v[a] - from[a], -p->size);
        far = fx_max(far, fx_abs(v[a]));
      }
      if (far > REACH) continue;
      int c = towards(dir, v, d);
      if (!c) continue;
      if (t->type == ENT_BENCH){
        /* One need not look down at what one is going to sit on. */
        int level[3];
        int flat[3];
        for (int a = 0; a < 3; a++) flat[a] = (t->up >> 1) == a ? 0 : v[a];
        c = fx_max(c, towards(dir, flat, level));
      }
      int first = reach_for(p, from, d);
      int kept = t->type == ENT_KEEP;            /* it may lie on a bench, within its space */
      if (first != i && !(kept && first >= 0 && world->thing[first].type == ENT_BENCH)) continue;
      if (c > AIM && kept) c += 65536;
      if (c > best){
        best = c;
        found = i;
      }
    }
  }
  return found;
}

int world_target(void){
  struct Player* p = &you[eyes];
  if (p->dead || p->holding >= 0 || p->bench) return -1;
  return target_of(p);
}

/* The yaw of what points along v for somebody for whom `up` is up; if v is that
 * way or the opposite one, of `other`. */
static int yaw_of(int up, int* v, int* other){
  int l[3];
  to_frame(up, v, l);
  if (fx_abs(l[0]) + fx_abs(l[1]) < UNIT30 / 8) to_frame(up, other, l);
  return fx_atan2(l[1] >> 15, l[0] >> 15);
}

void box_turn(struct Thing* t, int which, int yaw, int top, int now_up){
  int flat[3];
  int v[3];
  int f[3];
  int o[3];
  flat[0] = fx_cos(yaw);
  flat[1] = fx_sin(yaw);
  flat[2] = 0;
  from_frame(top, flat, v);
  if (which >= 0) warp_vector(&cleft[which].warp, v, f);
  else for (int a = 0; a < 3; a++) f[a] = v[a];
  flat[0] = 0;
  flat[1] = 0;
  flat[2] = UNIT30;
  from_frame(top, flat, v);
  if (which >= 0) warp_vector(&cleft[which].warp, v, o);
  else for (int a = 0; a < 3; a++) o[a] = v[a];
  t->up = now_up;
  t->top = which >= 0 ? cleft_turn(which, top) : top;
  /* Where one plumb rules everywhere things never lie on their side. */
  if (slots[SLOT_OF(t->pos[0])].h->plumb >= 0) t->top = now_up;
  t->yaw = yaw_of(t->top, f, o);
}

/* Move point p, which lies behind the plane of a cleft, sideways so far that a
 * box of half width `half` on its way there fits through the opening. */
static void aim_through(struct Cleft* c, int* p, int half){
  int front;
  int r;
  int u;
  int across = fx_max(c->half_w - half - 1024, 0);
  int along = fx_max(c->half_h - half - 1024, 0);
  cleft_local(c, p, &front, &r, &u);
  int dr = fx_clamp(r, -across, across) - r;
  int du = fx_clamp(u, -along, along) - u;
  p[c->right >> 1] += (c->right & 1) ? -dr : dr;
  p[c->up >> 1] += (c->up & 1) ? -du : du;
}

/* Whether what is in p's hands may be behind end k: it leads somewhere in this
 * region and is not far away. */
static int hands_through(struct Player* p, int k){
  struct Cleft* c = &cleft[k];
  if (!cleft_leads(k) || c->one_way || c->slot != cleft[c->mate].slot || c->slot != SLOT_OF(p->pos[0])) return 0;
  int far = sized(SLACK, p->size);
  for (int a = 0; a < 3; a++) if (fx_abs(c->pos[a] - p->pos[a]) > far) return 0;
  return 1;
}

/* Whether nothing is between the eye and thing i in p's hands, seen either
 * straight or through one of the ends. */
static int box_in_sight(struct Player* p, int i){
  int from[3];
  you_eye(p, from);
  for (int k = -1; k < nends; k++){
    struct Trace t;
    int at[3];
    int d[3];
    int far = 0;
    if (k >= 0 && !hands_through(p, k)) continue;
    for (int a = 0; a < 3; a++) at[a] = world->thing[i].pos[a];
    /* Where it seems to be, behind that end. */
    if (k >= 0) warp_point(&cleft[cleft[k].mate].warp, world->thing[i].pos, at);
    for (int a = 0; a < 3; a++){
      d[a] = sized(at[a] - from[a], -p->size) >> 6;
      far = fx_max(far, fx_abs(d[a]));
    }
    if (far > 2 * SLACK >> 6) continue;
    int len = fx_isqrt(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]) << 6;
    if (len < 1024) return 1;
    for (int a = 0; a < 3; a++) d[a] = fx_div16(d[a] << 6, len) << 14;
    if (trace_through(from, d, sized(len, p->size), i, SEEK_HAND, &t) == k + 1 && !t.hit) return 1;
  }
  return 0;
}

/* The box in a player's hands floats ahead of them, also when "ahead" is on the
 * far side of a cleft. They lose it if they leave it behind something, or if
 * somebody stands on it. */
void player_carry(struct Player* p){
  int i = p->holding;
  struct Thing* t = &world->thing[i];
  int want[3];
  int best[3];
  int dir[3];
  int l[3];
  int through = -1;
  int bestd = 0;
  you_eye(p, want);
  you_facing(p, dir);
  to_frame(p->up, dir, l);
  /* Looking far down would push the box into the feet. */
  if (l[2] < LOOK_DOWN) l[2] = LOOK_DOWN;
  from_frame(p->up, l, dir);
  for (int a = 0; a < 3; a++) want[a] += fx_mul30(sized(CARRY, p->size), dir[a]);
  step_along(want, p->up, -sized(6554, p->size));
  for (int k = -1; k < nends; k++){
    int at[3];
    int d = 0;
    if (k >= 0 && !hands_through(p, k)) continue;
    if (k >= 0) warp_point(&cleft[k].warp, want, at);
    else for (int a = 0; a < 3; a++) at[a] = want[a];
    for (int a = 0; a < 3; a++) d += fx_abs(at[a] - t->pos[a]);
    d = sized(d, -p->size - (k >= 0 ? cleft[k].warp.shift : 0));
    if (k >= 0 && d >= bestd) continue;
    bestd = d;
    through = k;
    for (int a = 0; a < 3; a++) best[a] = at[a];
  }
  int size = p->size;                            /* of the hands, where the box is */
  if (through >= 0){
    size += cleft[through].warp.shift;
    aim_through(&cleft[cleft[through].mate], best, sized(CUBE_HALF, t->size));
  }
  int most = sized(CARRY_SPEED, size);
  for (int a = 0; a < 3; a++) t->vel[a] = fx_clamp((best[a] - t->pos[a]) * 3 / 8, -most, most);
  p->through = through + 1;
  p->hidden = box_in_sight(p, i) ? 0 : p->hidden + 1;
  int trodden = 0;
  for (int k = 0; k < nyou; k++) if (you[k].ground == i) trodden = 1;
  if (bestd > SLACK || p->hidden > HIDDEN_LIMIT || trodden){
    p->holding = -1;
    cue_at(CUE_DROP, t->pos);
    return;
  }
  int up = through >= 0 ? cleft_turn(through, p->up) : p->up;
  box_turn(t, through, p->yaw, p->up, world_plumb(t->pos, up));
}

void player_drop(struct Player* p){
  struct Thing* t = &world->thing[p->holding];
  int v[3];
  /* Put down square to the walls, so that a prism aims along the grid. */
  t->yaw = (t->yaw + 8192) & 49152;
  if (p->through) warp_scaled(&cleft[p->through - 1].warp, p->vel, v);
  else for (int a = 0; a < 3; a++) v[a] = p->vel[a];
  /* The speed of somebody who hangs in still light is kept for later. */
  if (p->held) for (int a = 0; a < 3; a++) v[a] = 0;
  for (int a = 0; a < 3; a++) t->vel[a] = t->vel[a] / 4 + v[a] / 2;
  t->torn = 0;
  p->holding = -1;
  cue_at(CUE_DROP, t->pos);
}

/* Pick up, put down, press, sit. */
static void use(struct Player* p){
  if (p->holding >= 0){
    player_drop(p);
    return;
  }
  int i = target_of(p);
  if (i < 0){
    if (p == &you[eyes]) cue_at(CUE_DENIED, p->pos);
    return;
  }
  struct Thing* t = &world->thing[i];
  if (t->type == ENT_BOX){
    p->holding = i;
    p->hidden = 0;
    p->through = 0;
    if (t->held) t->torn = 2;
    t->held = 0;
    cue_at(CUE_GRAB, t->pos);
  } else if (t->type == ENT_BENCH){
    p->bench = i + 1;
    p->sat = 0;
    for (int a = 0; a < 3; a++) p->vel[a] = 0;
    cue_at(CUE_SIT, t->pos);
  } else if (t->type == ENT_PANEL) cue_at(CUE_EVENT + t->def->event, t->pos);   /* each time */
  else if (t->type == ENT_TOOL) t->on = 1;
  else if (t->type == ENT_KEEP){
    memory_mark(SLOT_OF(t->pos[0]), MEMORY_KEPT);
    t->type = ENT_NONE;
    cue_at(CUE_TOOL, t->pos);
    event_at(t->def->event, t->pos);
  } else {
    t->on = 1;
    t->timer = t->def->p[0] ? t->def->p[0] : 60;
    cue_at(CUE_BUTTON_ON, t->pos);
  }
}

/* ---- the tool ---- */

/* The direction a cleft's top points when p opens it on side dir of a wall:
 * their own up, or where they look on what is a floor or ceiling to them. If
 * there is no room for it like that, but `other` is, it is the nearer of the
 * two directions across: a narrow strip takes an end along its length, from
 * wherever one looks at it. */
static int cleft_top(struct Player* p, int dir, int other){
  if ((dir >> 1) != (p->up >> 1)) return p->up;
  int q = ((p->yaw + 8192) & 65535) >> 14;       /* first axis, second, and back */
  if (other){
    /* The quarter turn on that side of it to which they look a little. */
    int more = (p->yaw + 8192) & 16383;
    q = (q + (more >= 8192 ? 1 : 3)) & 3;
  }
  return up_axes[p->up][q & 1] * 2 + (q >> 1);
}

int world_can_open(void){
  struct Player* p = &you[eyes];
  int from[3];
  int dir[3];
  struct Trace t;
  int can = 0;
  if (!(tools & 3) || p->dead || p->bench) return 4;
  you_eye(p, from);
  you_facing(p, dir);
  world_trace(from, dir, SHOT_RANGE, p->holding, SEEK_SHOT, &t);
  if (t.hit != 1) return 4;
  for (int k = 0; k < END_PLAYER; k++){
    if (!(tools & (1 << k)) || (cleft[k].open && cleft[k].fixed)) continue;
    if (cleft_fits(k, t.pos, t.dir, cleft_top(p, t.dir, 0)) || cleft_fits(k, t.pos, t.dir, cleft_top(p, t.dir, 1))) can |= 1 << k;
  }
  return can | (cleft_class(t.pos, t.dir, cleft_top(p, t.dir, 0)) + 1) << 2;
}

/* Shoot end `which` of the cleft where p looks. It opens if there is white
 * stone with room for it, and fizzles otherwise. */
static void fire(struct Player* p, int which){
  int from[3];
  int dir[3];
  struct Trace t;
  if (!(tools & (1 << which))) return;
  if (cleft[which].open && cleft[which].fixed) return;
  p->recoil = 0;
  p->last_fired = which;
  cue_at(which ? CUE_FIRE1 : CUE_FIRE0, p->pos);
  you_eye(p, from);
  you_facing(p, dir);
  world_trace(from, dir, SHOT_RANGE, p->holding, SEEK_SHOT, &t);
  for (int a = 0; a < 3; a++) shot[a] = t.pos[a];
  shot_dir = t.dir ^ 1;
  shot_opened = t.hit == 1 && (cleft_place(which, t.pos, t.dir, cleft_top(p, t.dir, 0)) || cleft_place(which, t.pos, t.dir, cleft_top(p, t.dir, 1)));
  if (shot_opened) opened++;
  cue_at(shot_opened ? CUE_OPEN : CUE_FIZZLE, t.pos);
}

/* ---- the body ---- */

/* Give a player the angles of an eye with the rows m, in the frame that is
 * theirs now. */
static void set_view(struct Player* p, int m[3][3]){
  int right[3];
  int down[3];
  int ahead[3];
  to_frame(p->up, m[0], right);
  to_frame(p->up, m[1], down);
  to_frame(p->up, m[2], ahead);
  int fx = ahead[0] >> 15;
  int fy = ahead[1] >> 15;
  int flat = fx_isqrt(fx*fx + fy*fy);
  p->pitch = fx_atan2(ahead[2] >> 15, flat);
  if (p->pitch > 32768) p->pitch -= 65536;
  if (flat < 1000){
    /* Straight up or down: the top of the picture gives the heading. */
    int s = ahead[2] < 0 ? -1 : 1;
    p->yaw = fx_atan2(s * (down[1] >> 15), s * (down[0] >> 15));
    p->roll = 0;
    return;
  }
  p->yaw = fx_atan2(fy, fx);
  int sy = fx_sin(p->yaw);
  int cy = fx_cos(p->yaw);
  int sp = fx_sin(p->pitch);
  int c = fx_mul30(right[0], sy) - fx_mul30(right[1], cy);
  int s = fx_mul30(right[0], fx_mul30(cy, sp)) + fx_mul30(right[1], fx_mul30(sy, sp)) - fx_mul30(right[2], fx_cos(p->pitch));
  p->roll = fx_atan2(s, c);
  if (p->roll > 32768) p->roll -= 65536;
}

/* How far something that reaches `half` to either side of a point in a room has
 * to move along an axis to be clear of the walls next to it, or 0. */
static int out_of_walls(int* at, int axis, int half){
  int p[3];
  for (int a = 0; a < 3; a++) p[a] = at[a];
  p[axis] = at[axis] + half;
  if (!body_in_room(p)) return (p[axis] & -ONE_M) - 64 - p[axis];
  p[axis] = at[axis] - half;
  if (!body_in_room(p)) return ((p[axis] & -ONE_M) + ONE_M) + 64 - p[axis];
  return 0;
}

/* Stand somebody upright whose eye has come to `eye`: there, or wherever they
 * fit above and below, or beside the walls that are too close to them for that;
 * or if things are in their way everywhere, wherever the walls let them.
 * The camera is not moved from `seen`; the difference becomes sag and fades
 * out. If they came through a wall, `out` is the way out of it and `plane` its
 * place, or else out is -1. */
static void settle(struct Player* p, int* eye, int* seen, int out, int plane){
  int lo[3];
  int hi[3];
  int now[3];
  int u = p->up >> 1;
  int s = (p->up & 1) ? -1 : 1;
  int half = sized(BODY_HALF, p->size);
  for (int a = 0; a < 3; a++) p->pos[a] = eye[a];
  p->pos[u] -= s * sized(EYE_HIGH, p->size);
  if (p->adrift) out = -1;
  if (out == p->up){
    /* Out of a floor. The eye is at the plane now and the feet will be, as if
     * they had come up all the way: that costs its share of the speed, or
     * whoever falls from floor to floor would rise higher every time. */
    int v[3];
    to_frame(p->up, p->vel, v);
    int fast = sized(v[2], -p->size);
    int left = fast * fast - 2 * GRAVITY * EYE_HIGH;
    p->pos[u] = plane;
    v[2] = sized(fx_max(left > 0 ? fx_isqrt(left) : 0, STEP_OFF), p->size);
    from_frame(p->up, v, p->vel);
  } else if (out == (p->up ^ 1)) p->pos[u] = plane - s * (sized(BODY_TALL, p->size) + 64);
  int found = 0;
  int a = out >> 1;
  int step = sized(2048, p->size);
  int e = up_axes[p->up][0];
  int f = up_axes[p->up][1];
  int aside[3];                                  /* out of the walls beside the eye */
  aside[u] = 0;
  aside[e] = out_of_walls(eye, e, half);
  aside[f] = out_of_walls(eye, f, half);
  /* First where they are, then clear of the plane, then clear of walls and of
   * corners next to them, up to half a body to every side: nine places. */
  for (int round = 0; round < 6 && !found; round++){
    int push = round % 3 > 0 && out >= 0 && a != u;
    int skip = round < 3 ? p->holding : ALL_THINGS;
    if (round % 3 == 1 && !push) continue;
    for (int n = 0; n < (round % 3 == 2 ? 9 : 1) && !found; n++){
      int go[3];
      go[u] = 0;
      go[e] = round % 3 == 2 ? aside[e] + (n % 3 == 0 ? 0 : n % 3 == 1 ? half : -half) : 0;
      go[f] = round % 3 == 2 ? aside[f] + (n / 3 == 0 ? 0 : n / 3 == 1 ? half : -half) : 0;
      if (push) go[a] = ((out & 1) ? plane - half - 64 : plane + half + 64) - p->pos[a];
      for (int d = 0; d <= 80 * step && !found; d += step){
        for (int k = 0; k < 2 && !found; k++){
          go[u] = k ? -s * d : s * d;
          you_extent(p, lo, hi);
          for (int b = 0; b < 3; b++){
            lo[b] += go[b];
            hi[b] += go[b];
          }
          if (!body_free(lo, hi, who_is(p), skip, p->size)) continue;
          found = 1;
          for (int b = 0; b < 3; b++) p->pos[b] += go[b];
        }
      }
    }
  }
  you_eye(p, now);
  for (int b = 0; b < 3; b++) p->sag[b] = seen[b] - now[b];
}

void player_upright(struct Player* p, int up){
  struct Eye e;
  int eye[3];
  int seen[3];
  you_eye(p, eye);
  for (int a = 0; a < 3; a++) seen[a] = eye[a] + p->sag[a];
  scene_eye(&e, eye, p->up, p->yaw, p->pitch, p->roll);
  p->up = up;
  set_view(p, e.m);
  settle(p, eye, seen, -1, 0);
  p->grounded = 0;
  p->ground = ON_NOTHING;
  p->thrown = 0;
  cue_at(CUE_TURN, p->pos);
}

/* Describe a player to body.c. */
static void set_body(struct Player* p, struct Body* b){
  b->pos = p->pos;
  b->vel = p->vel;
  b->up = p->up;
  b->size = p->size;
  b->half = sized(BODY_HALF, p->size);
  b->low = p->adrift ? -sized(EYE_HIGH - CURL, p->size) : 0;
  b->tall = sized(BODY_TALL, p->size);
  b->ref = sized(EYE_HIGH, p->size);
  b->who = who_is(p);
  b->mouth = p->mouth;
  b->skip = p->holding;
  b->climb = p->grounded ? sized(STEP_UP, p->size) : 0;
}

/* The way in of a fork: whoever has come out of the first way out comes out of
 * the second one, too. */
static void split(struct Player* p, int which){
  struct Warp across;
  struct Eye e;
  int m[3][3];
  int eye[3];
  int at[3];
  int seen[3];
  int v[3];
  struct Cleft* to = &cleft[cleft[which].fork];
  int first = cleft[which].mate;
  int* a = (int*)&you[1];
  int* b = (int*)p;
  if (nyou == MAX_YOU || p != &you[0]) return;
  for (int i = sizeof(struct Player) / 4; i > 0; i--) *a++ = *b++;
  struct Player* o = &you[1];
  nyou = 2;
  cleft_across(first, cleft[which].fork, &across);
  scene_eye(&e, p->pos, p->up, p->yaw, p->pitch, p->roll);
  for (int r = 0; r < 3; r++) warp_vector(&across, e.m[r], m[r]);
  you_eye(p, eye);
  warp_point(&across, eye, at);
  warp_scaled(&across, p->vel, v);
  for (int i = 0; i < 3; i++) o->vel[i] = v[i];
  warp_scaled(&across, p->sag, seen);
  for (int i = 0; i < 3; i++) seen[i] += at[i];
  o->size = p->size + across.shift;
  o->up = world_plumb(at, warp_dir(&across, p->up));
  o->holding = -1;
  set_view(o, m);
  settle(o, at, seen, to->dir ^ 1, to->pos[to->dir >> 1]);
  if (!p->lent) p->before = p->number;
  p->lent = 1;
  p->number = ++last_number;
  o->number = 0;
  o->lent = 0;
  cue_at(CUE_FORK, p->pos);
}

/* Somebody's body has gone through an end; the rest of them follows. */
static void come_through(struct Player* p, struct Body* b){
  struct Eye e;
  int m[3][3];
  int eye[3];
  int seen[3];
  int which = b->passed - 1;
  struct Warp* go = &cleft[which].warp;
  struct Cleft* to = &cleft[cleft[which].mate];
  scene_eye(&e, p->pos, p->up, p->yaw, p->pitch, p->roll);
  for (int r = 0; r < 3; r++) warp_vector(go, e.m[r], m[r]);
  warp_scaled(go, p->sag, seen);
  for (int a = 0; a < 3; a++) eye[a] = p->pos[a];
  step_along(eye, b->up, b->ref);
  for (int a = 0; a < 3; a++) seen[a] += eye[a];
  if (b->size != p->size) cue_at(b->size > p->size ? CUE_GROW : CUE_SHRINK, p->pos);
  p->size = b->size;
  if (&worlds[SLOT_OF(eye[0])] != world){
    p->holding = -1;
    p->number = player_own_number(p);
    p->lent = 0;
  }
  p->up = world_plumb(eye, b->up);
  int looked = p->pitch;
  set_view(p, m);
  if (fx_abs(p->pitch) > STEEP && fx_abs(p->pitch - looked) > STEEP / 2) p->level = LEVEL_TICKS;
  settle(p, eye, seen, to->dir ^ 1, to->pos[to->dir >> 1]);
  set_body(p, b);
  body_note(b);
  p->thrown = 0;
  p->grounded = 0;
  p->ground = ON_NOTHING;
  warps++;
  cue_at(CUE_WARP, p->pos);
  if (cleft[which].fork >= 0) split(p, which);
}

/* Draw in someone who stands on the rim of end k in the floor with more than half
 * of them over the hole: at x across and y along it from its middle. */
static void tip_in(struct Player* p, struct Cleft* c, int x, int y){
  int feet = p->pos[p->up >> 1] - c->pos[p->up >> 1];
  if (!p->grounded || fx_abs(feet) > sized(3300, p->size)) return;
  if (fx_abs(x) > c->half_w || fx_abs(y) > c->half_h) return;
  for (int k = 0; k < 2; k++){
    int dir = k ? c->up : c->right;
    int off = k ? y : x;
    int slack = (k ? c->half_h : c->half_w) - sized(BODY_HALF, p->size) - 1024;
    int least = fx_min(fx_abs(off) - slack, sized(2600, p->size));
    if (least <= 0) continue;
    /* At least so fast towards the middle, along the axis of dir. */
    if ((off > 0) ^ (dir & 1)) p->vel[dir >> 1] = fx_min(p->vel[dir >> 1], -least);
    else p->vel[dir >> 1] = fx_max(p->vel[dir >> 1], least);
  }
}

/* An end that would make somebody too small or too large does not let them pass:
 * say so when they walk against it, at most every so many ticks. */
#define SAY_NO_AGAIN 50
static void refuse(struct Player* p, struct Cleft* c, int* eye){
  static int said;
  int front;
  int r;
  int u;
  int into = p->vel[c->dir >> 1];
  if (c->dir & 1) into = -into;
  cleft_local(c, eye, &front, &r, &u);
  if (front < 0 || front > sized(BODY_HALF + 3277, p->size) || into < sized(1000, p->size)) return;
  if (fx_abs(r) > c->half_w || fx_abs(u) > c->half_h || (world->time - said >= 0 && world->time - said < SAY_NO_AGAIN)) return;
  said = world->time;
  cue_at(CUE_DENIED, c->pos);
}

/* Keep someone who walks at a cleft from catching on its rim, and draw in
 * someone who drops towards one in the floor: from a small height only if they
 * do not steer, from a great one in any case. */
static void funnel(struct Player* p, int steering){
  int eye[3];
  int n = p->size;
  you_eye(p, eye);
  for (int k = 0; k < nends; k++){
    struct Cleft* c = &cleft[k];
    int front;
    int r;
    int u;
    if (!cleft_leads(k) || c->one_way) continue;
    if (!cleft_lets(k, n)){
      refuse(p, c, eye);
      continue;
    }
    cleft_local(c, eye, &front, &r, &u);
    if (front < 0 || front > sized(10 * ONE_M, n)) continue;
    int into = p->vel[c->dir >> 1];              /* speed towards the wall */
    if (c->dir & 1) into = -into;
    into = sized(into, -n);
    if ((c->dir >> 1) == (p->up >> 1)){
      if (c->dir == (p->up ^ 1)) tip_in(p, c, r, u);
      if (into < (steering ? 8000 : 4000)) continue;
      if (fx_abs(r) > c->half_w + sized(81920, n) || fx_abs(u) > c->half_h + sized(98304, n)) continue;
      int ar = c->right >> 1;
      int au = c->up >> 1;
      /* Someone thrown across it is only passing by. */
      if (fx_abs(p->vel[ar]) > sized(7000, n) || fx_abs(p->vel[au]) > sized(7000, n)) continue;
      /* So that they are over its middle when they get there. */
      int ticks = fx_clamp(sized(front, -n) / into, 5, 60);
      int most = sized(6500, n);
      int pull = sized(500, n);
      int dr = fx_clamp((c->pos[ar] - p->pos[ar]) / ticks, -most, most);
      int du = fx_clamp((c->pos[au] - p->pos[au]) / ticks, -most, most);
      p->vel[ar] += fx_clamp(dr - p->vel[ar], -pull, pull);
      p->vel[au] += fx_clamp(du - p->vel[au], -pull, pull);
      continue;
    }
    if (front > sized(BODY_HALF + 6554, n) || into < 200) continue;
    if (fx_abs(r) > c->half_w + sized(9830, n) || fx_abs(u) > c->half_h) continue;
    /* The axis across it that is level for them. */
    int side = 3 - (c->dir >> 1) - (p->up >> 1);
    int d = p->pos[side] - c->pos[side];
    int slack = ((c->right >> 1) == side ? c->half_w : c->half_h) - sized(BODY_HALF, n) - 1024;
    int push = sized(2600, n);
    if (d > slack) p->vel[side] -= fx_min(d - slack, push);
    if (d < -slack) p->vel[side] += fx_min(-slack - d, push);
  }
}

void ground_speed(int ground, int* v){
  for (int a = 0; a < 3; a++) v[a] = 0;
  if (ground <= ON_BUS){
    int d = ON_BUS - ground;
    v[d >> 1] = (d & 1) ? -BUS_SPEED : BUS_SPEED;
  } else if (ground >= ON_YOU){
    int under = you[ground - ON_YOU].ground;
    if (under < ON_YOU) ground_speed(under, v);
  } else if (ground >= 0){
    struct Thing* t = &world->thing[ground];
    if (t->type == ENT_BOX && !t->held && t->ground != ON_NOTHING) for (int a = 0; a < 3; a++) v[a] = t->vel[a];
  }
}

/* Follow the ground down a step of the walker described by b, or a slope of
 * them. Returns whether there was any. */
static int step_down(struct Player* p, struct Body* b){
  int lo[3];
  int hi[3];
  int down[3];
  int u = p->up >> 1;
  int far = sized(STEP_UP, p->size);
  you_extent(p, lo, hi);
  if (p->up & 1) hi[u] += far;
  else lo[u] -= far;
  if (body_free(lo, hi, who_is(p), p->holding, p->size)) return 0;
  for (int a = 0; a < 3; a++) down[a] = 0;
  step_along(down, p->up, -far);
  b->vel = down;
  b->climb = 0;
  body_move(b);
  b->vel = p->vel;
  p->vel[u] = 0;
  if (b->passed){
    warp_scaled(&cleft[b->passed - 1].warp, p->vel, down);
    for (int a = 0; a < 3; a++) p->vel[a] = down[a];
  }
  return 1;
}

/* Sit on the bench, until a key is pressed. */
static void rest(struct Player* p, struct Input* in){
  struct Thing* t = &world->thing[p->bench - 1];
  int every = t->def->p[0] ? t->def->p[0] : SEAT_WAIT;
  int seat[3];
  int eye[3];
  if (p->sat > 20 && (in->buttons & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT | IN_JUMP | IN_USE))){
    p->bench = 0;
    return;
  }
  p->sat++;
  if (p->sat < 40){
    /* Turn round to where it faces. */
    int v[3];
    int o[3];
    for (int a = 0; a < 3; a++){
      v[a] = 0;
      o[a] = 0;
    }
    step_along(v, t->def->dir, UNIT30);
    step_along(o, p->up, UNIT30);
    int d = (yaw_of(p->up, v, o) + t->def->p[2] * 65536 / 360 - p->yaw) << 16 >> 16;
    p->yaw = (p->yaw + d / 8) & 65535;
    p->pitch -= p->pitch / 12;
  }
  for (int a = 0; a < 3; a++) seat[a] = t->pos[a];
  step_along(seat, p->up, sized(SEAT_HIGH, t->size));
  you_eye(p, eye);
  for (int a = 0; a < 3; a++) p->sag[a] += (seat[a] - eye[a] - p->sag[a]) / 10;
  int n = p->sat / every;
  int own = t->def->event ? fx_max(t->def->p[1], 1) : 0;
  if (p->sat % every == 0 && n <= own) event_at(t->def->event + n - 1, t->pos);
  /* When the bench has no more to tell, whoever lives there has. */
  int more = p->sat - own * every;
  if (more > 0 && more % SEAT_WAIT == 0) cue_at(CUE_EVENT + BENCH_EVENT, t->pos);
  if (t->def->p[5] || n >= fx_max(t->def->p[1], 1)) t->on = 1;
}

/* Whether the floor below somebody for whom `up` is up is the bottom of a pit:
 * memory nobody mapped. `at` is just above it. */
int over_void(int* at, int up){
  int c[3];
  for (int a = 0; a < 3; a++) c[a] = at[a];
  step_along(c, up, -64);
  for (int a = 0; a < 3; a++) c[a] >>= 16;
  if (level_box(c[0], c[1], c[2])) return 0;
  step_along(c, up, 1);
  struct LevelMat* m = level_wall(c[0], c[1], c[2], up ^ 1);
  return m && m->kind == MATK_VOID;
}

/* Without weight: push off along the line of sight. Who looks into the ground
 * they stand on leaves it all the same, at a low angle. */
static void push_off(struct Player* p){
  int dir[3];
  int l[3];
  you_facing(p, dir);
  to_frame(p->up, dir, l);
  l[2] = fx_max(l[2], UNIT30 / 4);
  for (int a = 0; a < 3; a++) l[a] = fx_mul30(l[a], sized(JUMP, p->size));
  from_frame(p->up, l, p->vel);
}

/* Paddle, with f and r of -1..1 ahead and to the right: just enough to get back
 * to some wall from the middle of a hall. */
static void swim(struct Player* p, int f, int r){
  int dir[3];
  int side[3];
  int flat[3];
  you_facing(p, dir);
  flat[0] = fx_sin(p->yaw);
  flat[1] = -fx_cos(p->yaw);
  flat[2] = 0;
  from_frame(p->up, flat, side);
  int along = 0;
  for (int a = 0; a < 3; a++){
    dir[a] = f ? f * dir[a] : r * side[a];
    along += fx_mul30(p->vel[a], dir[a]);
  }
  if (along >= sized(SWIM_CAP, p->size)) return;
  for (int a = 0; a < 3; a++) p->vel[a] += fx_mul30(dir[a], sized(SWIM, p->size));
}

/* Ticks without a key or a turn of the head after which somebody is resting. */
#define REST 60
#define AROUND 40                    /* so long one keeps off a wall that was in the way */
#define TURN_MOST 130                /* 43 degrees a second */

/* Without weight in a draught (ENT_HUSH) nobody has to know how to fly. It lifts
 * whoever stands off the floor: everybody at the moment when the weight goes, and
 * later those who rest. Whoever rests is carried to where it blows, along the walls
 * that are in the way, and turns until they see what there is to be seen. Any key
 * or turn of the head takes that back at once. */
static void waft(struct Player* p){
  struct Thing* t = &world->thing[world->draught - 1];
  struct LevelEntity* d = t->def;
  int n = p->size;
  int eye[3];
  int go[3];
  int l[3];
  int sum = 0;
  if (p->grounded){
    if (world->hush == HUSH_FULL && p->walked < REST) return;
    p->grounded = 0;
    p->ground = ON_NOTHING;
    p->adrift = 1;
    to_frame(p->up, p->vel, l);
    l[2] = sized(LIFT_OFF, n);
    from_frame(p->up, l, p->vel);
    return;
  }
  if (p->around > 0) p->around--;
  else p->against = 0;
  you_eye(p, eye);
  if (p->walked >= REST){
    /* In 1/256 m, so that the squares have room. */
    for (int a = 0; a < 3; a++){
      go[a] = (p->against >> a) & 1 ? 0 : (d->p[a] - eye[a]) >> 8;
      sum += go[a] * go[a];
    }
    int far = fx_max(fx_isqrt(sum), 512);                  /* slowly on the last 2 m */
    /* Not through an end that is on the way: past it, a little off its wall. */
    for (int k = 0; k < nends; k++){
      struct Cleft* c = &cleft[k];
      int front;
      int r;
      int u;
      if (!c->open) continue;
      cleft_local(c, eye, &front, &r, &u);
      if (front < 0 || front > sized(ONE_M, n) || fx_abs(r) > c->half_w + sized(BODY_HALF, n) || fx_abs(u) > c->half_h + sized(BODY_HALF, n)) continue;
      go[c->dir >> 1] = (c->dir & 1) ? far / 2 : -far / 2;   /* dir goes into the wall */
    }
    int speed = sized(d->p[3] / 60, n);
    for (int a = 0; a < 3; a++) p->vel[a] += (go[a] * speed / far - p->vel[a]) / 48;
  }
  if (p->looked < REST || world->hush < HUSH_FULL) return;
  if (p->up != d->up) player_upright(p, d->up);
  for (int a = 0; a < 3; a++) go[a] = (t->pos[a] - eye[a]) >> 4;
  to_frame(p->up, go, l);
  int flat = fx_isqrt((l[0] >> 4) * (l[0] >> 4) + (l[1] >> 4) * (l[1] >> 4)) << 4;
  int most = fx_min((p->looked - REST) * 2, TURN_MOST);     /* begins softly */
  int yaw = (fx_atan2(l[1], l[0]) - p->yaw) << 16 >> 16;
  int pitch = (fx_atan2(l[2], flat) << 16 >> 16) - p->pitch;
  p->yaw = (p->yaw + fx_clamp(yaw / 24, -most, most)) & 65535;
  p->pitch = fx_clamp(p->pitch + fx_clamp(pitch / 24, -most, most), -LOOK_LIMIT, LOOK_LIMIT);
}

/* In a draught there is something to push off from everywhere: go where they look. */
static void kick(struct Player* p){
  int dir[3];
  you_facing(p, dir);
  for (int a = 0; a < 3; a++) p->vel[a] = fx_mul30(dir[a], sized(JUMP / 2, p->size));
  cue_at(CUE_JUMP, p->pos);
}

/* Stand up with `up` as up, if there is room for that. */
static int stand_up(struct Player* p, int up){
  struct Player before;
  int lo[3];
  int hi[3];
  int* a = (int*)&before;
  int* b = (int*)p;
  int cues_before = ncues;
  for (int i = sizeof(struct Player) / 4; i > 0; i--) *a++ = *b++;
  int turned = up != p->up;
  p->adrift = 0;
  player_upright(p, up);
  if (!turned) ncues = cues_before;
  you_extent(p, lo, hi);
  if (body_free(lo, hi, who_is(p), p->holding, p->size)) return 1;
  a = (int*)&before;
  b = (int*)p;
  for (int i = sizeof(struct Player) / 4; i > 0; i--) *b++ = *a++;
  ncues = cues_before;
  return 0;
}

/* Without weight, whoever touches a wall stands on it. `came` is the speed with
 * which they did, hit the sides of the walls they met, as in struct Body. */
static void alight(struct Player* p, int hit, int* came){
  int most = -1;
  int up = p->up;
  int eye[3];
  int dir[3];
  struct Trace t;
  for (int d = 0; d < 6; d++){
    if (!((hit >> d) & 1) || fx_abs(came[d >> 1]) <= most) continue;
    most = fx_abs(came[d >> 1]);
    up = d ^ 1;
  }
  /* Only on a wall: whoever brushes against a post or a crate floats past, and so
   * does who touches the rim of an end, which is a hole and no floor. */
  you_eye(p, eye);
  for (int k = 0; k < 3; k++) dir[k] = 0;
  step_along(dir, up, -UNIT30);
  world_trace(eye, dir, sized(ONE_M / 2, p->size), ALL_THINGS, SEEK_HAND, &t);
  if (t.hit != 1 || cleft_at(t.pos, t.dir)) return;
  /* With the feet on that wall: the nearest room for somebody upright may be
   * behind it, if it is thin. */
  int u = up >> 1;
  int feet = t.pos[u];
  int rise = feet + ((up & 1) ? -1 : 1) * sized(EYE_HIGH, p->size) - eye[u];
  struct Player before;
  int* a = (int*)&before;
  int* b = (int*)p;
  for (int i = sizeof(struct Player) / 4; i > 0; i--) *a++ = *b++;
  p->pos[u] += rise;
  p->sag[u] -= rise;
  if (!stand_up(p, up) || (((up & 1) ? feet - p->pos[u] : p->pos[u] - feet) < -sized(1000, p->size))){
    a = (int*)&before;
    b = (int*)p;
    for (int i = sizeof(struct Player) / 4; i > 0; i--) *b++ = *a++;
    return;
  }
  p->grounded = 1;
  p->ground = ON_WALL;
  for (int k = 0; k < 3; k++) p->vel[k] = 0;
  step_along(p->vel, up, -sized(1000, p->size));
  if (most > 2000) cue_at(CUE_LAND, p->pos);
}

/* Out of whatever they are in, while the camera follows gently. */
static void get_out(struct Player* p, struct Body* b){
  for (int a = 0; a < 3; a++) p->sag[a] += p->pos[a];
  body_unstick(b);
  for (int a = 0; a < 3; a++) p->sag[a] -= p->pos[a];
}

/* Whoever hangs in still light stays where they are, whatever comes; but not in
 * the hole of an end that has closed. */
static void hang(struct Player* p){
  struct Body b;
  set_body(p, &b);
  b.skip = ALL_THINGS;
  get_out(p, &b);
}

/* Walking, jumping, falling, and going through clefts. */
static void move(struct Player* p, struct Input* in){
  int wish[2];
  int v[3];
  int l[3];
  int belt[3];
  int n = p->size;
  int u = p->up >> 1;
  int sy = fx_sin(p->yaw) >> 14;
  int cy = fx_cos(p->yaw) >> 14;
  int f = ((in->buttons & IN_FORWARD) != 0) - ((in->buttons & IN_BACK) != 0);
  int r = ((in->buttons & IN_RIGHT) != 0) - ((in->buttons & IN_LEFT) != 0);
  int speed = f && r ? 46341 : ONE_M;            /* diagonals are not faster */
  int floats = FLOATING;
  if (floats && !p->grounded) p->adrift = 1;
  else if (p->adrift) stand_up(p, p->up);
  int walk = sized(WALK, n) >> floats;           /* soles that cling */
  wish[0] = fx_mul16(cy*f + sy*r, speed);        /* Q16 unit vector, or 0 */
  wish[1] = fx_mul16(sy*f - cy*r, speed);
  ground_speed(p->grounded ? p->ground : ON_NOTHING, l);
  to_frame(p->up, l, belt);
  to_frame(p->up, p->vel, v);
  if (p->grounded){
    int skid = sized(SKID, n);
    int still = sized(40, n);
    for (int a = 0; a < 2; a++){
      int want = fx_mul16(wish[a], walk) + belt[a];
      int change = (want - v[a]) * 7 / 32;
      /* Someone who lands at speed skids. */
      if (fx_abs(v[a] - belt[a]) > walk) change = fx_clamp(change, -skid, skid);
      v[a] += change;
      if (!f && !r && fx_abs(v[a] - belt[a]) < still) v[a] = belt[a];
    }
    if (in->buttons & IN_JUMP){
      if (floats){
        push_off(p);
        to_frame(p->up, p->vel, v);
        p->adrift = 1;
      } else v[2] = sized(JUMP, n);
      p->grounded = 0;
      cue_at(CUE_JUMP, p->pos);
    }
  } else if (floats){
    if (f || r) swim(p, f, r);
    to_frame(p->up, p->vel, v);
  } else if ((f || r) && !p->thrown){
    int along = fx_mul16(v[0], wish[0]) + fx_mul16(v[1], wish[1]);
    int add = fx_min(sized(AIR_CAP, n) - along, sized(AIR_PUSH, n));
    if (add > 0){
      v[0] += fx_mul16(wish[0], add);
      v[1] += fx_mul16(wish[1], add);
    }
  }
  v[2] -= p->grounded ? sized(GRAVITY, n) : weight(n);
  int most = sized(FALL_MAX, n);
  for (int a = 0; a < 3; a++) v[a] = fx_clamp(v[a], -most, most);
  from_frame(p->up, v, p->vel);
  funnel(p, f || r);

  struct Body b;
  set_body(p, &b);
  get_out(p, &b);
  to_frame(p->up, p->vel, l);
  int falling = sized(l[2], -n);
  int from = p->pos[u];
  int was_grounded = p->grounded;
  int came[3];
  for (int a = 0; a < 3; a++) came[a] = p->vel[a];
  body_move(&b);
  if (p->thrown > 0) p->thrown--;
  if (b.passed){
    come_through(p, &b);
    return;
  }
  for (int a = 0; a < 3; a++) if (b.hit & (3 << (a*2))) p->vel[a] = 0;
  if (p->adrift && floats){
    p->grounded = 0;
    p->ground = ON_NOTHING;
    p->air_ticks++;
    if (b.hit && world->draught && p->walked >= REST){
      /* Whoever is carried does not come to stand on what is in the way. */
      for (int a = 0; a < 3; a++) if (b.hit & (3 << (a*2))) p->against |= 1 << a;
      p->around = AROUND;
    } else if (b.hit) alight(p, b.hit, came);
    return;
  }
  int landed = (b.hit >> (p->up ^ 1)) & 1;
  to_frame(p->up, p->vel, l);
  if (!landed && was_grounded && l[2] <= 0 && step_down(p, &b)){
    /* Walking down a step: stay on the ground if it is close. */
    if (b.passed){
      come_through(p, &b);
      return;
    }
    landed = 1;
  }
  if (was_grounded && landed){
    /* Steps up and down are smoothed for the camera. */
    int rise = p->pos[u] - from;
    if (fx_abs(rise) > sized(1000, n)) p->sag[u] -= rise;
  }
  p->ground = landed ? b.under : ON_NOTHING;
  if (!landed){
    p->grounded = 0;
    p->air_ticks++;
    return;
  }
  if (!p->grounded && falling < -3000){
    cue_at(CUE_LAND, p->pos);
    step_along(p->sag, p->up, sized(fx_max(falling * 2, -20000), n));
  }
  p->grounded = 1;
  p->air_ticks = 0;
  p->thrown = 0;
  /* Steps are taken by walking, not by being moved or held up. */
  int go[2];
  to_frame(p->up, p->vel, l);
  for (int a = 0; a < 2; a++) go[a] = sized(fx_min(fx_abs(l[a]), fx_abs(l[a] - belt[a])), -n);
  int before = p->stride / 131072;
  p->stride += fx_max(go[0], go[1]) + (fx_min(go[0], go[1]) >> 1);
  if (p->stride / 131072 != before) cue_at(CUE_STEP, p->pos);
}

/* Somebody else's down may rule where they are now. */
static void check_plumb(struct Player* p){
  int eye[3];
  you_eye(p, eye);
  int up = world_plumb(eye, p->up);
  if (up != p->up) player_upright(p, up);
}

/* The floor of a pit is memory nobody mapped, and so is the inside of a wall,
 * into which nobody can get, as far as anybody knows. */
static void check_place(struct Player* p){
  int eye[3];
  if (p->ground == ON_WALL && p->grounded && !world->hush && over_void(p->pos, p->up)) player_die(DEATH_VOID);
  you_eye(p, eye);
  p->lost = body_in_room(eye) ? 0 : p->lost + 1;
  if (p->lost > LOST_LIMIT) player_die(DEATH_VOID);
}

void player_act(struct Player* p, struct Input* in, int pressed){
  p->yaw = (p->yaw + in->turn) & 65535;
  int pitch = p->pitch + in->look;
  if (fx_abs(p->pitch) <= LOOK_LIMIT) pitch = fx_clamp(pitch, -LOOK_LIMIT, LOOK_LIMIT);
  else if (fx_abs(pitch) > fx_abs(p->pitch)) pitch = p->pitch;
  p->pitch = pitch;
  if (in->look || in->turn || FLOATING) p->level = 0;
  p->recoil++;
  p->walked = in->buttons & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT | IN_JUMP) ? 0 : p->walked + 1;
  p->looked = in->look || in->turn ? 0 : p->looked + 1;
  world_of(p->pos);
  if (p->bench){
    rest(p, in);
    return;
  }
  if (p == &you[eyes]){
    if (pressed & IN_FIRE0) fire(p, 0);
    if (pressed & IN_FIRE1) fire(p, 1);
  }
  if (pressed & IN_USE) use(p);
  if (p->held && (pressed & IN_JUMP)){
    p->held = 0;
    p->torn = 2;
    cue_at(CUE_LET_GO, p->pos);
  }
  if (p->bench) return;
  if (p->held){
    hang(p);
    return;
  }
  check_plumb(p);
  if (world->draught && FLOATING){
    if (p->adrift && (pressed & IN_JUMP)) kick(p);
    else waft(p);
  }
  move(p, in);
  world_of(p->pos);
  check_place(p);
}

void player_ease(struct Player* p){
  int still = sized(40, p->size);
  if (!p->bench) for (int a = 0; a < 3; a++){
    p->sag[a] -= p->sag[a] / 7;
    if (fx_abs(p->sag[a]) < still) p->sag[a] = 0;
  }
  if (p->level){
    p->level--;
    p->pitch -= p->pitch / 12;
  }
  p->roll -= p->roll / (p->adrift ? 40 : 9);     /* who floats is in no hurry */
  if (fx_abs(p->roll) < 30) p->roll = 0;
}

void player_new(struct Player* p){
  int* z = (int*)p;
  for (int i = sizeof(struct Player) / 4; i > 0; i--) *z++ = 0;
  p->up = 4;
  p->holding = -1;
  p->ground = ON_NOTHING;
  p->recoil = 1000;
}

void players_join(void){
  if (nyou < 2) return;
  if (you[1].holding >= 0) dissolve(you[1].holding);   /* what they take along is lost */
  cue_at(CUE_JOIN, you[1].pos);
  nyou = 1;
  eyes = 0;
}

int player_own_number(struct Player* p){ return p->lent ? p->before : p->number; }
