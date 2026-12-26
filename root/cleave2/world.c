/* One tick of the regions: signals, boxes and machinery. The players are in
 * player.c, what goes along straight lines in beam.c. */
#include "fx.h"
#include "level.h"
#include "render.h"
#include "clefts.h"
#include "world.h"
#include "body.h"
#include "parts.h"

#define DOOR_SPEED 3641              /* of 65536 per tick: 0.3 s */
#define BUTTON_SPEED 8192
#define BURN_LIMIT 45
#define PLATE_HALF 29491             /* a plate is 0.9 m wide */
#define PLATE_FEEL 32768             /* and feels what is over any of its tile, */
#define PLATE_NEAR 14746             /* up to this far from the wall */
#define PLATE_HIGH 6554              /* its height, and how much of that remains */
#define PLATE_LOW 1966
#define PAD_HALF 29491
#define PAD_HIGH 9830
#define PEDESTAL_HALF 9830
#define PEDESTAL_HIGH 68813
#define LIFT_THICK 13107
#define LIFT_SPEED 131072            /* 2 m a second, if it does not say */
#define DECK_HALF 32768              /* what a machine covers of its wall; see things.c */
#define EYELET_HALF 27525            /* the same for what beams come from and go to */
#define BUS_HALF 40632
#define SOUL_HALF 13107              /* the light of a thread, if it does not say how large */
#define CALL_SPEED 393216            /* 6 m a second, if it does not say */

struct World worlds[SLOTS];
struct World* world;
int world_memory[MAX_REGIONS];
int world_alone;
struct Cue cues[MAX_CUES];
int ncues;

static int last_buttons;

static void turn_page(void);
static void run_things(void);

/* How many times shorter a flight is for bodies of size -2 .. 2, for whom
 * things fall at other rates: 2^(-size/2), Q12. */
static int flight[5] = {8192, 5793, 4096, 2896, 2048};

void world_of(int* at){
  world = &worlds[fx_clamp(SLOT_OF(at[0]), 0, SLOTS - 1)];
}

void cue_at(int what, int* at){
  if (ncues == MAX_CUES) return;
  struct Cue* c = &cues[ncues++];
  c->what = what;
  c->slot = SLOT_OF(at[0]);
  for (int a = 0; a < 3; a++) c->at[a] = at[a];
}

void event_at(int n, int* at){
  if (n <= 0 || n >= 128) return;
  if (world->fired_events[n >> 5] & (1 << (n & 31))) return;
  world->fired_events[n >> 5] |= 1 << (n & 31);
  cue_at(CUE_EVENT + n, at);
}

/* A thing does what its author has a story for. */
static void event(struct Thing* t){ event_at(t->def->event, t->pos); }

/* Tell what happens at thing t to whoever makes sounds and sparks. */
static void cue(int what, struct Thing* t){ cue_at(what, t->pos); }

int sky_ticks;

int weight(int size){ return sized(GRAVITY * (HUSH_FULL - world->hush) / HUSH_FULL, size); }

int driven(struct LevelEntity* d){
  for (int i = 0; i < 4; i++){
    int s = d->in[i];
    if (s > 0 && !world->was_signal[s]) return 0;
    if (s < 0 && world->was_signal[-s]) return 0;
  }
  return 1;
}

/* Whether a prop or a light is there at all. */
int present(struct LevelEntity* d){
  if (d->p[6] > 1) return world->was_signal[d->p[6] - 1];
  return d->p[6] == 0 || driven(d);
}

int touching(int* alo, int* ahi, int* blo, int* bhi){
  return alo[0] < bhi[0] && ahi[0] > blo[0] && alo[1] < bhi[1] && ahi[1] > blo[1] && alo[2] < bhi[2] && ahi[2] > blo[2];
}

void box_extent(struct Thing* t){
  int half = sized(CUBE_HALF, t->size);
  for (int a = 0; a < 3; a++){
    t->lo[a] = t->pos[a] - half;
    t->hi[a] = t->pos[a] + half;
  }
}

/* A side that is meant to lie in the plane of a wall does, although the numbers of
 * the region's text are rounded: a body that slides along would catch on the
 * smallest edge. */
static int on_plane(int v){
  int off = ((v + 16) & 65535) - 16;
  return off <= 16 ? v - off : v;
}

/* The extent of what stands at pos with its foot on a wall: so far to its two
 * level sides, down and up. */
static void standing(int* pos, int up, int across, int along, int below, int above, int* lo, int* hi){
  int a = up_axes[up][0];
  int b = up_axes[up][1];
  int u = up >> 1;
  lo[a] = pos[a] - across;
  hi[a] = pos[a] + across;
  lo[b] = pos[b] - along;
  hi[b] = pos[b] + along;
  lo[u] = pos[u] - ((up & 1) ? above : below);
  hi[u] = pos[u] + ((up & 1) ? below : above);
  for (int i = 0; i < 3; i++){
    lo[i] = on_plane(lo[i]);
    hi[i] = on_plane(hi[i]);
  }
}

int holder_of(int i){
  for (int k = 0; k < nyou; k++) if (you[k].holding == i && &worlds[SLOT_OF(you[k].pos[0])] == world) return k;
  return -1;
}

/* The plumb of a region in whose space a point is, one that hangs or one that is
 * drawn in; 0 if there is none. */
static struct Thing* plumb_at(struct World* o, int* at, int hangs){
  for (int i = 0; i < o->nthings; i++){
    struct Thing* t = &o->thing[i];
    if (t->type != ENT_PLUMB || (t->on != 0) != hangs) continue;
    if (at[0] > t->lo[0] && at[0] < t->hi[0] && at[1] > t->lo[1] && at[1] < t->hi[1] && at[2] > t->lo[2] && at[2] < t->hi[2]) return t;
  }
  return 0;
}

int world_plumb(int* at, int up){
  int k = SLOT_OF(at[0]);
  if (k < 0 || k >= SLOTS || !slots[k].nx) return up;
  struct World* o = &worlds[k];
  if (o->hush > HUSH_FULL / 2) return up;        /* its wire is slack */
  if (slots[k].h->plumb >= 0) return slots[k].h->plumb;
  struct Thing* t = plumb_at(o, at, 1);
  return t ? t->up : up;
}

