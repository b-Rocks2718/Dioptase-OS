/* Those of the woods and of the sky (s_mob.h): puffcaps, nightwings, spindles. */
#include "s_mob.h"

/* ---- puffcaps ----
 *
 * A fat small mushroom that is cross about everything and butts one's shins. A blow does it
 * little harm but fills it with air: it shoots off where the blow has sent it, bounces from
 * walls, can be struck again on the way, and bursts on the first creature it meets. So the best
 * thing one can do with a puffcap is to aim it. */

#define PU_AIR MS_OWN                /* full of air, on its way */
#define PU_FROM 220000               /* 3.4 blocks: so near it butts */
#define PU_BUTT 16                   /* ticks */
#define PU_BUTT_SPEED 12500
#define PU_DIZZY 46
#define PU_SPEED 19000               /* as fast as it is shot off: 17 blocks a second */
#define PU_AIR_TIME 150              /* then it is empty */
#define PU_BLAST 190000              /* 2.9 blocks */
#define PU_BLAST_HARM 11
#define PU_BOUNCE 3                  /* health each wall costs it */

/* It bursts, and whoever stands near is thrown back. */
static void burst(struct Mob* m){
  int x = m->x;
  int y = m->y + 34000;
  int z = m->z;
  spark_burst(x, y, z, 0x36C, 26, 9000, 0);
  spark_burst(x, y, z, 0xADF, 26, 6400, 5);
  sound_at(SFX_PUFF_BURST, x, y, z, 255);
  g_quake = fx_max(g_quake, mob_far(m) < 6 << FIX_SHIFT ? 18 : 0);
  m->state = MS_DIES;                                                  /* it does not hit itself */
  for (int i = 0; i < MOBS; ++i){
    struct Mob* o = &mobs[i];
    if (!o->kind || o == m || fx_near_hypot(o->x - x, o->z - z) > PU_BLAST + mob_kinds[o->kind].half || fx_abs(o->y - m->y) > PU_BLAST) continue;
    mob_hurt(o, PU_BLAST_HARM, fx_atan2(o->z - z, o->x - x) & ANGLE_MASK, 11000, HOW_BLAST);
  }
}

/* On its way through the air. */
static void in_the_air(struct Mob* m){
  if (m->time == 1){
    int yaw = fx_atan2(m->vz, m->vx) & ANGLE_MASK;
    m->vx = fx_mul(fx_cos(yaw), PU_SPEED);
    m->vz = fx_mul(fx_sin(yaw), PU_SPEED);
    m->vy = 1500;
    sound_at(SFX_PUFF_AIR, m->x, m->y, m->z, 235);
  }
  m->knock = 2;
  m->pose = (short)(POSE_PUFFCAP_AIR + (m->time / 3 & 1));
  m->yaw = (m->yaw + 190) & ANGLE_MASK;
  int vx = m->vx;
  int vz = m->vz;
  int fell = m->vy;
  m->vy += 170;                                                        /* it is light */
  mob_move(m);
  if (m->wall){
    if (m->vx != vx) m->vx = -vx * 7 / 8;
    if (m->vz != vz) m->vz = -vz * 7 / 8;
    m->life -= PU_BOUNCE;
    m->flash = 3;
    sound_at(SFX_PLACE_SOFT, m->x, m->y, m->z, 230);
    spark_burst(m->x, m->y + 30000, m->z, 0xADF, 6, 3600, 0);
  }
  if (m->ground){
    m->vy = fx_clamp(-fell * 3 / 4, 1700, 4200);
    m->ground = 0;
    m->vx = vx - (vx >> 5);
    m->vz = vz - (vz >> 5);
  }
  if (m->time % 3 == 0) spark(m->x, m->y + 26000, m->z, -m->vx >> 4, 200, -m->vz >> 4, 0xCDE, 20, 0);
  for (int i = 0; i < MOBS; ++i){
    struct Mob* o = &mobs[i];
    if (!o->kind || o == m || o->state == MS_DIES) continue;
    int near = mob_kinds[o->kind].half + 40000;
    if (fx_abs(o->x - m->x) > near || fx_abs(o->z - m->z) > near || m->y > o->y + mob_kinds[o->kind].height + 20000 || m->y + 60000 < o->y) continue;
    burst(m);
    return;
  }
  /* What comes back from a wall comes back at whoever has sent it. */
  if (m->c == 0 && m->time > 12 && fx_mul(pl.x - m->x, m->vx) + fx_mul(pl.z - m->z, m->vz) > 0) m->c = mob_touch(m, 10000, 2, 5000);
  if (m->life <= 0){
    burst(m);
    return;
  }
  if (m->time > PU_AIR_TIME || (m->time > 40 && fx_near_hypot(m->vx, m->vz) < 5000)){
    sound_at(SFX_LAMP_FADE, m->x, m->y, m->z, 200);
    m->knock = 0;
    mob_state(m, MS_OPEN);
  }
}

