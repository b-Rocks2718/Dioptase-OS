/* What all creatures of the sandbox have in common (s_mob.h): a body that moves among blocks,
 * eyes and ears, a will to hunt or not, and what happens to them when they are hit. */
#include "s_mob.h"
#include "s_lore.h"

struct Mob mobs[MOBS];
int mob_attackers;
int mob_alone;

struct MobKind mob_kinds[MOB_KINDS] = {
  {-1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  /* gloomling */ {MODEL_GLOOMLING, 6, 2, 34, 19000, 74000, 3600, 70, 256, MF_FLIES | MF_LIGHT | MF_NIGHT, SFX_DIMLING_CHIRP, SFX_DIMLING_POP},
  /* clodder */ {-1, 27, 4, 38, 46000, 190000, 2500, 34, 40, MF_NIGHT, SFX_STILL_MOVE, SFX_DIG_STONE},
  /* skitter */ {MODEL_SKITTER, 5, 2, 30, 17000, 30000, 6600, 120, 256, MF_LIGHT | MF_NIGHT | MF_CLIMBS, SFX_SKITTER_VOICE, SFX_DIG_WOOD},
  /* thornback */ {MODEL_THORNBACK, 40, 5, 50, 52000, 84000, 3000, 44, 30, MF_NIGHT, SFX_GNAWER_NEAR, SFX_DIG_OLD_STONE},
  /* puffcap */ {MODEL_PUFFCAP, 12, 3, 32, 21000, 62000, 3000, 90, 300, MF_LIGHT | MF_NIGHT, SFX_CLERK_CHIRP, SFX_DIG_SOFT},
  /* nightwing */ {MODEL_NIGHTWING, 11, 3, 46, 26000, 62000, 6400, 40, 200, MF_FLIES | MF_NIGHT, SFX_WING_VOICE, SFX_MOTH_DUST},
  /* spindle */ {MODEL_SPINDLE, 13, 3, 38, 22000, 150000, 4300, 70, 200, MF_NIGHT, SFX_ROOT_GROW, SFX_BREAK_WOOD},
  /* gnawer */ {MODEL_GNAWER, 16, 2, 34, 27000, 56000, 6900, 90, 160, 0, SFX_GNAWER_FAR, SFX_GNAWER_NEAR},
  /* still one */ {MODEL_STILL_ONE, 46, 6, 40, 24000, 128000, 5200, 90, 40, 0, SFX_STILL_MOVE, SFX_DIG_OLD_STONE},
  /* lanternjaw */ {MODEL_LANTERNJAW, 44, 7, 46, 46000, 110000, 2400, 30, 90, MF_FLIES | MF_SWIMS, SFX_LAMP_FADE, SFX_SWIM},
  /* furrow */ {MODEL_FURROW, 60, 5, 46, 30000, 46000, 8200, 60, 60, 0, SFX_FURROW_RUNS, SFX_DIG_SAND},
  /* shardback */ {MODEL_SHARDBACK, 64, 6, 44, 44000, 84000, 1700, 30, 20, 0, SFX_SHARD_CURLS, SFX_DIG_CRYSTAL},
  /* icehorn */ {MODEL_ICEHORN, 60, 6, 46, 30000, 112000, 4200, 60, 60, 0, SFX_ICE_SNORT, SFX_DIG_CRYSTAL},
  /* bogmaw */ {MODEL_BOGMAW, 36, 4, 34, 50000, 30000, 0, 0, 0, 0, SFX_BOG_CURLS, SFX_DIG_SOFT},
  /* cinderhound */ {MODEL_CINDERHOUND, 34, 7, 32, 22000, 62000, 7200, 130, 170, MF_LIGHT, SFX_HOUND_BARK, SFX_DIG_STONE},
  /* slagger */ {MODEL_SLAGGER, 165, 9, 48, 46000, 170000, 2300, 34, 10, 0, SFX_SLAG_LIFTS, SFX_DIG_METAL},
  /* wisp-mother */ {MODEL_WISP_MOTHER, 95, 8, 50, 52000, 156000, 2400, 30, 60, MF_FLIES, SFX_WISP_TOLL, SFX_DIG_CRYSTAL},
  /* wisp */ {MODEL_WISP, 6, 5, 34, 13000, 28000, 6000, 200, 256, MF_FLIES | MF_LIGHT, SFX_WISP_SIGN, SFX_DIG_CRYSTAL},
  /* choir */ {MODEL_CHOIR, 60, 8, 50, 30000, 130000, 5200, 60, 60, MF_FLIES, SFX_CHOIR_LOW, SFX_DIG_OLD_STONE},
  /* hooksail */ {MODEL_HOOKSAIL, 95, 12, 38, 42000, 62000, 6600, 44, 160, MF_FLIES, SFX_SAIL_CREAKS, SFX_DIG_WOOD},
  /* echo */ {MODEL_ECHO, 130, 12, 30, 20000, 122000, 5000, 60, 0, 0, SFX_ECHO_FORMS, SFX_DIG_SOFT}};

#define GRAVITY 240
#define FALL_MOST 32768
#define SEES_FAR (17 << FIX_SHIFT)   /* the player, in the dark */
#define SEES_SOFT (7 << FIX_SHIFT)   /* who treads softly */
#define KEEPS_FAR (24 << FIX_SHIFT)  /* beyond that it loses interest */
#define GONE_FAR (80 << FIX_SHIFT)
#define ATTACKERS 3                  /* at the same moment */
#define APART 27                     /* ticks from one sign to the next, whoever makes it: a pack attacks */
                                     /* in a rhythm, for one can answer only one blow at a time */
#define BEHIND_WAIT 100              /* ticks one waits who stands where the player does not look */
#define REEL_TIME 70
#define COUNTER 8                    /* the last ticks of a sign */
#define DUST_TIME 90                 /* ticks in the light of day */

int mob_random(int n){ return fx_random(&g_seed, n); }

void mob_about(int x, int y, int z, int wide, int high, int* out){
  out[0] = x + mob_random(wide * 2 + 1) - wide;
  out[1] = y + mob_random(high * 2 + 1) - high;
  out[2] = z + mob_random(wide * 2 + 1) - wide;
}

/* ---- where things are ---- */

int mob_far(struct Mob* m){ return fx_near_hypot(pl.x - m->x, pl.z - m->z); }
int mob_far3(struct Mob* m){ return fx_near_hypot(mob_far(m), pl.y + FIX_ONE - m->y - mob_kinds[m->kind].height / 2); }
int mob_angle(struct Mob* m, int x, int z){ return fx_atan2((z - m->z) >> 4, (x - m->x) >> 4) & ANGLE_MASK; }

/* The difference of two angles, -2048 .. 2047. */
static int between(int a, int b){ return ((a - b + 2048) & ANGLE_MASK) - 2048; }

int mob_clear_line(int x, int y, int z, int to_x, int to_y, int to_z){
  int dx = to_x - x;
  int dy = to_y - y;
  int dz = to_z - z;
  int far = fx_hypot(fx_hypot(dx, dz), dy);
  if (far < FIX_ONE) return 1;
  if (!ray_cast(x, y, z, fx_div(dx, far), fx_div(dy, far), fx_div(dz, far), (far >> FIX_SHIFT) + 1, 0)) return 1;
  return ray_dist >= far - 20000;
}

/* ---- states ---- */

void mob_state(struct Mob* m, int state){
  m->state = (short)state;
  m->time = 0;
}

void mob_sign(struct Mob* m){
  int ticks = mob_kinds[m->kind].sign;
  if (sb.level == SB_CALM) ticks = ticks * 5 / 4;
  if (sb.level == SB_HARD) ticks = ticks * 7 / 8;
  m->sign = (short)ticks;
  m->waits = 0;
  mob_state(m, MS_SIGN);
}

void mob_reel(struct Mob* m, int ticks){
  if (m->state == MS_DIES) return;
  m->sign = (short)ticks;
  mob_state(m, MS_REEL);
}

/* ---- going ---- */

int mob_turn(struct Mob* m, int yaw, int most){
  int by = between(yaw, m->yaw);
  m->yaw = (m->yaw + fx_clamp(by, -most, most)) & ANGLE_MASK;
  return fx_max(fx_abs(by) - most, 0);
}

void mob_go(struct Mob* m, int yaw, int speed){
  if (m->knock) return;
  if (m->slow) speed >>= 1;
  int wish_x = fx_mul(fx_cos(yaw & ANGLE_MASK), speed);
  int wish_z = fx_mul(fx_sin(yaw & ANGLE_MASK), speed);
  m->vx += (wish_x - m->vx) >> 3;
  m->vz += (wish_z - m->vz) >> 3;
}

/* Is there a deep fall right ahead? */
#define EDGE_DEEP 4
static int cliff(struct Mob* m){
  if (!m->ground) return 0;
  int x = (m->x + m->vx * 9) >> FIX_SHIFT;
  int z = (m->z + m->vz * 9) >> FIX_SHIFT;
  int y = m->y >> FIX_SHIFT;
  for (int k = 1; k <= EDGE_DEEP; ++k) if (g_blocks[world_get(x, y - k, z)].flags & BF_SOLID) return 0;
  return 1;
}

void mob_toward(struct Mob* m, int speed){
  int yaw = mob_angle(m, pl.x, pl.z);
  if (m->wall && !m->round && !m->knock) m->round = 90;
  if (!m->sees && !m->round) m->round = 30;
  if (m->round){
    int x;
    int z;
    m->round -= 1;
    if (way_next(m->x, m->y, m->z, &x, &z)) yaw = mob_angle(m, x, z);
  }
  mob_turn(m, yaw, mob_kinds[m->kind].turn);
  mob_go(m, m->yaw, speed);
}

void mob_circle(struct Mob* m, int far, int speed){
  int yaw = mob_angle(m, pl.x, pl.z);
  int side = m->me & 1 ? 1 : -1;
  int off = mob_far(m) - far;
  /* Across, and a little inwards or outwards. */
  int aslant = fx_clamp(off / 60, -900, 900);
  if (m->wall) m->round = 40;
  if (m->round){
    m->round -= 1;
    side = -side;
  }
  mob_turn(m, yaw, mob_kinds[m->kind].turn);
  mob_go(m, yaw + side * (1024 - aslant), speed);
}

void mob_roam(struct Mob* m, int speed){
  /* A while in one direction, then a rest. */
  if (m->time % 200 == 0){
    m->goal_x = mob_random(ANGLE_COUNT);
    /* The lamp of whoever walks through the night draws them, from farther than they see. */
    if ((mob_kinds[m->kind].flags & MF_NIGHT) && sb.mode == SB_SURVIVAL && mob_random(4)) m->goal_x = (mob_angle(m, pl.x, pl.z) + mob_random(900) - 450) & ANGLE_MASK;
  }
  if (m->time % 200 < 150 && !m->wall){
    mob_turn(m, m->goal_x, 40);
    mob_go(m, m->yaw, speed);
    if (cliff(m)){
      m->vx = 0;
      m->vz = 0;
      m->goal_x = (m->yaw + 2048) & ANGLE_MASK;
    }
  } else {
    if (m->wall) m->goal_x = (m->yaw + 1500 + mob_random(1000)) & ANGLE_MASK;
    mob_go(m, m->yaw, 0);
  }
}

/* Along one level axis; a step of one block is taken in passing. */
static void slide(struct Mob* m, struct MobKind* k, int dx, int dz){
  if (!dx && !dz) return;
  if (body_fits(m->x + dx, m->y, m->z + dz, k->half, k->height)){
    m->x += dx;
    m->z += dz;
    return;
  }
  int up = (m->y & ~FIX_MASK) + FIX_ONE;
  if (m->ground && !m->knock && body_fits(m->x, up, m->z, k->half, k->height) && body_fits(m->x + dx, up, m->z + dz, k->half, k->height)){
    m->y = up;
    m->x += dx;
    m->z += dz;
    return;
  }
  m->wall = 1;
  if (dx) m->vx = m->knock ? -m->vx / 2 : 0;
  if (dz) m->vz = m->knock ? -m->vz / 2 : 0;
}

void mob_move(struct Mob* m){
  struct MobKind* k = &mob_kinds[m->kind];
  int flies = (k->flags & MF_FLIES) && !m->knock;
  m->wall = 0;
  if (!flies){
    int waist = world_get(m->x >> FIX_SHIFT, (m->y + k->height / 2) >> FIX_SHIFT, m->z >> FIX_SHIFT);
    m->vy = fx_max(m->vy - GRAVITY, -FALL_MOST);
    if (g_blocks[waist].flags & BF_LIQUID){
      m->vy += (1500 - m->vy) >> 3;
      m->vx -= m->vx >> 4;
      m->vz -= m->vz >> 4;
    }
  }
  slide(m, k, m->vx, 0);
  slide(m, k, 0, m->vz);
  m->ground = 0;
  if (body_fits(m->x, m->y + m->vy, m->z, k->half, k->height)) m->y += m->vy;
  else {
    if (m->vy < 0){
      int floor = ((m->y + m->vy) & ~FIX_MASK) + FIX_ONE;
      if (floor <= m->y + 3000) m->y = floor;
      m->ground = 1;
    }
    m->vy = 0;
  }
  if (m->knock){
    m->knock -= 1;
    if (m->ground){
      m->vx -= m->vx >> 3;
      m->vz -= m->vz >> 3;
      if (m->knock > 6) m->knock = 6;
    }
  }
}

void mob_beside(struct Mob* m){
  int dx = m->x - pl.x;
  int dz = m->z - pl.z;
  struct MobKind* k = &mob_kinds[m->kind];
  int least = k->half + BODY_HALF;
  if (fx_abs(dx) >= least || fx_abs(dz) >= least || m->y > pl.y + BODY_HEIGHT || m->y + k->height < pl.y) return;
  int far = fx_max(fx_hypot(dx, dz), 256);
  if (far >= least) return;
  int out = (least - far) >> 2;
  slide(m, k, fx_mul(fx_div(dx, far), out), 0);
  slide(m, k, 0, fx_mul(fx_div(dz, far), out));
}

/* ---- eyes and ears ---- */

int mob_minds(struct Mob* m){
  int far = mob_far(m);
  if (pl.lost || (sb.mode == SB_CREATIVE && !m->angry)){
    m->hunts = 0;
    m->sees = 0;
    return 0;
  }
  if (((g_ticks + m->me) & 7) == 0){
    int most = m->hunts ? KEEPS_FAR : pl.soft && !m->angry ? SEES_SOFT : SEES_FAR;
    m->sees = far < most && mob_clear_line(m->x, m->y + mob_kinds[m->kind].height * 3 / 4, m->z, pl.x, pl.y + pl.eye, pl.z);
    if (m->sees){
      if (!m->hunts){
        m->hunts = 1;
        sound_at(mob_kinds[m->kind].voice, m->x, m->y, m->z, 170);
      }
      m->lost = 0;
    } else if (m->hunts){
      m->lost += 8;
      if (m->lost > (far > KEEPS_FAR ? 60 : 480)) m->hunts = 0;
    }
  }
  return m->hunts;
}

void mob_noise(int x, int y, int z, int loud){
  if (sb.mode == SB_CREATIVE) return;
  int reach = loud << (FIX_SHIFT - 3);                                 /* 200 is heard at 25 blocks */
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || (mob_kinds[m->kind].flags & MF_PEACE) || m->state != MS_ROAM) continue;
    if (fx_near_hypot(m->x - x, m->z - z) > reach || fx_abs(m->y - y) > reach) continue;
    /* It looks that way and goes there. */
    m->goal_x = mob_angle(m, x, z);
    m->time = 1;
  }
}

