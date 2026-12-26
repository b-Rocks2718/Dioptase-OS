/* Deeds: small controllers that press the keys as a player would, each with a
 * plan so simple that it often fails; see seek.h. Doing a deed uses nothing but
 * its description and the situation, so it can be repeated. They play for the
 * one who looks (you[eyes]); after a fork the other one does the same. */
#include "host.h"
#include "../../fx.h"
#include "../../level.h"
#include "../../render.h"
#include "../../clefts.h"
#include "../../world.h"
#include "../../body.h"
#include "seek.h"

int act_ticks;
int act_over;
void (*act_watch)(void);
struct Input act_input;
int goal_at[3];
int goal_near;
int goal_event;
unsigned rng = 1;

static int limit;                    /* act_ticks at which the deed is cut short */

#define FLICK 2400                   /* a hand turns the view by 13 degrees a tick at most */
#define NEARLY 6000                  /* 0.09 m: this near is there */
#define ARM_TICKS 14                 /* a box needs to follow the hands */
#define EDGE_OVER 6554               /* over the edge by 0.1 m is when to jump */

int any(int n){
  return n > 1 ? (int)((fx_rand(&rng) >> 8) % (unsigned)n) : 0;
}

int far_apart(int* a, int* b){
  int d = 0;
  for (int i = 0; i < 3; i++) d = fx_max(d, fx_abs(a[i] - b[i]));
  return d;
}

/* The one who looks, for whom the deeds are done. */
static struct Player* me(void){ return &you[eyes]; }

int goal_reached(void){
  if (goal_event) return worlds[0].fired_events[goal_event >> 5 & 3] >> (goal_event & 31) & 1;
  return goal_near ? far_apart(you[0].pos, goal_at) < goal_near : world->done > 0;
}

void act_tick(int buttons, int turn, int look){
  if (act_over) return;
  act_input.buttons = buttons;
  act_input.turn = turn;
  act_input.look = look;
  world_tick(&act_input);
  act_ticks++;
  if (you[0].dead || goal_reached() || act_ticks >= limit) act_over = 1;
  if (act_watch) act_watch();
}

/* An angle as -32768..32767. */
static int wrapped(int a){ return a << 16 >> 16; }

/* The angles under which a point is seen. */
static void angles_to(int* p, int* yaw, int* pitch){
  int eye[3];
  int d[3];
  int v[3];
  you_eye(me(), eye);
  for (int a = 0; a < 3; a++) d[a] = p[a] - eye[a];
  to_frame(me()->up, d, v);
  int flat = fx_isqrt((v[0] >> 8) * (v[0] >> 8) + (v[1] >> 8) * (v[1] >> 8)) << 8;
  *yaw = flat ? fx_atan2(v[1], v[0]) : me()->yaw;
  *pitch = fx_clamp(wrapped(fx_atan2(v[2], flat)), -15800, 15800);
}

/* Turn towards a point until it is right ahead, holding keys. */
static void look_at(int* p, int buttons){
  for (int i = 0; i < 90 && !act_over; i++){
    int yaw;
    int pitch;
    angles_to(p, &yaw, &pitch);
    int dy = wrapped(yaw - me()->yaw);
    int dp = pitch - me()->pitch;
    if (fx_abs(dy) < 24 && fx_abs(dp) < 24) return;
    int far = fx_max(fx_abs(dy), fx_abs(dp));
    int most = fx_min(far / 2 + 120, FLICK);
    if (far > most){
      dy = dy * (most * 256 / far) / 256;
      dp = dp * (most * 256 / far) / 256;
    }
    act_tick(buttons, dy, dp);
  }
}

/* The walking keys that lead closest to a direction along the two level axes. */
static int keys_towards(int dx, int dy){
  static const int keys[8] = {IN_FORWARD, IN_FORWARD | IN_LEFT, IN_LEFT, IN_BACK | IN_LEFT, IN_BACK, IN_BACK | IN_RIGHT, IN_RIGHT, IN_FORWARD | IN_RIGHT};
  int rel = wrapped(fx_atan2(dy, dx) - me()->yaw);
  return keys[((rel + 4096) & 65535) >> 13];
}

