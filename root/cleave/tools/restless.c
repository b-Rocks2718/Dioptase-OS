/* The restless player of restless.h. */
#include "restless.h"
#include "../fx.h"
#include "../level.h"
#include "../clefts.h"
#include "../body.h"
#include "../render.h"
#include "../world.h"
#include "../things.h"
#include "../tool.h"

unsigned restless_sum;

static unsigned seed;
static int given;                    /* clefts it can open wherever it is */
static int keys;                     /* how it walks, and for how many ticks yet */
static int keys_left;
static int yaw;                      /* where it turns to, how fast, how long */
static int pitch;
static int rate;
static int look_left;
static int safe;                     /* these two as in play() of game.c */
static int acted;
static int eye_in_wall;              /* ticks for which something has been wrong */
static int stuck;
static int box_in_wall[MAX_THINGS];
static int anchor[3];                /* where it was when it last got anywhere */
static int anchor_warps;
static int nowhere;                  /* ticks since then */

static int ways[9] = {IN_FORWARD, IN_FORWARD, IN_FORWARD, IN_FORWARD | IN_LEFT, IN_FORWARD | IN_RIGHT,
  IN_LEFT, IN_RIGHT, IN_BACK, 0};

/* A random number of a..b. */
static int range(int a, int b){
  return a + (int)((fx_rand(&seed) >> 8) % (unsigned)(b - a + 1));
}

/* An angle as -32768..32767. */
static int wrapped(int a){ return a << 16 >> 16; }

/* Look at a place from now on. */
static void look_at(int* p){
  int dx = p[0] - w.me.pos[0];
  int dy = p[1] - w.me.pos[1];
  int dz = p[2] - w.me.pos[2] - EYE_HIGH;
  int flat = fx_isqrt((dx >> 8) * (dx >> 8) + (dy >> 8) * (dy >> 8)) << 8;
  yaw = fx_atan2(dy, dx);
  pitch = wrapped(fx_atan2(dz, flat));
}

/* Nothing has been wrong so far. */
static void forget(void){
  eye_in_wall = 0;
  stuck = 0;
  nowhere = 0;
  for (int i = 0; i < MAX_THINGS; i++) box_in_wall[i] = 0;
}

/* The chamber from its beginning. */
static void begin(void){
  world_reset();
  things_reset();
  tool_reset();
  world_store();
  safe = 0;
  acted = 1;
  forget();
}

void restless_start(int from, int tools){
  seed = from * 2654435769u | 1;             /* anything but 0 */
  given = tools;
  keys_left = 0;
  look_left = 0;
  restless_sum = 0;
  begin();
  yaw = w.me.yaw;
  pitch = 0;
}

/* What it wants to look at next. */
static void choose_view(void){
  int k = range(0, 9);
  if (k < 3 && w.nthings){
    look_at(w.thing[range(0, w.nthings - 1)].pos);
    if (range(0, 1)){
      keys = IN_FORWARD;
      keys_left = range(20, 200);
    }
  } else if (k == 3 && (cleft[0].open || cleft[1].open)){
    look_at(cleft[cleft[1].open && range(0, 1)].pos);
    keys = IN_FORWARD;
    keys_left = range(20, 250);
  } else if (k == 4) pitch = -16000;             /* its own feet */
  else if (k == 5) pitch = 16000;
  else {
    yaw = w.me.yaw + range(-24000, 24000);
    pitch = range(-9000, 9000);
  }
  rate = range(60, 3000);
  look_left = range(3, 120);
}

static void choose(struct Input* in){
  if (keys_left-- <= 0){
    keys = ways[range(0, 8)];
    keys_left = range(5, 140);
  }
  if (look_left-- <= 0) choose_view();
  in->turn = fx_clamp(wrapped(yaw - w.me.yaw), -rate, rate);
  in->look = fx_clamp(pitch - w.me.pitch, -rate, rate);
  in->buttons = keys;
  if (range(0, 44) == 0) in->buttons |= IN_JUMP;
  if (range(0, 49) == 0) in->buttons |= IN_USE;
  if (range(0, 39) == 0) in->buttons |= IN_FIRE0;
  if (range(0, 39) == 0) in->buttons |= IN_FIRE1;
}

/* What must never be, or not for long. */
static char* wrong(void){
  int lo[3];
  int hi[3];
  int eye[3];
  char* what = 0;
  /* A little less than the player's extent, for what merely touches. */
  for (int a = 0; a < 3; a++){
    lo[a] = w.me.pos[a] - (a == 2 ? -9000 : BODY_HALF - 4660);
    hi[a] = w.me.pos[a] + (a == 2 ? BODY_TALL - 14688 : BODY_HALF - 4660);
    eye[a] = w.me.pos[a] + (a == 2 ? EYE_HIGH : 0);
    if (fx_abs(w.me.vel[a]) > ONE_M) what = "the player is faster than 1 m in a tick";
  }
  int through = cleft_touch(lo, hi);
  eye_in_wall = !through && !body_in_room(eye) ? eye_in_wall + 1 : 0;
  if (eye_in_wall == 2) what = "the player's eye is in a wall";
  stuck = !through && body_stuck(lo, hi, -1, w.me.holding) ? stuck + 1 : 0;
  if (stuck == 90) what = "the player has been in something for 90 ticks";
  for (int i = 0; i < w.nthings; i++){
    struct Thing* t = &w.thing[i];
    box_in_wall[i] = t->type == ENT_BOX && t->solid && !body_in_room(t->pos) ? box_in_wall[i] + 1 : 0;
    if (box_in_wall[i] == 8) what = "a box has been in a wall for 8 ticks";
  }
  int far = 0;
  for (int a = 0; a < 3; a++) far = fx_max(far, fx_abs(w.me.pos[a] - anchor[a]));
  nowhere++;
  if (far > 26000 || w.warps != anchor_warps){
    for (int a = 0; a < 3; a++) anchor[a] = w.me.pos[a];
    anchor_warps = w.warps;
    nowhere = 0;
  }
  if (nowhere == 1800) what = "the player has got nowhere for 1800 ticks";
  return what;
}

static void sum_up(int v){ restless_sum = (restless_sum ^ (unsigned)v) * 16777619u; }

char* restless_tick(void){
  struct Input in;
  if (w.done > 60) begin();
  w.me.tools |= given;
  choose(&in);
  world_tick(&in);
  things_tick();
  tool_tick();
  for (int a = 0; a < 3; a++){
    sum_up(w.me.pos[a]);
    for (int i = 0; i < w.nthings; i++) if (w.thing[i].type == ENT_BOX) sum_up(w.thing[i].pos[a]);
  }
  sum_up(w.warps);
  if (in.buttons && !w.me.dead) acted = 1;
  safe = world_safe() ? safe + 1 : 0;
  if (safe == 30){
    world_store();
    safe = 0;
  }
  if (w.me.dead > 130){
    char* what = acted ? 0 : "the player died again without doing anything";
    if (acted) world_recall();
    else begin();
    acted = 0;
    safe = 0;
    forget();
    return what;
  }
  return w.me.dead || w.done ? 0 : wrong();
}