/* Under the ground nothing reaches it. */
int mob_hidden(struct Mob* m){ return ((m->kind == MOB_GNAWER || m->kind == MOB_FURROW) && m->model < 0) || (m->kind >= MOB_PART && m->kind < MOB_GRAZER && m->a); }

/* ---- taking turns ---- */

static int last_sign;                /* the tick it began */

/* Does the player have this place before their eyes? */
static int in_view(int x, int z){
  int dx = x - pl.x;
  int dz = z - pl.z;
  int c = fx_cos(pl.yaw >> 4);
  int s = fx_sin(pl.yaw >> 4);
  return fx_mul(dx, c) + fx_mul(dz, s) > fx_near_hypot(dx, dz) * 5 / 8;
}

int mob_may(struct Mob* m){
  m->waits += 1;
  if (mob_attackers >= ATTACKERS || !m->sees || pl.lost) return 0;
  if (!in_view(m->x, m->z) && m->waits < BEHIND_WAIT) return 0;
  int gap = sb.level == SB_HARD ? APART * 2 / 3 : sb.level == SB_CALM ? APART * 3 / 2 : APART;
  if (g_ticks - last_sign < gap && g_ticks >= last_sign) return 0;
  last_sign = g_ticks;
  mob_attackers += 1;
  return 1;
}