/* ---- setting up ---- */

/* Keep clefts from opening where a machine is fixed to the floor or a wall. */
static void take_space(struct Thing* t){
  int dir = t->up ^ 1;
  int half = 0;
  int lo[3];
  int hi[3];
  if (t->type == ENT_PLATE) half = sized(DECK_HALF, t->size);
  else if (t->type == ENT_PAD) half = sized(PAD_HALF, t->size);
  else if (t->type == ENT_EMITTER || t->type == ENT_RECEIVER || t->type == ENT_BUS || t->type == ENT_STILL){
    half = t->type == ENT_BUS ? BUS_HALF : EYELET_HALF;
    dir = t->def->dir ^ 1;
  } else if (t->type != ENT_PEDESTAL && t->type != ENT_LIFT && t->type != ENT_BENCH) return;
  for (int a = 0; a < 3; a++){
    int more = a == (dir >> 1) ? 0 : half;
    lo[a] = half ? t->pos[a] - more : t->lo[a];
    hi[a] = half ? t->pos[a] + more : t->hi[a];
  }
  cleft_avoid(dir, lo, hi);
}

/* Put a box where it is dropped. */
static void place_box(struct Thing* t){
  t->up = world_plumb(t->def->pos, t->def->up);
  t->size = t->def->scale;
  for (int a = 0; a < 3; a++){
    t->pos[a] = t->def->pos[a];
    t->vel[a] = 0;
  }
  step_along(t->pos, t->def->up, sized(CUBE_HALF, t->size));
  t->top = t->up;
  t->yaw = t->def->p[1] * 182;                   /* degrees */
  t->ground = ON_NOTHING;
  t->mouth[0] = 0;
  t->lost = 0;
  t->held = 0;
  t->torn = 0;
  box_extent(t);
}

/* The end that belongs to a pair, gate or fork. */
static void place_end(struct Thing* t){
  struct LevelEntity* d = t->def;
  int wide = d->size[0] ? d->size[0] : ONE_M;
  int tall = d->size[1] ? d->size[1] : 2 * ONE_M;
  t->end = cleft_add(d->pos, d->dir, d->up, d->scale, wide, tall, d->type != ENT_FORK && d->p[d->type == ENT_GATE ? 3 : 1]);
  if (t->end >= 0) cleft[t->end].number = d->p[0];
}

/* Make mates of the ends of pairs, and of the three of a fork. */
static void join_ends(void){
  for (int i = 0; i < world->nthings; i++){
    struct Thing* a = &world->thing[i];
    if (a->end < 0 || (a->type != ENT_PAIR && a->type != ENT_FORK)) continue;
    for (int k = 0; k < world->nthings; k++){
      struct Thing* b = &world->thing[k];
      if (k == i || b->type != a->type || b->end < 0 || b->def->p[0] != a->def->p[0]) continue;
      if (a->type == ENT_PAIR){
        if (k > i) cleft_join(a->end, b->end);
      } else if (a->def->p[1] == 0){
        cleft[b->end].one_way = 1;
        if (b->def->p[1] == 1) cleft_join(a->end, b->end);
        else cleft[a->end].fork = b->end;
      }
    }
  }
}

/* Whose memory a logic with p4 reads and writes: that of its own region or, with
 * p5, of region p5 - 1. */
static int memory_of(struct LevelEntity* d, int slot){
  int region = d->p[5] ? d->p[5] - 1 : slots[slot].region;
  return fx_clamp(region, 0, MAX_REGIONS - 1);
}

void memory_mark(int slot, int bit){
  world_memory[fx_clamp(slots[slot].region, 0, MAX_REGIONS - 1)] |= bit;
}

void world_open(int slot){
  struct Slot* s = &slots[slot];
  struct World* was = world;
  world = &worlds[slot];
  int* z = (int*)world;
  for (int i = sizeof(struct World) / 4; i > 0; i--) *z++ = 0;
  for (int i = 0; i < s->h->nent && world->nthings < MAX_THINGS; i++){
    struct LevelEntity* d = &s->ents[i];
    if (d->type == ENT_START) continue;
    struct Thing* t = &world->thing[world->nthings++];
    int* half = d->size;
    int n = d->scale;
    t->type = d->type;
    t->def = d;
    t->up = d->up;
    t->size = n;
    t->ground = ON_NOTHING;
    t->end = -1;
    for (int a = 0; a < 3; a++) t->pos[a] = d->pos[a];
    /* As a rule: a room above its pos. */
    standing(t->pos, 4, half[0] >> 1, half[1] >> 1, 0, half[2], t->lo, t->hi);
    if (d->type == ENT_DOOR) t->solid = 1;
    else if (d->type == ENT_PLATE){
      t->solid = 1;
      standing(t->pos, t->up, sized(PLATE_HALF, n), sized(PLATE_HALF, n), 0, sized(PLATE_HIGH, n), t->lo, t->hi);
    } else if (d->type == ENT_PAD){
      standing(t->pos, t->up, sized(PAD_HALF, n), sized(PAD_HALF, n), 0, sized(PAD_HIGH, n), t->lo, t->hi);
    } else if (d->type == ENT_PEDESTAL){
      t->solid = 1;
      standing(t->pos, t->up, sized(PEDESTAL_HALF, n), sized(PEDESTAL_HALF, n), 0, sized(PEDESTAL_HIGH, n), t->lo, t->hi);
    } else if (d->type == ENT_LIFT){
      t->solid = 1;
      standing(t->pos, t->up, half[up_axes[t->up][0]] >> 1, half[up_axes[t->up][1]] >> 1, LIFT_THICK, 0, t->lo, t->hi);
    } else if (d->type == ENT_SOUL){
      int r = half[0] ? half[0] >> 1 : SOUL_HALF;
      for (int a = 0; a < 3; a++){
        t->lo[a] = t->pos[a] - r;
        t->hi[a] = t->pos[a] + r;
      }
    } else if (d->type == ENT_CALL){
      t->home = 1;
    } else if (d->type == ENT_TOOL){
      standing(t->pos, t->up, ONE_M / 3, ONE_M / 3, 0, ONE_M, t->lo, t->hi);
    } else if (d->type == ENT_BENCH || (d->type == ENT_PROP && d->p[7])){
      t->solid = 1;
      standing(t->pos, t->up, half[up_axes[t->up][0]] >> 1, half[up_axes[t->up][1]] >> 1, 0, half[t->up >> 1], t->lo, t->hi);
    } else if (d->type == ENT_BOX){
      t->solid = 1;
      place_box(t);
      if (d->p[2]){
        /* Waits for its signal before it drops the first time. */
        t->solid = 0;
        t->home = 1;
      }
    } else if (d->type == ENT_PAIR || d->type == ENT_GATE || d->type == ENT_FORK) place_end(t);
    else if (d->type == ENT_KEEP && (world_memory[fx_clamp(s->region, 0, MAX_REGIONS - 1)] & MEMORY_KEPT)) t->type = ENT_NONE;
    else if (d->type == ENT_LOGIC && d->p[4]) t->on = (world_memory[memory_of(d, slot)] >> (d->p[4] - 1)) & 1;
    take_space(t);
  }
  join_ends();
  world = was;
}