void puffcap_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_PUFFCAP];
  if (m->state == PU_AIR){
    in_the_air(m);
    return;
  }
  int after = mob_minds(m);
  int moves = fx_abs(m->vx) + fx_abs(m->vz) > 500;
  switch (m->state){
  case MS_ROAM:
    if (after) mob_state(m, MS_HUNT);
    /* Half of the time it only sits there: one takes it for a toadstool. */
    if ((g_ticks + m->me * 211) % 1600 < 800) mob_go(m, m->yaw, 0);
    else mob_roam(m, 1700);
    m->pose = (short)(POSE_PUFFCAP_WALK + (moves ? m->time / 8 % 4 : 0));
    break;
  case MS_HUNT:
    if (!after){
      mob_state(m, MS_ROAM);
      break;
    }
    if (mob_far(m) > PU_FROM * 3 / 4) mob_toward(m, k->speed);
    else {
      mob_turn(m, mob_angle(m, pl.x, pl.z), k->turn);
      mob_go(m, m->yaw, 0);
    }
    m->pose = (short)(POSE_PUFFCAP_WALK + g_ticks / 6 % 4);
    if (m->time > 26 && mob_far(m) < PU_FROM && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_PUFF_CROSS, m->x, m->y, m->z, 235);
    }
    break;
  case MS_SIGN:
    /* It stamps three times. */
    mob_go(m, m->yaw, 0);
    if (m->time < m->sign - 7) mob_turn(m, mob_angle(m, pl.x, pl.z), 110);
    m->pose = (short)(POSE_PUFFCAP_STAMP + (m->time * 6 / m->sign & 1));
    if (m->time % fx_max(m->sign / 3, 1) == 5){
      sound_at(SFX_PLACE_SOFT, m->x, m->y, m->z, 255);
      int x = m->x >> FIX_SHIFT;
      int y = (m->y - 9000) >> FIX_SHIFT;
      int z = m->z >> FIX_SHIFT;
      if (world_get(x, y, z) != BLOCK_AIR) dust(x, y + 1, z, world_get(x, y, z), 4);
    }
    if (m->time >= m->sign){
      mob_state(m, MS_BLOW);
      m->b = 0;
      sound_at(SFX_JUMP, m->x, m->y, m->z, 230);
    }
    break;
  case MS_BLOW:
    m->pose = POSE_PUFFCAP_BUTT;
    m->vx = fx_mul(fx_cos(m->yaw), PU_BUTT_SPEED);
    m->vz = fx_mul(fx_sin(m->yaw), PU_BUTT_SPEED);
    if (!m->b) m->b = mob_touch(m, 9000, k->harm, 6500);
    if (m->time > PU_BUTT || m->wall || m->b == 1){
      m->waits = 0;
      mob_state(m, MS_OPEN);
    }
    break;
  case MS_OPEN:
  case MS_REEL:
    mob_go(m, m->yaw, 0);
    m->pose = (short)(POSE_PUFFCAP_DIZZY + (m->time / 8 & 1));
    if (m->state == MS_OPEN && m->time > PU_DIZZY) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  if (m->state != MS_BLOW) mob_beside(m);
}

int puffcap_hit(struct Mob* m, int harm, int how){
  if (how == HOW_FIRE || how == HOW_BLAST) return harm;
  mob_state(m, PU_AIR);
  m->c = 0;
  return fx_max(harm / 4, 1);
}

/* ---- nightwings ----
 *
 * A thin dark kite with one eye that goes round high over one. It cries, higher and higher, and
 * its eye flares: then it dives, straight at one's head. It is as good as beaten by whoever
 * keeps still and strikes when it is almost there; it tumbles and lies on the ground. It dives
 * only out of a part of the sky that one has before one. */