/* A wall is a wall: no blow comes through one. `up` is how high over the feet of both it goes. */
int mob_reaches(struct Mob* m, int up){ return mob_clear_line(m->x, m->y + up, m->z, pl.x, pl.y + fx_min(up, FIX_ONE), pl.z); }

int mob_touch(struct Mob* m, int reach, int harm, int push){
  struct MobKind* k = &mob_kinds[m->kind];
  if (pl.lost || mob_far(m) > reach + k->half + BODY_HALF) return 0;
  if (m->y > pl.y + BODY_HEIGHT + reach / 2 || m->y + k->height + reach / 2 < pl.y) return 0;
  if (!mob_reaches(m, k->height / 2)) return 0;
  if (fight_dodges()){
    fight_slipped();
    return 2;
  }
  if (!sand_hurt(harm, m->x, m->z, push)) return 0;
  g_quake = fx_max(g_quake, 6 + harm * 3);
  /* Whoever wears an ember burns what touches them. */
  if (charm_worn(CHARM_EMBER)) mob_burn(m);
  return 1;
}

/* ---- being hit ---- */

void mob_burn(struct Mob* m){
  if (!m->kind || m->state == MS_DIES || mob_hidden(m)) return;
  m->fire = 150;
}

/* What has caught fire loses a point every half second, and one sees it. */
static void burns(struct Mob* m){
  m->fire -= 1;
  if (m->fire % 4 == 0){
    int at[3];
    int half = mob_kinds[m->kind].height / 2;
    mob_about(m->x, m->y + half, m->z, 20000, half, at);
    spark(at[0], at[1], at[2], 0, 900, 0, m->fire & 4 ? 0x4AF : 0x27F, 22, 6);
  }
  if (m->fire % 30) return;
  m->life -= 1;
  m->flash = 2;
  if (m->life <= 0) mob_state(m, MS_DIES);
}