/* Where world_store was last called: a slot, and the region in it, -1 for none. */
static int stored_slot;
static int stored_region = -1;

void world_close(int slot){
  if (slot == stored_slot) stored_region = -1;   /* read again its ends have other numbers */
  cleft_forget(slot);
  worlds[slot].nthings = 0;
  worlds[slot].nbeams = 0;
}

void world_new(void){
  world = worlds;
  nyou = 1;
  eyes = 0;
  tools = 0;
  opened = 0;
  warps = 0;
  last_number = FIRST_NUMBER;
  ncues = 0;
  last_buttons = -1;                 /* what is held already does not count as pressed */
  for (int i = 0; i < END_PLAYER; i++) cleft_close(i);
  player_new(&you[0]);
}

void world_enter(int slot){
  struct Slot* s = &slots[slot];
  struct Player* p = &you[0];
  int number = player_own_number(p);
  world = &worlds[slot];
  nyou = 1;
  eyes = 0;
  last_buttons = -1;
  player_new(p);
  p->number = number;
  for (int i = 0; i < s->h->nent; i++){
    struct LevelEntity* d = &s->ents[i];
    if (d->type != ENT_START) continue;
    for (int a = 0; a < 3; a++) p->pos[a] = d->pos[a];
    p->up = world_plumb(d->pos, d->up);
    p->size = d->scale;
    p->yaw = (d->p[0] * 182) & 65535;            /* degrees */
    /* What it was made to be played with. In the game people bring that along. */
    if (d->p[1] && world_alone) tools = d->p[1] - 1;
    return;
  }
}

void world_enter_by(int slot, int gate){
  struct Player* p = &you[0];
  world_enter(slot);
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    int ahead[3];
    int l[3];
    if (t->type != ENT_GATE || t->def->p[0] != gate || t->end < 0) continue;
    /* On its sill, a step into the room, and with it in their back. */
    for (int a = 0; a < 3; a++){
      p->pos[a] = t->pos[a];
      ahead[a] = 0;
    }
    p->up = world_plumb(t->pos, t->up);
    p->size = t->size;
    step_along(p->pos, t->up, -cleft[t->end].half_h);
    step_along(p->pos, t->def->dir ^ 1, sized(ONE_M * 5 / 4, t->size));
    step_along(ahead, t->def->dir ^ 1, ONE_M);
    to_frame(p->up, ahead, l);
    p->yaw = fx_atan2(l[1], l[0]);
    return;
  }
}

void world_settle(int slot, int ticks){
  struct World* was = world;
  world = &worlds[slot];
  while (ticks-- > 0){
    turn_page();
    run_things();
  }
  world->time = 0;
  ncues = 0;
  world = was;
}

/* ---- going back ---- */

static struct World stored;
static struct Player stored_you[MAX_YOU];
static struct Cleft stored_cleft[END_PLAYER];
static int stored_nyou;
static int stored_eyes;

/* Copy whole words. */
static void copy_words(void* to, void* from, int bytes){
  int* a = (int*)to;
  int* b = (int*)from;
  for (int i = bytes >> 2; i > 0; i--) *a++ = *b++;
}

void world_store(void){
  stored_slot = SLOT_OF(you[0].pos[0]);
  stored_region = slots[stored_slot].region;
  copy_words(&stored, &worlds[stored_slot], sizeof(struct World));
  copy_words(stored_you, you, MAX_YOU * sizeof(struct Player));
  copy_words(stored_cleft, cleft, END_PLAYER * sizeof(struct Cleft));
  stored_nyou = nyou;
  stored_eyes = eyes;
}

int world_recall(void){
  if (slots[stored_slot].region != stored_region || !slots[stored_slot].nx) return 0;
  world = &worlds[stored_slot];
  int time = world->time;
  copy_words(world, &stored, sizeof(struct World));
  copy_words(you, stored_you, MAX_YOU * sizeof(struct Player));
  world->time = time;
  nyou = stored_nyou;
  eyes = stored_eyes;
  ncues = 0;
  last_buttons = -1;                 /* what is still held does not count as pressed */
  for (int i = 0; i < nyou; i++) for (int a = 0; a < 3; a++) you[i].vel[a] = 0;
  cleft_recall(stored_cleft);
  return 1;
}

int world_safe(void){
  if (world->hush) return 0;
  for (int k = 0; k < nyou; k++){
    struct Player* p = &you[k];
    int half = sized(BODY_HALF, p->size) - 64;
    if (!p->grounded || p->ground != ON_WALL || p->burn || p->dead || p->held || p->bench) return 0;
    /* Nor is a wall a place to come back to if a plumb will take whoever stands
     * there off it: one that is drawn in for now, or the one whose space they have
     * just walked into. */
    int eye[3];
    you_eye(p, eye);
    for (int on = 0; on < 2; on++){
      struct Thing* plumb = plumb_at(world, eye, on);
      if (plumb && plumb->up != p->up) return 0;
    }
    for (int i = 0; i < 4; i++){
      int below[3];
      for (int a = 0; a < 3; a++) below[a] = p->pos[a];
      below[up_axes[p->up][0]] += (i & 1) ? half : -half;
      below[up_axes[p->up][1]] += (i & 2) ? half : -half;
      if (over_void(below, p->up)) return 0;     /* a pit may lie level with the stone beside it */
      if (cleft_at(below, p->up ^ 1)) return 0;  /* the rim of an end draws in who stands there */
      step_along(below, p->up, -64);
      if (body_in_room(below)) return 0;
    }
  }
  return 1;
}