#define NW_CLIMB MS_OWN              /* up again after a dive */
#define NW_HIGH 540000               /* 8.2 blocks over the player */
#define NW_RING 480000               /* and so far from them */
#define NW_DIVE 15500
#define NW_DIVE_TIME 80
#define NW_DOWN 110                  /* ticks it lies on the ground */
#define NW_LOCK 150000               /* so near it can not turn after one any more */

/* Towards a height over the player, slower near a ceiling. */
static void wing_height(struct Mob* m, int want){
  m->vy += (fx_clamp((want - m->y) >> 5, -3600, 3600) - m->vy) >> 3;
}

static void eye_flare(struct Mob* m, int strong){
  if (g_ticks % 2 == 0) spark_trace(m->x + fx_cos(m->yaw) / 2, m->y + 44000, m->z + fx_sin(m->yaw) / 2, strong ? 0x4AF : 0x26A, 8);
}

void nightwing_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_NIGHTWING];
  int after = mob_minds(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int x;
  int y;
  int z;
  m->bright = 40;
  switch (m->state){
  case MS_ROAM:
    if (after) mob_state(m, MS_HUNT);
    mob_turn(m, m->yaw + 40, 14);
    mob_go(m, m->yaw, 4200);
    wing_height(m, pl.y + NW_HIGH);
    if (m->wall) m->yaw = (m->yaw + 1200) & ANGLE_MASK;
    m->pose = (short)(POSE_NIGHTWING_GLIDE + g_ticks / 14 % 4);
    break;
  case NW_CLIMB:
  case MS_HUNT: {
    if (!after){
      mob_state(m, MS_ROAM);
      break;
    }
    int side = m->me & 1 ? 1 : -1;
    int off = fx_clamp((mob_far(m) - NW_RING) / 200, -900, 900);
    mob_turn(m, aim + side * (1024 - off), k->turn);
    mob_go(m, m->yaw, k->speed);
    wing_height(m, pl.y + NW_HIGH);
    m->pose = (short)(POSE_NIGHTWING_GLIDE + g_ticks / 9 % 4);
    if (m->state == NW_CLIMB){
      if (m->time > 70) mob_state(m, MS_HUNT);
      break;
    }
    /* From behind it does not come at all. */
    m->waits = 0;
    if (m->time > 60 + (m->a & 63) && m->y > pl.y + NW_HIGH / 2 && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_WING_CRY, m->x, m->y, m->z, 255);
    }
    break;
  }
  case MS_SIGN:
    mob_turn(m, aim, 140);
    mob_go(m, m->yaw, 700);
    wing_height(m, m->y + 9000);
    m->pose = (short)(POSE_NIGHTWING_CRY + (m->time / 4 & 1));
    eye_flare(m, m->time > m->sign / 2);
    if (m->time >= m->sign){
      mob_state(m, MS_BLOW);
      m->b = 0;
      m->c = 0;
      sound_at(SFX_WING_DIVE, m->x, m->y, m->z, 255);
    }
    break;
  case MS_BLOW: {
    /* It goes for the head until it is close; then it keeps to its line. */
    int far = mob_far3(m);
    if (!m->c){
      int dx = pl.x - m->x;
      int dy = pl.y + 66000 - m->y;
      int dz = pl.z - m->z;
      int all = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 256);
      m->vx += (fx_mul(fx_div(dx, all), NW_DIVE) - m->vx) >> 2;
      m->vy += (fx_mul(fx_div(dy, all), NW_DIVE) - m->vy) >> 2;
      m->vz += (fx_mul(fx_div(dz, all), NW_DIVE) - m->vz) >> 2;
      m->yaw = aim;
      if (far < NW_LOCK) m->c = 1;
    } else if (m->y < pl.y + 60000) m->vy += (900 - m->vy) >> 2;       /* and out again flat over the ground */
    m->pose = (short)(POSE_NIGHTWING_DIVE + (m->time / 3 & 1));
    eye_flare(m, 1);
    if (!m->b) m->b = mob_touch(m, 9000, k->harm, 6000);
    if (m->wall || m->ground){
      /* Into the ground, because one has gone aside: it lies there as well. */
      m->knock = 14;
      mob_state(m, MS_OPEN);
      sound_at(SFX_LAND, m->x, m->y, m->z, 230);
    } else if (m->time > NW_DIVE_TIME || (m->c && far > 5 << FIX_SHIFT)) mob_state(m, NW_CLIMB);
    break;
  }
  case MS_OPEN:
  case MS_REEL:
    m->pose = (short)(POSE_NIGHTWING_DOWN + m->time / 6 % 3);
    m->knock = 3;                                                      /* it does not fly */
    if (m->time % 20 == 5) sound_at(SFX_MOTH_WING, m->x, m->y, m->z, 90);
    if (m->time > NW_DOWN || (m->state == MS_REEL && m->time >= m->sign)){
      m->knock = 0;
      m->vy = 5000;
      mob_state(m, NW_CLIMB);
    }
    break;
  }
  if (m->state == NW_CLIMB && m->wall && mob_near(1, &x, &y, &z) < 0) m->yaw = (m->yaw + 900) & ANGLE_MASK;
  mob_move(m);
}

