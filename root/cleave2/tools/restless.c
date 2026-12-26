/* The restless player of restless.h. */
#include "restless.h"
#include "../fx.h"
#include "../level.h"
#include "../render.h"
#include "../clefts.h"
#include "../body.h"
#include "../world.h"
#include "../parts.h"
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
static int eye_in_wall[MAX_YOU];     /* ticks for which something has been wrong */
static int stuck[MAX_YOU];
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
  int eye[3];
  int d[3];
  int v[3];
  you_eye(&you[eyes], eye);
  for (int a = 0; a < 3; a++) d[a] = p[a] - eye[a];
  to_frame(you[eyes].up, d, v);
  int flat = fx_isqrt((v[0] >> 8) * (v[0] >> 8) + (v[1] >> 8) * (v[1] >> 8)) << 8;
  yaw = fx_atan2(v[1], v[0]);
  pitch = wrapped(fx_atan2(v[2], flat));
}

/* Nothing has been wrong so far. */
void restless_forget(void){
  nowhere = 0;
  for (int i = 0; i < MAX_YOU; i++){
    eye_in_wall[i] = 0;
    stuck[i] = 0;
  }
  for (int i = 0; i < MAX_THINGS; i++) box_in_wall[i] = 0;
}

/* The region from its beginning. */
static void begin(void){
  world_close(0);
  cleft_windows(0);
  world_new();
  world_open(0);
  world_enter(0);
  things_reset();
  tool_reset();
  world_store();
  safe = 0;
  acted = 1;
  restless_forget();
}

void restless_start(int from, int clefts){
  seed = from * 2654435769u | 1;             /* anything but 0 */
  given = clefts;
  keys_left = 0;
  look_left = 0;
  restless_sum = 0;
  begin();
  yaw = you[eyes].yaw;
  pitch = 0;
}

/* What it wants to look at next. */
static void choose_view(void){
  int k = range(0, 9);
  if (k < 3 && world->nthings){
    look_at(world->thing[range(0, world->nthings - 1)].pos);
    if (range(0, 1)){
      keys = IN_FORWARD;
      keys_left = range(20, 200);
    }
  } else if (k == 3 && nends){
    int e = range(0, nends - 1);
    if (cleft[e].open && cleft[e].slot == 0) look_at(cleft[e].pos);
    keys = IN_FORWARD;
    keys_left = range(20, 250);
  } else if (k == 4) pitch = -16000;             /* its own feet */
  else if (k == 5) pitch = 16000;
  else {
    yaw = you[eyes].yaw + range(-24000, 24000);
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
  in->turn = fx_clamp(wrapped(yaw - you[eyes].yaw), -rate, rate);
  in->look = fx_clamp(pitch - you[eyes].pitch, -rate, rate);
  in->buttons = keys;
  if (range(0, 44) == 0) in->buttons |= IN_JUMP;
  if (range(0, 49) == 0) in->buttons |= IN_USE;
  if (range(0, 39) == 0) in->buttons |= IN_FIRE0;
  if (range(0, 39) == 0) in->buttons |= IN_FIRE1;
  if (range(0, 199) == 0) in->buttons |= IN_SWAP;
}

/* What must never be with player i, or not for long. */
static char* wrong_with(int i){
  struct Player* p = &you[i];
  int lo[3];
  int hi[3];
  int eye[3];
  char* what = 0;
  int trim = sized(4660, p->size);
  /* A little less than their extent, for what merely touches. */
  you_extent(p, lo, hi);
  for (int a = 0; a < 3; a++){
    lo[a] += trim;
    hi[a] -= trim;
    if (fx_abs(p->vel[a]) > sized(ONE_M, fx_max(p->size, 0))) what = "a player is faster than 1 m in a tick";
  }
  you_eye(p, eye);
  int through = cleft_touch(lo, hi);
  eye_in_wall[i] = !through && !body_in_room(eye) ? eye_in_wall[i] + 1 : 0;
  if (eye_in_wall[i] == 2) what = "a player's eye is in a wall";
  stuck[i] = !through && body_stuck(lo, hi, ON_YOU + i, p->holding, p->size) ? stuck[i] + 1 : 0;
  if (stuck[i] == 90) what = "a player has been in something for 90 ticks";
  if (p->size < SIZE_MIN || p->size > SIZE_MAX) what = "a player has a size that is not allowed";
  if (p->up < 0 || p->up > 5) what = "a player has no way that is up";
  return what;
}

char* restless_wrong(void){
  char* what = 0;
  for (int i = 0; i < nyou && !what; i++) what = wrong_with(i);
  for (int i = 0; i < world->nthings; i++){
    struct Thing* t = &world->thing[i];
    if (t->type != ENT_BOX) continue;
    box_in_wall[i] = t->solid && !body_in_room(t->pos) ? box_in_wall[i] + 1 : 0;
    if (box_in_wall[i] == 8) what = "a box has been in a wall for 8 ticks";
    if (t->size < SIZE_MIN || t->size > SIZE_MAX) what = "a box has a size that is not allowed";
  }
  int far = 0;
  for (int a = 0; a < 3; a++) far = fx_max(far, fx_abs(you[eyes].pos[a] - anchor[a]));
  nowhere++;
  if (far > sized(26000, fx_min(you[eyes].size, 0)) || warps != anchor_warps || you[eyes].bench){
    for (int a = 0; a < 3; a++) anchor[a] = you[eyes].pos[a];
    anchor_warps = warps;
    nowhere = 0;
  }
  if (nowhere == 1800) what = "the player has got nowhere for 1800 ticks";
  return what;
}

static void sum_up(int v){ restless_sum = (restless_sum ^ (unsigned)v) * 16777619u; }

char* restless_tick(void){
  struct Input in;
  if (world->done > 60) begin();
  tools |= given;
  choose(&in);
  world_tick(&in);
  things_tick();
  tool_tick();
  for (int a = 0; a < 3; a++){
    for (int i = 0; i < nyou; i++) sum_up(you[i].pos[a]);
    for (int i = 0; i < world->nthings; i++) if (world->thing[i].type == ENT_BOX) sum_up(world->thing[i].pos[a]);
  }
  sum_up(warps);
  if (in.buttons && !you[0].dead) acted = 1;
  safe = world_safe() ? safe + 1 : 0;
  if (safe == 30){
    world_store();
    safe = 0;
  }
  if (you[0].dead > 130){
    char* what = acted ? 0 : "the player died again without doing anything";
    if (!acted || !world_recall()) begin();
    acted = 0;
    safe = 0;
    restless_forget();
    return what;
  }
  return you[0].dead ? 0 : restless_wrong();
}