/* ---- boxes ---- */

void dissolve(int i){
  struct Thing* t = &world->thing[i];
  int k = holder_of(i);
  if (t->home) return;
  if (k >= 0) you[k].holding = -1;
  t->solid = 0;
  t->home = BOX_RETURN;
  cue(CUE_GONE, t);
}

/* A loose box whose middle is over an end in its floor tips in, instead of lying
 * on the rim, for an end is not much wider than a box; if it was put down there,
 * also when it misses by a little. And it falls straight, or
 * after a long fall on the other side it would be far from where one expects it.
 * One that is thrown across is only passing by. */
#define TIP_FAR 196608               /* from 3 m above it on */
#define TIP_SPEED 1966               /* 1.8 m a second */
#define TIP_PASSING 3277             /* 3 m a second */
#define TIP_MISSED 13107             /* 0.2 m */
static void tip_in(struct Thing* t){
  int half = sized(CUBE_HALF, t->size);
  if (world->hush) return;
  for (int k = 0; k < nends; k++){
    struct Cleft* c = &cleft[k];
    int front;
    int r;
    int u;
    if (c->dir != (t->up ^ 1) || !cleft_leads(k) || c->one_way || !cleft_lets(k, t->size)) continue;
    cleft_local(c, t->pos, &front, &r, &u);
    int across = c->half_w - half - 1024;
    int along = c->half_h - half - 1024;
    if (front < 0 || front > sized(TIP_FAR, t->size) || across < 0 || along < 0) continue;
    int missed = t->ground == ON_WALL ? sized(TIP_MISSED, t->size) : 0;
    if (fx_abs(r) >= c->half_w + missed || fx_abs(u) >= c->half_h + missed) continue;
    int passing = sized(TIP_PASSING, t->size);
    if (fx_abs(t->vel[c->right >> 1]) > passing || fx_abs(t->vel[c->up >> 1]) > passing) continue;
    int most = sized(TIP_SPEED, t->size);
    int dr = fx_clamp(fx_clamp(r, -across, across) - r, -most, most);
    int du = fx_clamp(fx_clamp(u, -along, along) - u, -most, most);
    t->vel[c->right >> 1] = (c->right & 1) ? -dr : dr;
    t->vel[c->up >> 1] = (c->up & 1) ? -du : du;
    return;
  }
}

/* Move a box by one tick: carried, held by still light, falling or lying; back
 * at its chute after a while if it got lost. */
static void move_box(int i){
  struct Thing* t = &world->thing[i];
  if (t->on > 0) t->on--;
  if (t->home){
    /* Gone: count down, then drop from the place it started. */
    if (!driven(t->def)) return;
    if (--t->home) return;
    place_box(t);
    t->solid = 1;
    return;
  }
  int k = holder_of(i);
  if (k >= 0) player_carry(&you[k]);
  if (k >= 0 && you[k].holding != i) k = -1;
  if (k < 0){
    if (t->held) return;
    t->up = world_plumb(t->pos, t->up);
    int v[3];
    int belt[3];
    int l[3];
    int most = sized(FALL_MAX, t->size);
    to_frame(t->up, t->vel, v);
    if (t->ground != ON_NOTHING){
      ground_speed(t->ground, l);
      to_frame(t->up, l, belt);
      for (int a = 0; a < 2; a++){
        int left = belt[a] - v[a];
        /* The last bit at once: a fifth of it is nothing, and it would creep on. */
        v[a] = fx_abs(left) < 5 ? belt[a] : v[a] + left / 5;
      }
    }
    v[2] = fx_max(v[2] - weight(t->size), -most);
    from_frame(t->up, v, t->vel);
    tip_in(t);
  }
  struct Body b;
  int half = sized(CUBE_HALF, t->size);
  int l[3];
  b.pos = t->pos;
  b.vel = t->vel;
  b.up = t->up;
  b.size = t->size;
  b.half = half;
  b.low = half;
  b.tall = half;
  b.ref = 0;
  b.who = i;
  b.mouth = t->mouth;
  b.skip = -1;
  b.climb = 0;
  body_unstick(&b);
  to_frame(t->up, t->vel, l);
  int falling = sized(l[2], -t->size);
  body_move(&b);
  if (b.passed){
    int up = world_plumb(t->pos, b.up);
    t->size = b.size;
    box_turn(t, b.passed - 1, t->yaw, t->top, up);
    b.hit = 0;
    if (&worlds[SLOT_OF(t->pos[0])] != world){
      dissolve(i);                               /* boxes stay in their region */
      return;
    }
  }
  for (int a = 0; a < 3; a++) if (b.hit & (3 << (a*2))) t->vel[a] = 0;
  int landed = (b.hit >> (t->up ^ 1)) & 1;
  t->ground = landed ? b.under : ON_NOTHING;
  if (landed && falling < -4000 && k < 0) cue(CUE_THUD, t);
  box_extent(t);
  /* The bottom of a pit takes boxes too. */
  if (t->ground == ON_WALL){
    int foot[3];
    for (int a = 0; a < 3; a++) foot[a] = t->pos[a];
    step_along(foot, t->up, -sized(CUBE_HALF, t->size));
    if (over_void(foot, t->up)) dissolve(i);
  }
  t->lost = body_in_room(t->pos) ? 0 : t->lost + 1;
  if (t->lost > LOST_LIMIT) dissolve(i);
}

/* A call flies on in the direction it has, through passages, and through people;
 * only still light holds it. When it meets anything else it fades, and is back
 * where it began. It is there while it is driven: several of them in a row, each
 * with its signals, are one call that does not have to begin at the beginning. */