int nightwing_hit(struct Mob* m, int harm){
  if (m->state == MS_OPEN || m->state == MS_REEL) return harm;
  /* Out of the air, whether by the sword or by an arrow. */
  if (m->state == MS_BLOW) harm = harm * 2;
  m->vy = 1000;
  mob_state(m, MS_OPEN);
  sound_at(SFX_MOTH_DUST, m->x, m->y, m->z, 230);
  return harm;
}

/* ---- spindles ----
 *
 * Four legs like twigs, taller than a man, and one lamp. While it stands still among the trees
 * it is one of them. Then the lamp opens, and glows brighter until a slow bolt of light comes out
 * of it, which one can strike back. It keeps its distance, and throws webs where one stands. */

#define SP_FAR 560000                /* 8.5 blocks: there it would like to be */
#define SP_NEAR 300000               /* nearer than that it goes backwards */
#define SP_SEES (15 << FIX_SHIFT)
#define SP_BOLT 8200                 /* 7.5 blocks a second */
#define SP_OPEN 48
#define SP_CROWDED 250000            /* 3.8 blocks: it does not shoot at so short a way, but leaps back */
#define SP_LEAP_AGAIN 260            /* ticks until it can do that again; till then it only droops */
#define SP_EYE 118000                /* the height of its lamp */
#define WEBS 24
#define WEB_TIME 720

struct Web {
  int x;
  int y;
  int z;
  int left;                          /* ticks; 0: a free place */
};
static struct Web webs[WEBS];

void webs_shift(int dx, int dz){
  for (int i = 0; i < WEBS; ++i){
    webs[i].x -= dx;
    webs[i].z -= dz;
  }
}

/* They do not stay for ever. */
void webs_tick(void){
  for (int i = 0; i < WEBS; ++i){
    struct Web* w = &webs[i];
    if (!w->left) continue;
    w->left -= 1;
    if (!w->left && world_get(w->x, w->y, w->z) == BLOCK_WEB) set_passing(w->x, w->y, w->z, BLOCK_AIR);
  }
}

void webs_clear(void){ for (int i = 0; i < WEBS; ++i) webs[i].left = 0; }

/* A thrown web lies down over some blocks around a place. */
void web_lands(int x, int y, int z){
  for (int i = 0; i < 5; ++i){
    int bx = (x >> FIX_SHIFT) + (i < 4 ? dir_x[i] : 0);
    int bz = (z >> FIX_SHIFT) + (i < 4 ? dir_z[i] : 0);
    int by = (y >> FIX_SHIFT) + 1;
    for (int k = 0; k < 4 && !(g_blocks[world_get(bx, by - 1, bz)].flags & BF_SOLID); ++k) by -= 1;
    if (world_get(bx, by, bz) != BLOCK_AIR || !(g_blocks[world_get(bx, by - 1, bz)].flags & BF_SOLID)) continue;
    for (int w = 0; w < WEBS; ++w){
      if (webs[w].left) continue;
      webs[w].x = bx;
      webs[w].y = by;
      webs[w].z = bz;
      webs[w].left = WEB_TIME + i * 9;
      set_passing(bx, by, bz, BLOCK_WEB);
      break;
    }
  }
  sound_at(SFX_PLACE_SOFT, x, y, z, 220);
}