/* The keys that bring the walker to a point: none if it is there or will be
 * without them. d receives the way that is left along the two level axes, in
 * metres of the walker's own size. */
static int keys_to(int* to, int* d){
  int v[3];
  int way[3];
  int n = me()->size;
  for (int a = 0; a < 3; a++) way[a] = to[a] - me()->pos[a];
  to_frame(me()->up, way, v);
  d[0] = sized(v[0], -n);
  d[1] = sized(v[1], -n);
  to_frame(me()->up, me()->vel, v);
  int w[2];
  /* On the ground speed dies away by a quarter a tick, in the air it stays. */
  for (int a = 0; a < 2; a++) w[a] = d[a] - sized(v[a], -n) * (me()->grounded ? 4 : 12);
  if (fx_max(fx_abs(w[0]), fx_abs(w[1])) < NEARLY) return 0;
  return keys_towards(w[0], w[1]);
}

/* Go straight to a point. Ends there, or when nothing moves any more, or on the
 * other side of a passage. Returns whether it got there. */
static int push(int* to, int near, int most, int extra){
  int was = warps;
  int up = me()->up;
  int still = 0;
  for (int i = 0; i < most && !act_over; i++){
    int d[2];
    int last[3];
    int b = keys_to(to, d);
    if (fx_max(fx_abs(d[0]), fx_abs(d[1])) < near && (near > NEARLY || !b)) return 1;
    for (int a = 0; a < 3; a++) last[a] = me()->pos[a];
    act_tick(b | (i == 0 ? extra : 0), 0, 0);
    if (warps != was || me()->up != up || me()->held) return 0;
    still = far_apart(last, me()->pos) < 256 ? still + 1 : 0;
    if (still > 12) return 0;
  }
  return 0;
}

/* Until standing on something, pushing towards a point if there is one. */
static void land(int* to, int most){
  int d[2];
  int was = warps;
  for (int i = 0; i < most && !act_over && !me()->held; i++){
    act_tick(to && warps == was ? keys_to(to, d) : 0, 0, 0);
    if (me()->grounded) return;
  }
}

/* Whether the floor ends under the middle of the walker's feet. */
static int over_edge(void){
  int p[3];
  struct Player* m = me();
  int lo[3];
  int hi[3];
  int half = sized(3000, m->size);
  for (int a = 0; a < 3; a++) p[a] = m->pos[a];
  step_along(p, m->up, -sized(6000, m->size));
  for (int a = 0; a < 3; a++){
    lo[a] = p[a] - half;
    hi[a] = p[a] + half;
  }
  return body_free(lo, hi, ON_YOU + eyes, m->holding, m->size);
}

/* Run towards a point and jump: after `when` ticks, or if that is negative
 * where the floor ends. Then steer until landing. */
static void leap(int* to, int when){
  int d[2];
  int was = warps;
  for (int i = 0; i < 90 && !act_over; i++){
    int b = keys_to(to, d);
    int jump = me()->grounded && (when < 0 ? over_edge() : i >= when);
    act_tick(b | (jump ? IN_JUMP : 0), 0, 0);
    if (warps != was || me()->held) return;
    if (jump || !me()->grounded){
      for (int k = 0; k < 200 && !act_over; k++){
        act_tick(keys_to(to, d), 0, 0);
        if (me()->grounded || warps != was || me()->held) return;
      }
      return;
    }
    if (when < 0 && fx_max(fx_abs(d[0]), fx_abs(d[1])) < NEARLY) return;
  }
}

#define MAX_WAY 400