static void move_call(int i){
  struct Thing* t = &world->thing[i];
  struct Body b;
  if (!driven(t->def)){
    t->home = 1;                                 /* nobody is calling, or not from here */
    return;
  }
  if (t->held) return;
  if (t->home){
    if (--t->home) return;
    int speed = (t->def->p[3] ? t->def->p[3] : CALL_SPEED) / TICKS;
    for (int a = 0; a < 3; a++){
      t->pos[a] = t->def->pos[a];
      t->vel[a] = 0;
    }
    t->size = t->def->scale;
    t->mouth[0] = 0;
    step_along(t->vel, t->def->dir, speed);
  }
  int half = sized(SOUL_HALF, t->size);
  b.pos = t->pos;
  b.vel = t->vel;
  b.up = 4;
  b.size = t->size;
  b.half = half;
  b.low = half;
  b.tall = half;
  b.ref = 0;
  b.who = i;
  b.mouth = t->mouth;
  b.skip = -1;
  b.climb = 0;
  body_move(&b);
  if (b.passed){
    t->size = b.size;
    cue(CUE_WARP, t);
    if (&worlds[SLOT_OF(t->pos[0])] != world) b.hit = 1;   /* it stays in its region */
  }
  half = sized(SOUL_HALF, t->size);
  for (int a = 0; a < 3; a++){
    t->lo[a] = t->pos[a] - half;
    t->hi[a] = t->pos[a] + half;
  }
  if (!b.hit) return;
  cue(CUE_GONE, t);
  t->home = BOX_RETURN;
}

/* ---- machines ---- */

/* Whether somebody or a box is inside an extent; only those count that are of
 * a size and have some way for up, unless that is -1. */
static int occupied(int* lo, int* hi, int size, int up){
  int blo[3];
  int bhi[3];
  for (int i = 0; i < nyou; i++){
    struct Player* p = &you[i];
    if (p->dead || p->size < size || (up >= 0 && p->up != up)) continue;
    you_extent(p, blo, bhi);
    if (touching(lo, hi, blo, bhi)) return 1;
  }
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (t->type != ENT_BOX || !t->solid || t->size < size || (up >= 0 && t->up != up)) continue;
    if (touching(lo, hi, t->lo, t->hi)) return 1;
  }
  return 0;
}

/* The first living player inside an extent, or 0. */
static struct Player* visitor(int* lo, int* hi){
  int plo[3];
  int phi[3];
  for (int i = 0; i < nyou; i++){
    you_extent(&you[i], plo, phi);
    if (!you[i].dead && touching(lo, hi, plo, phi)) return &you[i];
  }
  return 0;
}

/* Move a number towards a target by at most a step. */
static void approach(int* v, int target, int step){
  if (*v < target) *v = fx_min(*v + step, target);
  else *v = fx_max(*v - step, target);
}

/* Who is carried by a lift: whatever rests on it, on something that does, and
 * so on. */
static char rides[MAX_THINGS];
static int you_ride;

/* Whether something with this ground stands on thing i or on something that
 * rides on it. */
static int on_board(int ground, int i){
  if (ground == i) return 1;
  if (ground >= ON_YOU) return (you_ride >> (ground - ON_YOU)) & 1;
  return ground >= 0 && rides[ground];
}

/* Find everybody and everything that stands on thing i, directly or on one
 * another. */
static void find_riders(int i){
  int more = 1;
  you_ride = 0;
  for (int k = 0; k < world->nthings; k++) rides[k] = 0;
  while (more){
    more = 0;
    for (int k = 0; k < world->nthings; k++){
      struct Thing* t = &world->thing[k];
      if (t->type != ENT_BOX || rides[k] || !t->solid || t->held || !on_board(t->ground, i) || holder_of(k) >= 0) continue;
      rides[k] = 1;
      more = 1;
    }
    for (int k = 0; k < nyou; k++){
      struct Player* p = &you[k];
      if (((you_ride >> k) & 1) || p->dead || p->held || &worlds[SLOT_OF(p->pos[0])] != world || !on_board(p->ground, i)) continue;
      you_ride |= 1 << k;
      more = 1;
    }
  }
}

/* Whether a lift that moves by go is stopped: it would then be in somebody who
 * does not ride on it, or press a rider into a wall. */
static int blocked(struct Thing* lift, int* go){
  int lo[3];
  int hi[3];
  int blo[3];
  int bhi[3];
  for (int a = 0; a < 3; a++){
    lo[a] = lift->lo[a] + go[a];
    hi[a] = lift->hi[a] + go[a];
  }
  for (int k = 0; k < nyou; k++){
    struct Player* p = &you[k];
    if (p->dead) continue;
    you_extent(p, blo, bhi);
    if ((you_ride >> k) & 1){
      for (int a = 0; a < 3; a++){
        blo[a] += go[a];
        bhi[a] += go[a];
      }
      if (body_stuck(blo, bhi, ON_YOU + k, ALL_THINGS, p->size)) return 1;
    } else if (touching(lo, hi, blo, bhi)) return 1;
  }
  for (int k = 0; k < world->nthings; k++){
    struct Thing* t = &world->thing[k];
    if (t->type != ENT_BOX || !t->solid) continue;
    if (rides[k]){
      for (int a = 0; a < 3; a++){
        blo[a] = t->lo[a] + go[a];
        bhi[a] = t->hi[a] + go[a];
      }
      if (body_stuck(blo, bhi, k, ALL_THINGS, t->size)) return 1;
    } else if (touching(lo, hi, t->lo, t->hi)) return 1;
  }
  return 0;
}

/* Move a lift, and whoever is on it along with it. The light of a thread moves
 * in the same way between two places, but nobody rides on that. */
static void move_lift(int i){
  struct Thing* t = &world->thing[i];
  struct LevelEntity* d = t->def;
  int go[3];
  int goal = driven(d) ? 65536 : 0;
  int len = 0;
  if (t->held) return;
  for (int a = 0; a < 3; a++) len = fx_max(len, fx_abs(d->p[a] - d->pos[a]));
  int speed = d->p[3] ? d->p[3] : LIFT_SPEED;    /* metres per second */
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
  int any = 0;
  for (int a = 0; a < 3; a++){
    go[a] = d->pos[a] + fx_mul16(d->p[a] - d->pos[a], s) - t->pos[a];
    any |= go[a];
  }
  if (any && t->solid){
    find_riders(i);
    if (blocked(t, go)) return;
  }
  t->phase = p;
  if (d->id) world->signal[d->id] |= p == 65536;
  if (!any) return;
  for (int a = 0; a < 3; a++){
    t->pos[a] += go[a];
    t->lo[a] += go[a];
    t->hi[a] += go[a];
  }
  if (!t->solid) return;
  for (int k = 0; k < nyou; k++) if ((you_ride >> k) & 1) for (int a = 0; a < 3; a++) you[k].pos[a] += go[a];
  for (int k = 0; k < world->nthings; k++){
    struct Thing* o = &world->thing[k];
    if (!rides[k]) continue;
    for (int a = 0; a < 3; a++) o->pos[a] += go[a];
    box_extent(o);
  }
}

