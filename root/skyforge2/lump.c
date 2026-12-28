/* What falls: bombs. One flies on as fast as whoever let it go and comes down in a crater. A ring on the ground shows where
 * ours would, as long as bombs are what we have ready. */
#include "lump.h"
#include "spark.h"
#include "ribbon.h"
#include "mission.h"
#include "waves.h"

#define BOMB_HURTS 40                /* in its middle */
#define GRAVITY PER_BEAT(33)         /* a beat and beat: twice what is natural, or it takes for ever */
#define AIM_BEATS 420

struct Lump g_lump[LUMPS];
int (*g_lump_hits)(struct Lump* l);
static int aim[3];                   /* the ring's place, */
static int aim_there;                /* and whether there is one */

void lumps_open(void){
  for (int i = 0; i < LUMPS; ++i) g_lump[i].load = 0;
  g_lump_hits = NULL;
}

/* Its speed when it leaves us. */
static void start(int* v){
  struct Bird* b = &me.bird;
  v[0] = BYDIR(b->speed, b->nose_x);
  v[1] = BYDIR(b->speed, b->nose_y);
  v[2] = BYDIR(b->speed, b->nose_z) - PER_BEAT(400);
}

int lump_aim(int* at){
  struct Bird* b = &me.bird;
  int v[3];
  start(v);
  int x = b->x, y = b->y, z = b->z - M(3);
  /* Eight beats a step is fine enough far away; the last step is walked through again. */
  for (int n = 0; n < AIM_BEATS; n += 8){
    int fall = v[2] * 8 - GRAVITY * 36;
    int floor = wave_floor(x + v[0] * 8, y + v[1] * 8, n+8);
    if (z + fall <= floor){
      for (int k = 0; k < 8; ++k){
        v[2] -= GRAVITY;
        x += v[0];
        y += v[1];
        z += v[2];
        if (z <= wave_floor(x,y,n+k+1)) break;
      }
      at[0] = x;
      at[1] = y;
      at[2] = g_waves ? z : land_surface(x,y);
      return 1;
    }
    x += v[0] * 8;
    y += v[1] * 8;
    z += fall;
    v[2] -= GRAVITY * 8;
  }
  return 0;
}

int lump_new(int by, int x, int y, int z, int vx, int vy, int vz, int load){
  for (int i = 0; i < LUMPS; ++i){
    struct Lump* l = &g_lump[i];
    if (l->load) continue;
    l->by = by;
    l->x = x;
    l->y = y;
    l->z = z;
    l->vx = vx;
    l->vy = vy;
    l->vz = vz;
    l->load = load;
    l->fast = fx_hypot3(vx, vy, vz);
    l->age = 0;
    audio_drop(DROP_FALL, fx_min(load * 255 / LOAD_BASE, 255), fx_min(l->fast * 6000 >> 16, 30000));
    return i;
  }
  return NONE;
}

/* It comes down. */
static void land(struct Lump* l){
  int fast = fx_hypot3(l->vx, l->vy, l->vz);
  int cx = l->x >> CELL_SHIFT, cy = l->y >> CELL_SHIFT;
  int wet = g_water[land_at(cx, cy)] > 64;
  int mass = fx_min(l->load * 255 / LOAD_BASE, 255);
  int floor = land_surface(l->x, l->y);
  int cover = land_cover(l->x, l->y);
  forge_break(l->x, l->y, 18 + mass / 12);
  if (g_covers[cover].ways & CUTS) forge_bowl(l->x, l->y, 9 + mass / 17, 3 + mass / 25);
  if (wet) spark_burst(l->x, l->y, floor, PER_BEAT(2600), 40, 70, 160, 0xFFE, SPARK_SPRAY);
  else spark_burst(l->x, l->y, floor + M(1), PER_BEAT(2400), 20, 60, 90, 0x9BD, SPARK_GRAIN);
  fx_burst(BLAST_LARGE, l->x, l->y, floor + M(2), 0, 0, 0);
  shot_blast(l->x, l->y, floor + M(2), M(24 + mass / 8), BOMB_HURTS, l->by, HOW_BOMB);
  audio_drop(wet ? DROP_WATER : DROP_CLAW, mass, fast * 6000 >> 16);
  int far = fx_hypot3(l->x - me.bird.x, l->y - me.bird.y, l->z - me.bird.z) >> 16;
  if (far < 160) me.shake = fx_max(me.shake, mass * (160 - far) / 200);
  l->load = 0;
}