/* Crumbs of the colours of a creature are those of a block that looks like it. */
static int crumbs_of(int kind){ return kind == MOB_PUFFCAP ? BLOCK_CAP_RED : BLOCK_DEADWOOD; }

int mob_hurt(struct Mob* m, int harm, int yaw, int push, int how){
  struct MobKind* k = &mob_kinds[m->kind];
  if (!m->kind || m->state == MS_DIES) return 0;
  if (m->kind >= MOB_PART && m->kind < MOB_GRAZER) return guard_struck(m, harm, yaw, how);
  int mx = m->x - fx_mul(fx_cos(yaw), k->half);
  int my = m->y + k->height / 2;
  int mz = m->z - fx_mul(fx_sin(yaw), k->half);
  int counter = m->state == MS_SIGN && m->sign - m->time <= COUNTER && how != HOW_FIRE && how != HOW_BLAST;
  if (m->state == MS_REEL || m->state == MS_OPEN || counter) harm = m->state == MS_OPEN ? harm * 3 / 2 : harm * 2;
  m->angry = 1;
  m->hunts = 1;
  m->lost = 0;
  switch (m->kind){
  case MOB_SKITTER: harm = skitter_hit(m, harm); break;
  case MOB_GLOOMLING: harm = gloomling_hit(m, harm); break;
  case MOB_PUFFCAP: harm = puffcap_hit(m, harm, how); break;
  case MOB_NIGHTWING: harm = nightwing_hit(m, harm); break;
  case MOB_SPINDLE: harm = spindle_hit(m, harm, how); break;
  case MOB_THORNBACK: harm = thornback_hit(m, harm, yaw, how); break;
  case MOB_GNAWER: harm = gnawer_hit(m, harm); break;
  case MOB_CLODDER: harm = clodder_hit(m, harm, yaw, how); break;
  case MOB_STILL: harm = still_hit(m, harm, how); break;
  case MOB_LANTERNJAW: harm = lanternjaw_hit(m, harm); break;
  case MOB_FURROW: if (m->state != MS_OPEN && m->state != MS_REEL) harm = fx_max(harm / 2, 1); break;
  case MOB_SHARDBACK: harm = shardback_hit(m, harm, how); break;
  case MOB_ICEHORN: harm = icehorn_hit(m, harm, yaw, how); break;
  case MOB_BOGMAW: harm = bogmaw_hit(m, harm, how); break;
  case MOB_CINDERHOUND: harm = hound_hit(m, harm, how); break;
  case MOB_SLAGGER: harm = slagger_hit(m, harm, how); break;
  case MOB_WISP_MOTHER: harm = mother_hit(m, harm); break;
  case MOB_CHOIR: harm = choir_hit(m, harm); break;
  case MOB_HOOKSAIL: harm = hooksail_hit(m, harm); break;
  case MOB_ECHO: harm = echo_hit(m, harm); break;
  default: if (m->kind >= MOB_GRAZER) harm = beast_hit(m, harm);
  }
  if (harm < -1) return 0;
  if (harm < 0){
    /* It does not hurt it: one hears and sees that. */
    spark_burst(mx, my, mz, 0x8DF, 9, 5200, 6);
    sound_at(SFX_GLANCE, mx, my, mz, 230);
    fight_stop(3);
    return 0;
  }
  m->life -= harm;
  if (harm > 0) lore_hurt(m->kind, how);
  int stop = m->life <= 0 || counter ? 6 : harm >= 8 ? 5 : 3;
  if (how <= HOW_SPEAR) fight_stop(stop);
  m->stop = (short)stop;
  m->flash = MOB_WHITE;
  dust((mx - FIX_HALF) >> FIX_SHIFT, (my - FIX_HALF) >> FIX_SHIFT, (mz - FIX_HALF) >> FIX_SHIFT, crumbs_of(m->kind), 3);
  spark_burst(mx, my, mz, 0xDEF, 5, 4200, 5);
  sound_at(m->kind == MOB_CLODDER || m->kind == MOB_STILL || m->kind == MOB_SHARDBACK || m->kind == MOB_SLAGGER ? SFX_HIT_STONE : m->kind == MOB_THORNBACK || m->kind == MOB_SPINDLE || m->kind == MOB_ICEHORN ? SFX_HIT_HARD : SFX_HIT, m->x, m->y, m->z, 235);
  sound_at(k->cry, m->x, m->y, m->z, 90);
  push = push * k->push >> 8;
  if (push){
    m->vx = fx_mul(fx_cos(yaw), push);
    m->vz = fx_mul(fx_sin(yaw), push);
    if (k->flags & MF_LIGHT){
      m->vy = fx_max(m->vy, push >> 1);
      m->ground = 0;
    }
    m->knock = (short)(8 + (push >> 10));
  }
  if (counter){
    mob_reel(m, REEL_TIME);
    spark_burst(mx, my, mz, 0x5DF, 22, 7400, 7);
    sound_at(SFX_COUNTER, mx, my, mz, 235);
    g_quake = fx_max(g_quake, 10);
  }
  if (m->life <= 0) mob_state(m, MS_DIES);
  return 1;
}