/* Open or shut a door as its signals want; it waits for whoever stands in it,
 * and stays as it is in still light. */
static void run_door(struct Thing* t){
  int want = driven(t->def);
  if (t->held) want = t->on;
  if (want != t->on){
    t->on = want;
    cue(CUE_DOOR, t);
    if (want) event(t);
  }
  if (!t->on && t->phase > 0 && occupied(t->lo, t->hi, SIZE_MIN, -1)) want = 1;
  if (!t->held) approach(&t->phase, want ? 65536 : 0, DOOR_SPEED);
  if (t->def->id) world->signal[t->def->id] |= t->phase == 65536;
}

/* Whatever rests on a plate presses it, however little of it. */
static void run_plate(struct Thing* t){
  int lo[3];
  int hi[3];
  int was = t->on;
  int n = t->size;
  int u = t->up >> 1;
  standing(t->pos, t->up, sized(PLATE_FEEL, n), sized(PLATE_FEEL, n), 0, sized(PLATE_NEAR, n), lo, hi);
  if (!t->held) t->on = occupied(lo, hi, n, t->up);
  if (t->on != was) cue(t->on ? CUE_BUTTON_ON : CUE_BUTTON_OFF, t);
  if (t->on) event(t);
  /* Something too small only makes it give a little, once. */
  int light = !t->on && !t->held && occupied(lo, hi, n - 4, t->up);
  if (light && !t->timer) cue(CUE_TOO_SMALL, t);
  t->timer = light;
  approach(&t->phase, t->on ? 65536 : (light ? 16384 : 0), BUTTON_SPEED);
  int high = sized(PLATE_HIGH - fx_mul16(PLATE_HIGH - PLATE_LOW, t->phase), n);
  if (t->up & 1) t->lo[u] = t->pos[u] - high;
  else t->hi[u] = t->pos[u] + high;
  if (t->def->id) world->signal[t->def->id] |= t->on;
}

/* A button stays pressed for its time, or for good, and ticks while that runs
 * out. Still light stops the clock. */
static void run_pedestal(struct Thing* t){
  int most = t->def->p[0];
  if (t->on){
    if (!t->held && --t->timer <= 0){
      t->on = 0;
      cue(CUE_BUTTON_OFF, t);
    } else if (!t->held && most < FOR_GOOD && t->timer % (t->timer < 120 ? 15 : 30) == 0) cue(CUE_TICK, t);
    event(t);
  }
  approach(&t->phase, t->on ? 65536 : 0, BUTTON_SPEED);
  if (t->def->id) world->signal[t->def->id] |= t->on;
}

/* A curtain. With p0 only one may pass: for two it is a wall. */
static void run_flush(struct Thing* t){
  int any = 0;
  t->on = driven(t->def);
  struct Player* p = visitor(t->lo, t->hi);
  t->solid = t->on && t->def->p[0] && nyou > 1 && (t->solid || !p);
  if (!t->on) return;
  /* p1: it is only there for what falls into it. */
  if (p && !t->def->p[1]) for (int k = 0; k < END_PLAYER; k++) if (cleft[k].open && !cleft[k].fixed){
    cleft_close(k);
    any = 1;
  }
  if (any) cue(CUE_FLUSH, t);
  for (int k = 0; k < world->nthings; k++){
    struct Thing* o = &world->thing[k];
    if (o->type == ENT_CALL && !o->home && touching(t->lo, t->hi, o->lo, o->hi)){
      cue(CUE_GONE, o);
      o->home = BOX_RETURN;
    }
    if (o->type != ENT_BOX || !o->solid || !touching(t->lo, t->hi, o->lo, o->hi)) continue;
    dissolve(k);
    any = 1;
  }
  if (any) event(t);
}

/* A pad throws what is for up along its arc: to p0..2 in p3 ticks, for bodies
 * of size 0. */
static void run_pad(struct Thing* t){
  struct LevelEntity* d = t->def;
  int lo[3];
  int hi[3];
  int v[3];
  int l[3];
  t->on = driven(d);
  if (t->timer > 0) t->timer--;
  if (!t->on || t->held) return;
  for (int k = 0; k < nyou + world->nthings; k++){
    struct Player* p = k < nyou ? &you[k] : 0;
    struct Thing* o = &world->thing[p ? 0 : k - nyou];
    int size = p ? p->size : o->size;
    int* pos = p ? p->pos : o->pos;
    int* vel = p ? p->vel : o->vel;
    if (p){
      you_extent(p, lo, hi);
      to_frame(p->up, vel, l);
      if (p->dead || p->held || p->up != t->up || l[2] > 0) continue;
    } else {
      if (o->type != ENT_BOX || !o->solid || o->held || o->up != t->up || o->ground == ON_NOTHING || holder_of(k - nyou) >= 0) continue;
      for (int a = 0; a < 3; a++){
        lo[a] = o->lo[a];
        hi[a] = o->hi[a];
      }
    }
    if (!touching(t->lo, t->hi, lo, hi)) continue;
    /* Speed that lands on the target after n ticks of flight. */
    int n = fx_max(((d->p[3] ? d->p[3] : THROW_TICKS) * flight[size + 2] + 2048) >> 12, 1);
    int to[3];
    for (int a = 0; a < 3; a++) to[a] = d->p[a];
    if (!p) step_along(to, t->up, sized(CUBE_HALF, size));
    for (int a = 0; a < 3; a++) v[a] = (to[a] - pos[a]) / n;
    step_along(v, t->up, sized(GRAVITY, size) * (n + 1) / 2);
    for (int a = 0; a < 3; a++) vel[a] = v[a];
    step_along(pos, t->up, 2048);
    if (p){
      p->grounded = 0;
      p->thrown = n;
    } else o->ground = ON_NOTHING;
    t->timer = 20;
    cue(CUE_PAD, t);
    event(t);
  }
}