void spindle_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_SPINDLE];
  int after = mob_minds(m);
  int far = mob_far(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int moves = fx_abs(m->vx) + fx_abs(m->vz) > 600;
  m->bright = 0;
  if (m->d > 0) m->d -= 1;
  if (far < SP_CROWDED && m->ground && !m->knock && (m->state == MS_SIGN || (m->state == MS_HUNT && !m->d))){
    /* Startled: it shuts its lamp and leaps back, or has nowhere to go. */
    if (m->d) mob_state(m, MS_OPEN);
    else {
      m->vx = -fx_mul(fx_cos(aim), 13500);
      m->vz = -fx_mul(fx_sin(aim), 13500);
      m->vy = 3300;
      m->knock = 24;
      m->d = SP_LEAP_AGAIN;
      mob_state(m, MS_HUNT);
    }
    m->waits = 0;
    sound_at(SFX_BREAK_WOOD, m->x, m->y, m->z, 160);
  }
  switch (m->state){
  case MS_ROAM:
    m->pose = POSE_SPINDLE_STILL;
    mob_go(m, m->yaw, 0);
    if (after && far < SP_SEES) mob_state(m, MS_HUNT);
    break;
  case MS_HUNT:
    if (!after){
      mob_state(m, MS_ROAM);
      break;
    }
    if (far < SP_NEAR){
      mob_turn(m, aim, k->turn);
      mob_go(m, m->yaw + 2048 + (m->wall ? 700 : 0), k->speed);
    } else if (far > SP_FAR || !m->sees) mob_toward(m, k->speed);
    else mob_circle(m, (SP_NEAR + SP_FAR) / 2, k->speed / 2);
    m->pose = (short)(POSE_SPINDLE_WALK + (moves ? g_ticks / 7 % 4 : 0));
    if (m->time > 34 + (m->a & 31) && far < SP_FAR + FIX_ONE && mob_may(m)){
      mob_sign(m);
      m->b += 1;
      m->c = m->b % 3 == 0;                                            /* every third time a web */
      sound_at(m->c ? SFX_ROOT_GROW : SFX_SPINDLE_EYE, m->x, m->y, m->z, 235);
    }
    break;
  case MS_SIGN: {
    int part = m->time * 3 / m->sign;
    mob_turn(m, aim, 90);
    mob_go(m, m->yaw, 0);
    if (m->c) m->pose = (short)(POSE_SPINDLE_ARMS + (part > 0));
    else {
      m->pose = (short)(POSE_SPINDLE_EYE + fx_min(part, 2));
      if (g_ticks % 3 == 0) spark_fly(m->x + mob_random(90000) - 45000, m->y + SP_EYE + mob_random(70000) - 35000, m->z + mob_random(90000) - 45000,
                                      m->x + fx_cos(m->yaw) / 3, m->y + SP_EYE, m->z + fx_sin(m->yaw) / 3, 0xFEA, 12);
    }
    if (m->time < m->sign) break;
    int x = m->x + fx_cos(m->yaw) / 2;
    int y = m->y + SP_EYE;
    int z = m->z + fx_sin(m->yaw) / 2;
    if (m->c){
      int v[3];
      shot_aim(x, y, z, pl.x, pl.y, pl.z, 36, v);
      shot_new(SHOT_WEB, x, y, z, v[0], v[1], v[2], 0, 0, 0);
      sound_at(SFX_MOTH_WING, x, y, z, 230);
    } else {
      int dx = pl.x - x;
      int dy = pl.y + 70000 - y;
      int dz = pl.z - z;
      int all = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 256);
      shot_new(SHOT_BOLT, x, y, z, fx_mul(fx_div(dx, all), SP_BOLT), fx_mul(fx_div(dy, all), SP_BOLT), fx_mul(fx_div(dz, all), SP_BOLT), k->harm, 0, 0);
      sound_at(SFX_SPINDLE_BOLT, x, y, z, 235);
    }
    m->waits = 0;
    mob_state(m, MS_OPEN);
    break;
  }
  case MS_BLOW:
  case MS_OPEN:
  case MS_REEL:
    mob_go(m, m->yaw, 0);
    m->pose = (short)(POSE_SPINDLE_DROOP + (m->time / 12 & 1));
    if (m->state != MS_REEL && m->time > SP_OPEN) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  mob_beside(m);
}

int spindle_hit(struct Mob* m, int harm, int how){
  /* Its own light is too much for it. */
  if (how == HOW_SPARK) mob_reel(m, 90);
  return harm;
}