/* Follow the map to the place of a point. */
static void walk(int* to){
  static int way[MAX_WAY];
  static int how[MAX_WAY];
  int up = me()->up;
  int size = me()->size;
  int was = warps;
  int slow = size < 0 ? 1 << -size : 1;          /* cells take the small longer */
  map_look();
  int n = map_way(map_place(to, up, size), way, how, MAX_WAY);
  for (int i = 0; i < n && !act_over; i++){
    int p[3];
    map_middle(way[i], up, size, p);
    if (how[i] == HOW_WALK){
      /* Straight on over the places of a straight way. */
      while (i + 2 < n && how[i+1] == HOW_WALK && i > 0 && way[i+1] - way[i] == way[i] - way[i-1]) i++;
      map_middle(way[i], up, size, p);
      if (!push(p, i == n - 1 ? NEARLY : 16000, 300 * slow, 0)){
        /* Something small may be in the way. */
        if (act_over || warps != was || me()->up != up || me()->held) return;
        push(p, 20000, 40 * slow, IN_JUMP);
      }
    } else if (how[i] == HOW_DROP){
      push(p, 20000, 60 * slow, 0);
      if (!me()->grounded) land(p, 240);
    } else if (how[i] == HOW_JUMP) leap(p, 0);
    else leap(p, -1);
    if (warps != was || me()->up != up || me()->held) return;
  }
}

/* Go through end k. */
static void enter(int k){
  struct Cleft* c = &cleft[k];
  struct Player* m = me();
  int was = warps;
  int p[3];
  int foot[3];
  if (!c->open) return;
  for (int a = 0; a < 3; a++) p[a] = foot[a] = c->pos[a];
  if ((c->dir >> 1) != (m->up >> 1)){
    int most = sized(BODY_HALF, m->size);
    /* The place in front of it, at its lower edge. */
    int low = (c->up >> 1) == (m->up >> 1) ? c->half_h : c->half_w;
    step_along(foot, m->up, -low + 1000);
    step_along(foot, c->dir ^ 1, fx_max(most, 32768));
    if (far_apart(foot, m->pos) > sized(80000, m->size)) walk(foot);
    if (act_over || warps != was || m->held) return;
    step_along(p, c->dir, sized(ONE_M, m->size));
    /* An end above the floor takes a jump. */
    int v[3];
    int d[3];
    for (int a = 0; a < 3; a++) d[a] = foot[a] - m->pos[a];
    to_frame(m->up, d, v);
    push(p, NEARLY, 100, v[2] > sized(20000, m->size) ? IN_JUMP : 0);
    return;
  }
  if (far_apart(p, m->pos) > sized(3 * ONE_M, m->size)){
    /* A step beside it. */
    int best = -1;
    int bestd = 1 << 30;
    map_look();
    for (int i = 0; i < map_count; i++){
      int at[3];
      map_middle(map_reached[i], m->up, m->size, at);
      int d = far_apart(at, p);
      if (d < bestd){ bestd = d; best = map_reached[i]; }
    }
    if (best >= 0){
      map_middle(best, m->up, m->size, foot);
      walk(foot);
    }
  }
  if (!act_over && warps == was) push(p, 1, 120, 0);
}

/* Without weight: look at a point, push off towards it, and paddle until some
 * wall is under the feet. */
static void float_to(int* to, int most){
  int was = warps;
  look_at(to, 0);
  for (int i = 0; i < most && !act_over; i++){
    act_tick(IN_FORWARD | (i == 0 ? IN_JUMP : 0), 0, 0);
    if ((i > 3 && me()->grounded) || warps != was || me()->held) return;
  }
}

/* A recorded way. */
static int* tape;
unsigned tape_sum;
static int tape_pairs;
static int* tape_start;              /* tick with which each pair begins */

int tape_load(const char* path){
  int n = 0;
  int ticks = 0;
  void* f = fopen(path, "rb");
  if (!f) return -1;
  if (fread(&n, 4, 1, f) != 1 || n < 1 || n > 100000){ fclose(f); return -1; }
  tape = malloc(n * 8);
  tape_start = malloc(n * 4 + 4);
  tape_pairs = fread(tape, 8, n, f);
  if (fread(&tape_sum, 4, 1, f) != 1) tape_sum = 0;
  fclose(f);
  for (int i = 0; i < tape_pairs; i++){
    tape_start[i] = ticks;
    ticks += (unsigned)tape[2*i] >> 16;
  }
  tape_start[tape_pairs] = ticks;
  return ticks;
}

/* Repeat the inputs of the recording from a tick on. */
static void play_tape(int from){
  for (int i = 0; i < tape_pairs; i++){
    if (tape_start[i+1] <= from) continue;
    for (int t = fx_max(from, tape_start[i]); t < tape_start[i+1] && !act_over; t++)
      act_tick(tape[2*i] & 65535, tape[2*i+1] << 16 >> 16, tape[2*i+1] >> 16);
  }
}