int mob_strike(int x, int y, int z, int yaw, int half, int reach, int harm, int push, int how){
  int n = 0;
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || m->state == MS_DIES || mob_hidden(m)) continue;
    struct MobKind* k = &mob_kinds[m->kind];
    int dx = m->x - x;
    int dz = m->z - z;
    if (fx_abs(dx) > reach + k->half || fx_abs(dz) > reach + k->half) continue;
    int far = fx_hypot(dx, dz);
    if (far - k->half > reach) continue;
    /* Its height: from the ground to well over the head, higher if one looks up. */
    int up = m->y - y;
    if (up > 78000 + fx_max(fx_mul(look_y, reach), 0) || up + k->height < -150000 + fx_min(fx_mul(look_y, reach), 0)) continue;
    int to = far < 20000 ? yaw : fx_atan2(dz >> 4, dx >> 4) & ANGLE_MASK;
    int wide = far < FIX_ONE / 2 ? 2048 : half + fx_atan2(k->half >> 4, far >> 4);
    if (fx_abs(between(to, yaw)) > wide) continue;
    if (!mob_clear_line(x, y, z, m->x, m->y + k->height / 2, m->z) && !mob_clear_line(x, y, z, m->x, m->y + k->height - 2000, m->z)) continue;
    /* The push goes away from who strikes, a little in the direction of the look. */
    mob_hurt(m, harm, to, push, how);
    n += 1;
  }
  return n;
}

int mob_near(int reach, int* x, int* y, int* z){
  int best = reach << FIX_SHIFT;
  int found = -1;
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || (mob_kinds[m->kind].flags & MF_PEACE) || m->state == MS_DIES || mob_hidden(m)) continue;
    int far = mob_far3(m) - mob_kinds[m->kind].half;
    if (far >= best) continue;
    best = far;
    found = i;
  }
  if (found < 0) return -1;
  *x = mobs[found].x;
  *y = mobs[found].y + mob_kinds[mobs[found].kind].height / 2;
  *z = mobs[found].z;
  return found;
}

/* ---- coming and going ---- */

void mob_free(struct Mob* m){ m->kind = 0; }

int mob_new(int kind, int x, int y, int z){
  if (kind <= 0 || kind >= MOB_KINDS || !mob_kinds[kind].life) return -1;
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (m->kind) continue;
    unsigned char* p = (unsigned char*)m;
    for (int n = 0; n < (int)sizeof(struct Mob); ++n) p[n] = 0;
    m->kind = (short)kind;
    m->me = (short)i;
    m->x = x;
    m->y = y;
    m->z = z;
    m->life = mob_kinds[kind].life;
    m->model = mob_kinds[kind].model;
    m->yaw = mob_random(ANGLE_COUNT);
    if (kind != MOB_CLODDER && kind != MOB_GNAWER && kind != MOB_FURROW && kind != MOB_WISP_MOTHER) m->a = mob_random(1024);     /* so that no two do the same */
    return i;
  }
  return -1;
}

void mob_leaves(struct Mob* m, int item, int least, int most, int chance){
  if (charm_worn(CHARM_THIEF)) chance = chance * 3 / 2;
  if (mob_random(256) >= chance) return;
  lore_left(m->kind, item);
  loot(m->x, m->y + mob_kinds[m->kind].height / 2, m->z, item, least + mob_random(most - least + 1));
}

void mob_puff(struct Mob* m, int colour, int count){
  int y = m->y + mob_kinds[m->kind].height / 2;
  spark_burst(m->x, y, m->z, colour, count, 3600, 0);
}