/* Whether bombs are what the special key would let go now. */
static int ready(void){ return !me.falling && !me.leads && !scene_runs() && mission_runs() && arms.special[arms.which] == ARM_BOMBS && arms.left[arms.which] > 0; }

void lumps_beat(void){
  aim_there = ready() && me.bird.above > M(12) && lump_aim(aim);
  for (int i = 0; i < LUMPS; ++i){
    struct Lump* l = &g_lump[i];
    if (!l->load) continue;
    ++l->age;
    l->vz -= GRAVITY;
    l->x += l->vx;
    l->y += l->vy;
    l->z += l->vz;
    if (l->age % 2 == 0) spark_new(l->x, l->y, l->z, spark_about(4000), spark_about(4000), 2000, 40, 500, 0xACD, SPARK_PUFF);
    if (g_lump_hits && g_lump_hits(l)){
      l->load = 0;
      continue;
    }
    if (g_waves && wave_blast(l->x,l->y,l->z,l->vx,l->vy,0)) l->load=0;
    else if (l->z <= land_surface(l->x, l->y)) land(l);
    else if (l->age > 1200) l->load = 0;
  }
}

/* Whether something of theirs on the ground, or a place that is marked, lies in the ring. */
#define RING 20                      /* metres from its middle */
#define THICK 100                    /* so much hull, and it is no goal: the ship on which the guns stand that are meant */
#define RING_PIECES 14
static int ring_holds(void){
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (t->hull > 0 && t->side != SIDE_US && t->bits & TARGET_GROUND && !(t->bits & TARGET_HIDDEN) && (t->bits & TARGET_GOAL || t->hull_most < THICK) && fx_near_hypot(t->x - aim[0], t->y - aim[1]) < M(RING) + t->reach) return 1;
  }
  for (int i = 0; i < HUD_MARKS; ++i){
    struct HudMark* m = &hud.mark[i];
    if (m->x && !m->how && fx_near_hypot(M(m->x) - aim[0], M(m->y) - aim[1]) < M(RING + 6)) return 1;
  }
  return 0;
}

/* A dark line with a bright one in it. */
void ring_draw(struct Frame* f, int x, int y, int level, int reach, int colour, int kind){
  int a[3], b[3];
  int thick = 60 + (fx_hypot(x - me.bird.x, y - me.bird.y) >> 17);
  for (int dark = 1; dark >= 0; --dark) for (int k = 0; k <= RING_PIECES; ++k){
    b[0] = x + BYDIR(M(reach), fx_cos(k * (ANGLE_TURN / RING_PIECES)));
    b[1] = y + BYDIR(M(reach), fx_sin(k * (ANGLE_TURN / RING_PIECES)));
    b[2] = (level ? level : land_surface(b[0],b[1])) + CM(80);
    if (k) stroke_add(f, a, b, dark ? thick * 2 : thick, dark ? thick * 2 : thick, dark ? 0x211 : colour, kind);
    a[0] = b[0];
    a[1] = b[1];
    a[2] = b[2];
  }
}

void lumps_draw(struct Frame* f){
  for (int i = 0; i < LUMPS; ++i){
    struct Lump* l = &g_lump[i];
    if (!l->load) continue;
    int size = 300 + fx_min(l->load / 40, 900);
    for (int k = 0; k < 5; ++k)
      glow_add(f, l->x + (fx_sin(k * 13107 + l->age * 900) * size >> 7), l->y + (fx_cos(k * 13107 + l->age * 700) * size >> 7), l->z + (fx_sin(k * 9000 + l->age * 500) * size >> 7),
               size, k & 1 ? 0x8AC : 0x9BD, GLOW_PUFF);
  }
  if (!aim_there) return;
  /* Yellow, green as soon as something that counts lies in it; nothing hides it, not even our own plane. */
  ring_draw(f, aim[0], aim[1], g_waves ? aim[2] : 0, RING, ring_holds() ? 0x7F6 : 0x4DF, STROKE_COVERS | STROKE_OVER);
}