/* What kinds of ENT_LOGIC there are, by p0. */
#define LOGIC_AND 0
#define LOGIC_LATCH 1                /* stays on */
#define LOGIC_OR 2
#define LOGIC_DELAY 3                /* p1 ticks after it was driven */
#define LOGIC_CLOCK 4                /* on for p2 of p1 ticks, from p3 on */
#define LOGIC_COUNT 5                /* how many are on */
#define LOGIC_TOGGLE 6               /* changes each time it is driven anew */
#define LOGIC_MEMORY 7               /* on while bit p4 is set in the memory of region p5 */
/* p4 is 1 + a bit of the region's memory that is set as it comes on: a latch with
 * it is on from the beginning when the region is entered again. p5 is 1 + the
 * region whose memory that is, or 0 for its own. */
static void run_logic(struct Thing* t){
  struct LevelEntity* d = t->def;
  int kind = d->p[0];
  int was = t->on;
  int in = driven(d);
  if (kind == LOGIC_LATCH) in |= was;
  else if (kind == LOGIC_MEMORY) in &= (world_memory[memory_of(d, SLOT_OF(t->pos[0]))] >> (d->p[4] - 1)) & 1;
  else if (kind == LOGIC_OR || kind == LOGIC_COUNT){
    int n = 0;
    for (int k = 0; k < 4; k++) if (d->in[k] > 0) n += world->was_signal[d->in[k]] != 0;
    in = kind == LOGIC_OR ? n != 0 : n;
  } else if (kind == LOGIC_DELAY){
    t->timer = in ? fx_min(t->timer + 1, d->p[1]) : 0;
    in = in && t->timer >= d->p[1];
  } else if (kind == LOGIC_CLOCK) in = in && (world->time + d->p[3]) % d->p[1] < d->p[2];
  else if (kind == LOGIC_TOGGLE){
    int before = t->timer;
    t->timer = in;
    in = in && !before ? 1 - was : was;
  }
  t->on = in;
  if (in && !was){
    event(t);
    if (d->p[4]) world_memory[memory_of(d, SLOT_OF(t->pos[0]))] |= 1 << (d->p[4] - 1);
  }
  if (d->id) world->signal[d->id] |= in;
}

/* An end that the player gets from the building: p0 which one, p1 its top if
 * it lies flat, p2 whether they may move it. Only while they are in the region
 * themselves: it runs behind its gates, too, and must not take their end away
 * from them in the next room. */
static void run_gift(struct Thing* t){
  struct LevelEntity* d = t->def;
  int k = d->p[0];
  int was = t->on;
  int slot = SLOT_OF(t->pos[0]);
  int here = SLOT_OF(you[0].pos[0]) == slot;
  t->on = here && driven(d);
  if (t->on && !was){
    cleft_force(k, d->pos, d->dir, (d->dir >> 1) == (d->up >> 1) ? d->p[1] : d->up, d->scale);
    cleft[k].fixed = !d->p[2];
    if (world->time > 1) cue(CUE_OPEN, t);
  } else if (!t->on && was && cleft[k].fixed && SLOT_OF(cleft[k].pos[0]) == slot){
    cleft_close(k);
    if (here) cue(CUE_FLUSH, t);
  }
}

/* The passages of the building are open while they are driven. A gate is one
 * only for somebody who is alone, and so is the way into a fork. */
static void run_passage(struct Thing* t){
  t->on = driven(t->def) && t->end >= 0;
  if (t->type == ENT_GATE || (t->type == ENT_FORK && t->def->p[1] == 0)) t->on &= nyou == 1;
  if (t->end < 0) return;
  cleft_show(t->end, t->on);
  if (t->def->id && (cleft_leads(t->end) || (world_alone && t->on && t->type == ENT_GATE))) world->signal[t->def->id] = 1;
}

/* Whether a call is in the space of a trigger. */
static int called(struct Thing* t){
  for (int i = 0; i < world->nthings; i++){
    struct Thing* o = &world->thing[i];
    if (o->type == ENT_CALL && !o->home && touching(t->lo, t->hi, o->lo, o->hi)) return 1;
  }
  return 0;
}

/* Where one waits for the other, and where the other leaves. */
static void run_join(struct Thing* t){
  int lo[3];
  int hi[3];
  int was = t->on;
  t->on = 0;
  if (t->def->p[1]){
    /* The arch at the very end. */
    t->on = driven(t->def);
    you_extent(&you[0], lo, hi);
    if (t->on && touching(t->lo, t->hi, lo, hi)) event(t);
    return;
  }
  int open = nyou > 1 && driven(t->def);
  if (open){
    struct Player* p = &you[t->def->p[0] ? 1 : 0];
    you_extent(p, lo, hi);
    t->on = touching(t->lo, t->hi, lo, hi);
    /* An arch for small people is too low for larger ones. */
    if (t->on && t->def->p[0] && p->size > t->size){
      if (world->time % 50 == 0) cue(CUE_DENIED, t);
      t->on = 0;
    }
  }
  /* Whoever is to leave through it hears that it is open now. */
  if (t->def->p[0] && open && !t->timer) cue(CUE_ARCH, t);
  t->timer = open;
  if (t->def->p[0] == 0){
    if (t->on != was) cue(t->on ? CUE_BUTTON_ON : CUE_BUTTON_OFF, t);
    if (t->def->id) world->signal[t->def->id] |= t->on;
  } else if (t->on){
    players_join();
    event(t);
  }
}

/* What lay on the ground rises from it, slowly, when there is no weight. */
#define RISE 600                     /* 0.55 m/s */
static void lift_boxes(void){
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (t->type != ENT_BOX || t->home || t->held || holder_of(i) >= 0) continue;
    step_along(t->vel, t->up, sized(RISE, t->size));
    t->ground = ON_NOTHING;
  }
}