void mob_clear(void){
  for (int i = 0; i < MOBS; ++i) mobs[i].kind = 0;
  way_forget();
  webs_clear();
  beasts_clear();
  nests_clear();
  lands_clear();
  deep_clear();
  beast_kinds();
  shots_clear();
}

void mob_shift(int dx, int dz){
  dx <<= FIX_SHIFT;
  dz <<= FIX_SHIFT;
  for (int i = 0; i < MOBS; ++i){
    mobs[i].x -= dx;
    mobs[i].z -= dz;
    /* For most a goal is an angle; a gloomling on its way to a light keeps the place of that, and
     * a furrow where it has heard somebody. */
    if ((mobs[i].kind == MOB_GLOOMLING && mobs[i].state == MS_OWN) || mobs[i].kind == MOB_FURROW){
      mobs[i].goal_x -= dx;
      mobs[i].goal_z -= dz;
    }
  }
  shots_shift(dx, dz);
  deep_shift(dx, dz);
  echo_shift(dx, dz);
  way_shift(dx >> FIX_SHIFT, dz >> FIX_SHIFT);
  webs_shift(dx >> FIX_SHIFT, dz >> FIX_SHIFT);
  lands_shift(dx >> FIX_SHIFT, dz >> FIX_SHIFT);
}

void mob_tile_out(int x0, int z0){
  for (int i = 0; i < MOBS; ++i){
    int x = (mobs[i].x >> FIX_SHIFT) - x0;
    int z = (mobs[i].z >> FIX_SHIFT) - z0;
    if (mobs[i].kind && x >= 0 && z >= 0 && x < TILE_CELLS && z < TILE_CELLS) mob_free(&mobs[i]);
  }
}

/* In the light of day what belongs to the night falls to dust, unless it is just fighting. */
static void daylight(struct Mob* m){
  int cell = CELL(m->x >> FIX_SHIFT, m->z >> FIX_SHIFT);
  int lite = g_lite[(cell << COLUMN_SHIFT) + fx_clamp((m->y + mob_kinds[m->kind].height) >> FIX_SHIFT, 0, WORLD_H - 1)];
  if ((lite & LITE_BLOCKED) || LITE_SUN(lite) < 9 || sky_night() > 30){
    m->dusk = 0;
    return;
  }
  m->dusk += 8;
  if (m->dusk < DUST_TIME || (m->hunts && m->dusk < DUST_TIME * 6)) return;
  mob_puff(m, 0x667, 26);
  mob_free(m);
}

/* No two in the same place: a quarter of the pairs in every tick. */
static void apart(void){
  for (int i = g_ticks & 3; i < MOBS; i += 4){
    struct Mob* m = &mobs[i];
    if (!m->kind) continue;
    int half = mob_kinds[m->kind].half;
    for (int j = 0; j < MOBS; ++j){
      struct Mob* o = &mobs[j];
      if (!o->kind || i == j) continue;
      int least = half + mob_kinds[o->kind].half;
      int dx = m->x - o->x;
      int dz = m->z - o->z;
      if (fx_abs(dx) >= least || fx_abs(dz) >= least || fx_abs(m->y - o->y) > FIX_ONE) continue;
      m->vx += dx >= 0 ? 900 : -900;
      m->vz += dz >= 0 ? 900 : -900;
    }
  }
}

/* ---- every tick ---- */