/* Any keys for a while, all of them from a seed. */
static void noise(int from){
  unsigned r = from * 2654435769u | 1;
  int n = 10 + (int)(fx_rand(&r) >> 8) % 50;
  int turn = (int)(fx_rand(&r) >> 16) % 1200 - 600;
  int keys = (fx_rand(&r) >> 9) & 15;
  int jump = (int)(fx_rand(&r) >> 9) % 40;
  for (int i = 0; i < n && !act_over; i++) act_tick(keys | (i == jump ? IN_JUMP : 0), turn, 0);
}

/* What all signals are, as one number. */
static unsigned signals(void){
  unsigned s = 0;
  for (int i = 1; i < MAX_SIGNALS; i++) s = s * 31 + (unsigned)world->signal[i];
  return s;
}

/* A tap on a button, and time for the finger to leave it. */
static void tap(int button){
  act_tick(button, 0, 0);
  act_tick(0, 0, 0);
}

/* Where to look to take or press a thing. */
static void handle_of(int i, int* p){
  struct Thing* t = &world->thing[i];
  for (int a = 0; a < 3; a++) p[a] = (t->lo[a] + t->hi[a]) / 2;
  if (t->type != ENT_PEDESTAL) return;
  p[t->up >> 1] = (t->up & 1) ? t->lo[t->up >> 1] : t->hi[t->up >> 1];
  step_along(p, t->up, -6554);
}

int burden(struct Deed* d){
  if (d->what == DEED_NOISE) return 200;
  if (d->what == DEED_CUT) return 60;
  if (d->what == DEED_LEAP) return 30;
  if (d->what == DEED_LAND || d->what == DEED_WAIT || d->what == DEED_UNTIL || d->what == DEED_TAPE) return 3;
  return 15;
}

void act(struct Deed* d, int most){
  int p[3];
  act_ticks = 0;
  act_over = 0;
  limit = most;
  int a = d->a;
  if (most <= 0) return;
  switch (d->what){
  case DEED_WAIT: for (int i = 0; i < a && !act_over; i++) act_tick(0, 0, 0); break;
  case DEED_UNTIL: {
    unsigned was = signals();
    for (int i = 0; i < a && !act_over && signals() == was; i++) act_tick(0, 0, 0);
    break;
  }
  case DEED_LAND: land(0, a); break;
  case DEED_STEER: land(d->at, a); break;
  case DEED_WALK: walk(d->at); break;
  case DEED_PUSH: push(d->at, NEARLY, a, 0); break;
  case DEED_LEAP: leap(d->at, a); break;
  case DEED_CUT:
    look_at(d->at, 0);
    tap(a ? IN_FIRE1 : IN_FIRE0);
    break;
  case DEED_TAKE:
  case DEED_PRESS:
    if (a >= world->nthings) break;
    handle_of(a, p);
    look_at(d->what == DEED_TAKE && d->at[0] ? d->at : p, 0);
    if (d->what == DEED_PRESS || me()->holding < 0) tap(IN_USE);
    break;
  case DEED_PUT:
    look_at(d->at, 0);
    for (int i = 0; i < a + ARM_TICKS && !act_over && me()->holding >= 0; i++) act_tick(0, 0, 0);
    if (me()->holding >= 0) tap(IN_USE);
    break;
  case DEED_THROW: {
    int dir[2];
    look_at(d->at, 0);
    for (int i = 0; i < a && !act_over && me()->holding >= 0; i++) act_tick(keys_to(d->at, dir), 0, 0);
    if (me()->holding >= 0 && !act_over) act_tick(keys_to(d->at, dir) | IN_USE, 0, 0);
    break;
  }
  case DEED_ENTER: if (a < nends) enter(a); break;
  case DEED_TEAR: tap(IN_JUMP); break;
  case DEED_SWAP: tap(IN_SWAP); break;
  case DEED_NOISE: noise(a); break;
  case DEED_TAPE: play_tape(a); break;
  case DEED_FLOAT: float_to(d->at, a); break;
  case DEED_LOOK: look_at(d->at, 0); break;
  }
}