/* Work every machine once. Signals written now are read next tick. */
static void run_things(void){
  int hush = 0;                      /* whether there is no weight, */
  int hushed = 0;                    /* and whether there was none in the last tick */
  struct Thing* turned = 0;
  world->nbeams = 0;
  world->draught = 0;
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    struct LevelEntity* d = t->def;
    int type = t->type;
    int was = t->on;
    if (type == ENT_NONE || type == ENT_PROP || type == ENT_MOTES || type == ENT_KEEP || type == ENT_PANEL) continue;
    if (type == ENT_BOX) move_box(i);
    else if (type == ENT_LOGIC) run_logic(t);
    else if (type == ENT_DOOR) run_door(t);
    else if (type == ENT_PLATE) run_plate(t);
    else if (type == ENT_PEDESTAL) run_pedestal(t);
    else if (type == ENT_FLUSH) run_flush(t);
    else if (type == ENT_EMITTER || type == ENT_BUS || type == ENT_STILL){
      t->on = driven(d);
      if (t->on != was && type != ENT_EMITTER) cue(CUE_DOOR, t);
      if (!t->on) continue;
      if (type == ENT_EMITTER) cast_light(i);
      else if (type == ENT_BUS) cast_bus(i);
      else cast_still(i);
    } else if (type == ENT_RECEIVER){
      t->on = t->timer > 0;
      if (t->timer > 0) t->timer--;
      if (t->on != was) cue(t->on ? CUE_LIT : CUE_UNLIT, t);
      if (t->on) event(t);
      if (d->id) world->signal[d->id] |= t->on;
    } else if (type == ENT_LIFT || type == ENT_SOUL) move_lift(i);
    else if (type == ENT_BENCH && d->id){
      world->signal[d->id] |= t->on;
      if (d->p[5]) t->on = 0;           /* whoever sits there says so again in every tick */
    }
    else if (type == ENT_PAD) run_pad(t);
    else if (type == ENT_CALL) move_call(i);
    else if (type == ENT_TRIGGER){
      if ((d->p[1] ? called(t) : visitor(t->lo, t->hi) != 0) && driven(d)){
        event(t);
        t->on = 1;
      } else if (!d->p[0]) t->on = 0;            /* p0: stays on once entered */
      if (d->id) world->signal[d->id] |= t->on;
    } else if (type == ENT_HUSH){
      t->on = driven(d);
      if (t->on != was) turned = t;
      hushed |= was;
      hush |= t->on;
      if (t->on && d->p[3]) world->draught = i + 1;        /* the last of them, if there are more */
      if (t->on) event(t);
    } else if (type == ENT_CLEFT) run_gift(t);
    else if (type == ENT_PAIR || type == ENT_GATE || type == ENT_FORK) run_passage(t);
    else if (type == ENT_JOIN) run_join(t);
    else if (type == ENT_PLUMB){
      t->on = driven(d);
      if (t->on != was) cue(CUE_DOOR, t);
    } else if (type == ENT_TOOL){
      int near = 0;
      int gives = d->p[0] ? d->p[0] : 3;
      for (int a = 0; a < 3; a++) near = fx_max(near, fx_abs(you[0].pos[a] - t->pos[a]));
      if ((tools & gives) == gives) t->type = ENT_NONE;
      else if ((near < ONE_M || t->on) && !you[0].dead){       /* walked into, or taken by hand */
        tools |= gives;
        t->type = ENT_NONE;
        cue(CUE_TOOL, t);
        event(t);
      }
    } else if (type == ENT_DONE){
      /* p0: reached by its signals, not by walking into it. */
      if ((d->p[0] ? driven(d) : visitor(t->lo, t->hi) != 0) && !you[0].dead && !world->done){
        world->done = 1;
        cue(CUE_DONE, t);
        event(t);
      }
      if (d->id) world->signal[d->id] |= world->done != 0;
    }
  }
  if (hush != hushed) cue(hush ? CUE_HUSH : CUE_WEIGHT, turned);
  /* Weight goes within half a second and comes back in one, and with it the turn of
   * the stars. */
  static int part;
  if (&worlds[SLOT_OF(you[0].pos[0])] == world){
    part += HUSH_FULL - world->hush;
    sky_ticks += part / HUSH_FULL;
    part %= HUSH_FULL;
  }
  int most = world->hush;
  world->hush = fx_clamp(most + (hush ? 2 : -1), 0, HUSH_FULL);
  if (world->hush == HUSH_FULL && most < HUSH_FULL) lift_boxes();
}

/* ---- the tick ---- */

/* Begin a tick in the current world: what was written is read now, and what
 * still light has let go of moves again. */
static void turn_page(void){
  world->time++;
  if (world->done) world->done++;
  for (int i = 0; i < MAX_SIGNALS; i++){
    world->was_signal[i] = world->signal[i];
    world->signal[i] = 0;
  }
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (t->held && --t->held == 0) cue(CUE_LET_GO, t);
    if (t->torn) t->torn--;
  }
}

void world_tick(struct Input* in){
  int pressed = in->buttons & ~last_buttons;
  last_buttons = in->buttons;
  ncues = 0;
  for (int k = 0; k < SLOTS; k++){
    world = &worlds[k];
    if (slots[k].nx) turn_page();
  }
  cleft_tick();
  world_of(you[0].pos);
  if (you[0].dead) for (int i = 0; i < nyou; i++) you[i].dead++;
  else {
    /* Whoever stands on the other's head goes first, or could not jump. */
    int n = nyou;
    int first = n == 2 && you[1].ground == ON_YOU;
    if ((pressed & IN_SWAP) && n == 2){
      eyes = 1 - eyes;
      cue_at(CUE_SWAP, you[eyes].pos);
    }
    for (int i = 0; i < n && !you[0].dead; i++) player_act(&you[i ^ first], in, pressed);
  }
  for (int i = 0; i < nyou; i++){
    struct Player* p = &you[i];
    player_ease(p);
    if (p->burn > 0) p->burn--;
    if (p->held && --p->held == 0) cue_at(CUE_LET_GO, p->pos);
    if (p->torn) p->torn--;
  }
  for (int k = 0; k < SLOTS; k++){
    world = &worlds[k];
    if (slots[k].nx) run_things();
  }
  world_of(you[0].pos);
  for (int i = 0; i < nyou; i++) if (you[i].burn > BURN_LIMIT) player_die(DEATH_BEAM);
}