/* What it leaves behind, for good. */
static void leave(struct Mob* m){
  sb.count[COUNT_BEATEN] += !(mob_kinds[m->kind].flags & MF_PEACE);
  switch (m->kind){
  case MOB_SKITTER: mob_leaves(m, ITEM_PLATE, 1, 1, 170); break;
  case MOB_GLOOMLING:
    mob_leaves(m, ITEM_GLOOM, 1, 2, 220);
    if (m->b) mob_leaves(m, ITEM_LUMEN, 1, 2, 256);
    gloomling_bursts(m);
    break;
  case MOB_PUFFCAP:
    mob_leaves(m, ITEM_SPORE, 1, 3, 230);
    mob_leaves(m, BLOCK_TOADSTOOL, 1, 1, 120);
    break;
  case MOB_NIGHTWING: mob_leaves(m, ITEM_FEATHER, 1, 3, 230); break;
  case MOB_SPINDLE:
    mob_leaves(m, ITEM_SILK, 1, 3, 230);
    mob_leaves(m, ITEM_LUMEN, 1, 2, 140);
    break;
  case MOB_THORNBACK:
    mob_leaves(m, ITEM_PLATE, 3, 5, 256);
    mob_leaves(m, ITEM_HIDE, 2, 4, 256);
    break;
  case MOB_CLODDER: clodder_falls(m); break;
  case MOB_STILL:
    mob_leaves(m, BLOCK_OLD_CARVED, 1, 3, 256);
    mob_leaves(m, ITEM_GEAR, 1, 2, 130);
    mob_leaves(m, ITEM_CHARM + CHARM_STONE, 1, 1, 26);
    break;
  case MOB_LANTERNJAW:
    mob_leaves(m, ITEM_FISH, 2, 3, 256);
    mob_leaves(m, ITEM_LUMEN, 2, 4, 220);
    mob_leaves(m, ITEM_CHARM + CHARM_GLOW, 1, 1, 50);
    break;
  case MOB_FURROW:
    mob_leaves(m, ITEM_HIDE, 2, 4, 256);
    mob_leaves(m, ITEM_DEW, 1, 1, 30);
    break;
  case MOB_SHARDBACK:
    mob_leaves(m, ITEM_SHARD + mob_random(8), 2, 4, 256);
    mob_leaves(m, ITEM_SHARD + mob_random(8), 1, 3, 200);
    break;
  case MOB_ICEHORN:
    mob_leaves(m, ITEM_SHARD + HEART_WHITE, 2, 4, 256);
    mob_leaves(m, ITEM_HIDE, 2, 3, 230);
    mob_leaves(m, ITEM_ICE_ANTLER, 1, 1, 90);
    break;
  case MOB_BOGMAW:
    if (m->c) mob_leaves(m, m->c, 1, 1, 256);
    mob_leaves(m, ITEM_PEPPER, 1, 2, 230);
    mob_leaves(m, ITEM_FIBRE, 2, 4, 230);
    break;
  case MOB_CINDERHOUND:
    mob_leaves(m, ITEM_COAL, 2, 4, 256);
    mob_leaves(m, ITEM_HIDE, 1, 2, 160);
    mob_leaves(m, ITEM_CHARM + CHARM_EMBER, 1, 1, 12);
    break;
  case MOB_SLAGGER:
    mob_leaves(m, ITEM_IRON, 3, 6, 256);
    mob_leaves(m, ITEM_STAR, 1, 2, 150);
    mob_leaves(m, ITEM_CINDER_BLADE, 1, 1, 26);
    break;
  case MOB_WISP_MOTHER:
    mob_leaves(m, ITEM_LUMEN, 6, 10, 256);
    mob_leaves(m, ITEM_SHARD + HEART_OPAL, 2, 4, 256);
    mob_leaves(m, ITEM_DEW, 1, 1, 110);
    break;
  case MOB_WISP: mob_leaves(m, ITEM_LUMEN, 1, 1, 110); break;
  case MOB_CHOIR:
    mob_leaves(m, ITEM_SHARD + HEART_VIOLET, 1, 3, 256);
    mob_leaves(m, BLOCK_BELL0 + mob_random(8), 1, 1, 150);
    mob_leaves(m, ITEM_BELL_HAMMER, 1, 1, 18);
    break;
  case MOB_HOOKSAIL:
    mob_leaves(m, ITEM_SILK, 2, 5, 256);
    mob_leaves(m, BLOCK_SAILCLOTH, 2, 5, 220);
    break;
  case MOB_ECHO:
    mob_leaves(m, ITEM_GLOOM, 4, 7, 256);
    mob_leaves(m, ITEM_SHARD + HEART_BLACK, 1, 3, 230);
    mob_leaves(m, ITEM_CHARM + CHARM_MOON, 1, 1, 36);
    break;
  default:
    if (m->kind >= MOB_GRAZER) beast_leaves(m);
    break;
  case MOB_GNAWER:
    if (m->a) mob_leaves(m, m->a, m->b, m->b, 256);
    mob_leaves(m, ITEM_COAL, 1, 3, 150);
    mob_leaves(m, mob_random(3) ? BLOCK_COPPER_ORE : BLOCK_IRON_ORE, 1, 3, 200);
    break;
  }
}

/* It is flung by the last blow, and where it comes down it bursts. 1: it is over. */
#define DIES_LATEST 26
static int die(struct Mob* m){
  if (m->kind == MOB_CLODDER || m->kind == MOB_BOGMAW){
    if (m->kind == MOB_BOGMAW) spark_burst(m->x, m->y + 20000, m->z, 0x395, 30, 5600, 0);
    leave(m);
    return 1;
  }
  mob_move(m);
  m->flash = (short)(m->time & 2);
  if (m->kind == MOB_FURROW) m->model = MODEL_FURROW;
  if (!(m->ground && m->time > 5) && !m->wall && m->time < DIES_LATEST) return 0;
  int x = m->x;
  int y = m->y + mob_kinds[m->kind].height / 2;
  int z = m->z;
  static short colours[22] = {0x456, 0x635, 0x567, 0x858, 0x346, 0x36C, 0x425, 0x456, 0x345, 0x889, 0x543, 0x5AD, 0xE9C, 0xFEC, 0x395, 0x48F, 0x59D, 0xFEB, 0xFEB, 0x9CE, 0x547, 0xF6A};
  int colour = colours[m->kind < 22 ? m->kind : 0];
  spark_burst(x, y, z, colour, 20, 5600, 0);
  spark_burst(x, y, z, 0xBCE, 9, 7000, 0);
  spark_trace(x, y, z, 0xBEF, 22);
  sound_at(SFX_MOB_BURSTS, x, y, z, 240);
  leave(m);
  return 1;
}

static void turn(struct Mob* m){
  if (m->state == MS_DIES){
    if (die(m)) mob_free(m);
    return;
  }
  if (m->state == MS_REEL && m->time > m->sign) mob_state(m, MS_HUNT);
  switch (m->kind){
  case MOB_SKITTER: skitter_turn(m); break;
  case MOB_GLOOMLING: gloomling_turn(m); break;
  case MOB_PUFFCAP: puffcap_turn(m); break;
  case MOB_NIGHTWING: nightwing_turn(m); break;
  case MOB_SPINDLE: spindle_turn(m); break;
  case MOB_THORNBACK: thornback_turn(m); break;
  case MOB_GNAWER: gnawer_turn(m); break;
  case MOB_CLODDER: clodder_turn(m); break;
  case MOB_STILL: still_turn(m); break;
  case MOB_LANTERNJAW: lanternjaw_turn(m); break;
  case MOB_FURROW: furrow_turn(m); break;
  case MOB_SHARDBACK: shardback_turn(m); break;
  case MOB_ICEHORN: icehorn_turn(m); break;
  case MOB_BOGMAW: bogmaw_turn(m); break;
  case MOB_CINDERHOUND: hound_turn(m); break;
  case MOB_SLAGGER: slagger_turn(m); break;
  case MOB_WISP_MOTHER: mother_turn(m); break;
  case MOB_WISP: wisp_turn(m); break;
  case MOB_CHOIR: choir_turn(m); break;
  case MOB_HOOKSAIL: hooksail_turn(m); break;
  case MOB_ECHO: echo_turn(m); break;
  default: if (m->kind >= MOB_GRAZER) beast_turn(m);
  }
}

