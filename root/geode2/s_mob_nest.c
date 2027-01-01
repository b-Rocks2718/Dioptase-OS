/* Nests (s_mob.h): a fixture in old halls and workshops that lets out a kind of creature for as
 * long as it stands.
 *
 * It stirs when somebody comes near: it throbs, crumbs of light rise from it, and one of its kind
 * climbs out. Up to three are about at a time, and the longer one stays the sooner the next one
 * comes; so the way to have quiet is to go to it and break it. That is a clap of light, by which
 * all who stand near are dazed. Which kind lives in a nest depends on its place. */
#include "s_mob.h"

#define NEST_NEAR 14                 /* blocks: so near it stirs */
#define NEST_FIRST 150               /* ticks until the first one comes, */
#define NEST_SLOW 400                /* until the next one at the beginning, */
#define NEST_FAST 170                /* and when one has been there for long */
#define NEST_SIGN 46                 /* ticks it is seen before somebody comes out */
#define NEST_MOST 3
#define NEST_CLAP (9 << FIX_SHIFT)
#define NEST_DAZE 170

static struct Where nest;            /* the one that stirs; realm -1: none */
static int nest_wait;                /* ticks until somebody comes out */
static int nest_stays;               /* ticks the player has been near */

void nests_clear(void){ nest.realm = -1; }

/* Who lives in it. */
static int nest_kind(void){
  static unsigned char above[4] = {MOB_SKITTER, MOB_GLOOMLING, MOB_SKITTER, MOB_PUFFCAP};
  int dice = (nest.X * 7 + nest.Z * 13 + nest.y * 3) & 3;
  if (nest.realm == SB_HOLLOW) return dice ? MOB_CINDERHOUND : MOB_SKITTER;
  return above[dice];
}

/* One of them climbs out where there is room beside it. */
static void hatch(int x, int y, int z){
  int kind = nest_kind();
  struct MobKind* k = &mob_kinds[kind];
  int first = mob_random(8);
  for (int i = 0; i < 8; ++i){
    int a = (first + i & 7) * 512;
    int at_x = (x << FIX_SHIFT) + FIX_HALF + fx_cos(a) * 5 / 4;
    int at_z = (z << FIX_SHIFT) + FIX_HALF + fx_sin(a) * 5 / 4;
    if (!body_fits(at_x, (y << FIX_SHIFT) + 3000, at_z, k->half, k->height)) continue;
    int n = mob_new(kind, at_x, (y << FIX_SHIFT) + 3000, at_z);
    if (n < 0) return;
    struct Mob* m = &mobs[n];
    m->yaw = a;
    m->vx = fx_cos(a) >> 4;
    m->vz = fx_sin(a) >> 4;
    m->vy = 2600;
    m->knock = 14;
    m->hunts = 1;
    spark_burst((x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + 50000, (z << FIX_SHIFT) + FIX_HALF, 0xF4A, 16, 4600, 5);
    sound_at(SFX_MOB_BURSTS, at_x, y << FIX_SHIFT, at_z, 220);
    return;
  }
}

/* How many that mean harm are about it. */
static int brood(int x, int z){
  int n = 0;
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (m->kind && !(mob_kinds[m->kind].flags & MF_PEACE) && fx_near_hypot(m->x - (x << FIX_SHIFT), m->z - (z << FIX_SHIFT)) < 18 << FIX_SHIFT) n += 1;
  }
  return n;
}

void nests_tick(void){
  int x;
  int y;
  int z;
  if (pl.lost || guard_awake() || (sb.mode == SB_CREATIVE && !sb.wild)) return;
  if (g_ticks % 20 == 0){
    int at[3];
    int found = light_nearest(BLOCK_NEST, pl.x >> FIX_SHIFT, pl.y >> FIX_SHIFT, pl.z >> FIX_SHIFT, NEST_NEAR, at);
    if (!found) nest.realm = -1;
    else if (nest.realm < 0 || nest.X != win_x + at[0] || nest.Z != win_z + at[2] || nest.y != at[1]){
      where_is(&nest, at[0], at[1], at[2]);
      nest_wait = NEST_FIRST;
      nest_stays = 0;
    }
  }
  if (nest.realm < 0 || !where_at(&nest, &x, &y, &z) || world_get(x, y, z) != BLOCK_NEST) return;
  nest_stays += 1;
  if (nest_wait > NEST_SIGN && brood(x, z) >= NEST_MOST) return;
  nest_wait -= 1;
  if (nest_wait == NEST_SIGN) sound_at(SFX_NEST, x << FIX_SHIFT, y << FIX_SHIFT, z << FIX_SHIFT, 245);
  if (nest_wait < NEST_SIGN && nest_wait % 3 == 0){
    int side = mob_random(50000);
    int ahead = mob_random(50000);
    spark((x << FIX_SHIFT) + 8000 + side, (y << FIX_SHIFT) + 30000, (z << FIX_SHIFT) + 8000 + ahead, 0, 1300, 0, 0xF6C, 30, 5);
  }
  if (nest_wait > 0) return;
  hatch(x, y, z);
  nest_wait = fx_max(NEST_SLOW - nest_stays / 12, NEST_FAST);
}

/* Somebody has broken one: whoever stands near is dazed. */
void nest_breaks(int x, int y, int z){
  int bx = (x << FIX_SHIFT) + FIX_HALF;
  int by = (y << FIX_SHIFT) + FIX_HALF;
  int bz = (z << FIX_SHIFT) + FIX_HALF;
  nest.realm = -1;
  spark_burst(bx, by, bz, 0xF9D, 46, 9000, 8);
  spark_trace(bx, by, bz, 0xFDF, 70);
  audio_effect(SFX_LAMP_RUSH, 230);
  audio_effect(SFX_BREAK_CRYSTAL, 200);
  g_quake = fx_max(g_quake, 26);
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || (mob_kinds[m->kind].flags & MF_PEACE) || mob_hidden(m) || fx_near_hypot(m->x - bx, m->z - bz) > NEST_CLAP || fx_abs(m->y - by) > NEST_CLAP) continue;
    mob_reel(m, NEST_DAZE);
    m->flash = 8;
  }
}
