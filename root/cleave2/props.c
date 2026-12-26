/* Models that are only for the eye: plants, furniture, laundry. They are made of
 * blocks in data/props.dat, which tools/props.py writes; that file describes the
 * numbers. */
#include "fx.h"
#include "plat.h"
#include "level.h"
#include "render.h"
#include "world.h"
#include "models.h"
#include "shape.h"
#include "things.h"

#define PROPS_MAGIC 0x32525043       /* "CPR2" */

/* What moves in a group of blocks, by amount and speed. */
#define MOVE_NONE 0
#define MOVE_SPIN 1                  /* turns about its z axis: angle a tick */
#define MOVE_SWAY 2                  /* tilts to and fro */
#define MOVE_BOB 3                   /* rises and sinks */
#define MOVE_TURN 4                  /* turns by amount as the prop is driven, */
#define MOVE_TILT 5                  /* or tilts, */
#define MOVE_RISE 6                  /* or rises */
#define MOVE_AWAKE 7                 /* is there only while it is driven, */
#define MOVE_ASLEEP 8                /* or only while it is not */
#define MOVE_TICK 9                  /* turns in steps: amount every `speed` ticks */
#define MOVE_ROLL 10                 /* as MOVE_SPIN, */
#define MOVE_STEP 11                 /* and as MOVE_TICK, but tilting over */

/* Parts of a model that turn or swing together. */
struct PropGroup {
  int pos[3];
  int yaw;
  int pitch;
  int detail;                        /* as in shape.h */
  int move;
  int amount;
  int speed;
  int nparts;                        /* followed by so many of struct Part */
};

/* A piece of furniture: its groups and how much room it takes up. */
struct PropModel {
  int at;                            /* of its first group, bytes from the start of the file */
  int ngroups;
  int half;                          /* how far it reaches to the sides, however it is turned, */
  int low;                           /* below its place, */
  int high;                          /* and above */
};

/* The beginning of data/props.dat; models and groups follow. */
struct PropFile {
  int magic;
  int count;
};

static struct PropFile* file;

int props_load(void){
  int n = 0;
  file = (struct PropFile*)plat_map_file("/cleave2/data/props.dat", &n);
  if (n < (int)sizeof(struct PropFile) || file->magic != PROPS_MAGIC){
    int args[1];
    args[0] = n;
    plat_log("cleave2: /cleave2/data/props.dat: %d bytes, not a file of props\n", args);
    file = 0;
    return -1;
  }
  return 0;
}

void prop_draw(struct Thing* t, int light[][3], int mood){
  if (t->def->p[0]) prop_show(t->def->p[0] - 1, t, t->def->p[1] * 182, light, mood);
  else crystal_draw(t, mood);
}

void prop_show(int model, struct Thing* t, int yaw_of, int light[][3], int mood){
  struct Place whole;
  int lo[3];
  int hi[3];
  if (!file || model < 0 || model >= file->count) return;
  struct PropModel* m = (struct PropModel*)(file + 1) + model;
  int n = t->size;
  int u = t->up >> 1;
  int time = world->time;
  place_stand(&whole, t->pos, t->up, yaw_of, n);
  for (int a = 0; a < 3; a++){
    lo[a] = t->pos[a] - sized(m->half, n);
    hi[a] = t->pos[a] + sized(m->half, n);
  }
  lo[u] = t->pos[u] - sized((t->up & 1) ? m->high : m->low, n);
  hi[u] = t->pos[u] + sized((t->up & 1) ? m->low : m->high, n);
  int* at = (int*)((char*)file + m->at);
  for (int i = 0; i < m->ngroups; i++){
    struct PropGroup* g = (struct PropGroup*)at;
    struct Part* p = (struct Part*)(g + 1);
    struct Place own;
    int yaw = g->yaw;
    int pitch = g->pitch;
    int z = g->pos[2];
    at = (int*)(p + g->nparts);
    if (g->move == MOVE_SPIN) yaw += time * g->amount;
    else if (g->move == MOVE_SWAY) pitch += fx_mul30(g->amount, fx_sin(time * g->speed + t->pos[0]));
    else if (g->move == MOVE_BOB) z += fx_mul30(g->amount, fx_sin(time * g->speed + t->pos[0]));
    else if (g->move == MOVE_TURN) yaw += fx_mul16(g->amount, mood);
    else if (g->move == MOVE_TILT) pitch += fx_mul16(g->amount, mood);
    else if (g->move == MOVE_RISE) z += fx_mul16(g->amount, mood);
    else if (g->move == MOVE_TICK) yaw += time / g->speed * g->amount;
    else if (g->move == MOVE_ROLL) pitch += time * g->amount;
    else if (g->move == MOVE_STEP) pitch += time / g->speed * g->amount;
    if ((g->move == MOVE_AWAKE && mood < 32768) || (g->move == MOVE_ASLEEP && mood >= 32768)) continue;
    /* The group's own turn, in the axes of the whole. */
    int c = fx_cos(yaw);
    int s = fx_sin(yaw);
    place_point(&whole, g->pos[0], g->pos[1], z, own.pos);
    own.scale = n;
    own.turned = 1;
    for (int k = 0; k < 3; k++){
      own.m[0][k] = fx_mul30(whole.m[0][k], c) + fx_mul30(whole.m[1][k], s);
      own.m[1][k] = fx_mul30(whole.m[1][k], c) - fx_mul30(whole.m[0][k], s);
      own.m[2][k] = whole.m[2][k];
    }
    if (pitch) place_pitch(&own, pitch);
    shape_detail(g->detail);
    shape_group(&own);
    for (int k = g->nparts; k > 0; k--){
      struct Part* q = shape_part(p->lo[0], p->lo[1], p->lo[2], p->hi[0], p->hi[1], p->hi[2], 0);
      for (int d = 0; d < 6; d++) q->skin[d] = p->skin[d];
      p++;
    }
  }
  shape_draw(lo, hi, 0, light, n, 0, 0);
}