void mob_tick(void){
  mob_attackers = 0;
  for (int i = 0; i < MOBS; ++i) if (mobs[i].kind && (mobs[i].state == MS_SIGN || mobs[i].state == MS_BLOW)) mob_attackers += 1;
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind) continue;
    int far = fx_max(fx_abs(m->x - pl.x), fx_abs(m->z - pl.z));
    if (far > GONE_FAR || !win_ready(m->x >> FIX_SHIFT, m->z >> FIX_SHIFT) || m->y < 0 || mob_goes(m)){
      mob_free(m);
      continue;
    }
    if (far > 40 << FIX_SHIFT && ((g_ticks + i) & 3)) continue;        /* far away one tick in four */
    if (m->flash > 0) m->flash -= 1;
    if (m->stop > 0){
      m->stop -= 1;
      continue;
    }
    if (m->slow > 0){
      m->slow -= 1;
      if (g_ticks % 6 == 0){
        int at[3];
        mob_about(m->x, m->y + mob_kinds[m->kind].height, m->z, 20000, 1, at);
        spark(at[0], at[1], at[2], 0, -300, 0, 0xFEC, 24, 3);
      }
    }
    if (m->fire > 0 && m->state != MS_DIES) burns(m);
    m->time += 1;
    turn(m);
    if (m->kind && (mob_kinds[m->kind].flags & MF_NIGHT) && ((g_ticks + i) & 7) == 0) daylight(m);
  }
  mob_come();
  lands_come();
  beast_come();
  apart();
  way_tick();
  shots_tick();
  webs_tick();
  nests_tick();
  lands_tick();
  deep_tick();
}

/* ---- the picture ---- */

void mob_model(struct Frame* f, int model, int pose, int x, int y, int z, int yaw, int hue, int bright){
  if (f->models >= DRAWN_MODELS || model < 0) return;
  struct ModelDraw* d = &f->model[f->models];
  f->models += 1;
  d->model = (short)model;
  d->pose = (short)pose;
  d->x = x;
  d->y = y;
  d->z = z;
  d->yaw = (short)yaw;
  d->hue = (unsigned char)hue;
  d->bright = (unsigned char)bright;
}

void mob_cube(struct Frame* f, int type, int x, int y, int z, int yaw, int flash){
  if (f->bodies >= DRAWN_BODIES) return;
  struct BodyDraw* d = &f->body[f->bodies];
  f->bodies += 1;
  d->which = -type;
  d->x = x;
  d->y = y;
  d->z = z;
  d->yaw = yaw;
  d->flash = flash;
}

void mob_spot(struct Frame* f, int x, int y, int z, int size, int colour, int glow){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots];
  f->spots += 1;
  s->x = x;
  s->y = y;
  s->z = z;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = 0;
}

/* Who reels sees stars: a ring of small lights goes round over the head. Nobody has to be told
 * what that means. */
static void reel_lights(struct Frame* f, struct Mob* m){
  struct MobKind* k = &mob_kinds[m->kind];
  for (int i = 0; i < 6; ++i){
    int a = (g_ticks * 60 + i * 683) & ANGLE_MASK;
    mob_spot(f, m->x + fx_mul(fx_cos(a), k->half + 8000), m->y + k->height + 14000 + (fx_sin(a * 2 & ANGLE_MASK) >> 4), m->z + fx_mul(fx_sin(a), k->half + 8000), 2, 0x5DF, 7);
  }
}

void mob_draw(struct Frame* f){
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind) continue;
    int x = m->x;
    int z = m->z;
    if (m->stop){
      /* It trembles where it has been hit. */
      x += (g_ticks & 2) ? 2600 : -2600;
      z += (g_ticks & 1) ? 1800 : -1800;
    }
    if (m->kind == MOB_CLODDER) clodder_draw(f, m, x, z);
    if (m->kind == MOB_GNAWER) gnawer_draw(f, m);
    if (m->kind == MOB_FURROW) furrow_draw(f, m);
    if (m->kind == MOB_SHARDBACK) shardback_draw(f, m);
    if (m->kind == MOB_ICEHORN) icehorn_draw(f, m);
    if (m->kind == MOB_BOGMAW) bogmaw_draw(f, m);
    if (m->kind == MOB_SLAGGER) slagger_draw(f, m);
    if (m->kind == MOB_WISP_MOTHER) mother_draw(f, m);
    if (m->kind == MOB_WISP && m->state != MS_DIES) wisp_draw(f, m);
    if (m->kind == MOB_CHOIR) choir_draw(f, m);
    if (m->kind == MOB_ECHO) echo_draw(f, m);
    /* What is of ice shines cold, whatever light falls on it. */
    int hue = m->flash ? HUE_FLASH : m->kind == MOB_ICEHORN ? HUE_ICE : m->kind == MOB_ECHO ? HUE_VIOLET : HUE_OWN;
    mob_model(f, m->model, m->pose, x, m->y, z, m->yaw, hue, m->flash ? 255 : m->bright);
    if (m->state == MS_REEL) reel_lights(f, m);
  }
  shots_draw(f);
  lands_draw(f);
  deep_draw(f);
}
