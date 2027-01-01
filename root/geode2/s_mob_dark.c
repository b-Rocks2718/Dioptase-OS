/* Those that are made of the dark (s_mob.h): gloomlings. */
#include "s_mob.h"

/* ---- gloomlings ----
 *
 * A drop of dark that floats and wants light, more than it wants the player: it goes to a torch
 * if one stands about, unless it has been hit, sits on it and drinks until it is out. So a
 * torch is a bait. Then it is fat and slow and shines, and who bursts it sets the
 * light free: a flash that stuns all others near by. After the player it hangs at some distance,
 * draws itself long, and darts through where they stood. Hit in the dart it bursts. */

#define GL_DRINK MS_OWN              /* it sits on a light */
#define GL_HIGH 40000                /* so high it hangs over the ground */
#define GL_RING 300000               /* 4.6 blocks from the player */
#define GL_FROM 460000
#define GL_SHY 210000                /* nearer than that it draws back */
#define GL_DART 24                   /* ticks */
#define GL_DART_SPEED 16500
#define GL_AIM 10                    /* the last ticks of its sign, in which it does not aim any more */
#define GL_DIZZY 58
#define GL_THIRST (13 << FIX_SHIFT)  /* so far it goes for a light */
#define GL_DRUNK 200                 /* ticks until a light is out */
#define GL_FLASH (7 << FIX_SHIFT)

/* What flies keeps a height over the ground, or over the player's feet if they are higher. */
void mob_hover(struct Mob* m, int high, int bob){
  int x = m->x >> FIX_SHIFT;
  int z = m->z >> FIX_SHIFT;
  int y = m->y >> FIX_SHIFT;
  int k = 0;
  while (k < 6 && !(g_blocks[world_get(x, y - k, z)].flags & (BF_SOLID | BF_LIQUID))) ++k;
  int want = ((y - k + 1) << FIX_SHIFT) + high;
  if (m->hunts) want = fx_max(want, pl.y + high - 20000);
  want += fx_sin((g_ticks * 40 + m->a * 4) & ANGLE_MASK) * bob >> 4;
  if (m->wall) want = m->y + FIX_ONE;
  m->vy += (fx_clamp((want - m->y) >> 4, -4000, 4000) - m->vy) >> 3;
}

/* Is there a torch it could drink? One looks for it now and then. */
static int thirst(struct Mob* m){
  int at[3];
  if ((g_ticks + m->me * 7) % 24 || m->b || m->angry) return 0;
  if (!light_nearest(BLOCK_TORCH, m->x >> FIX_SHIFT, m->y >> FIX_SHIFT, m->z >> FIX_SHIFT, GL_THIRST >> FIX_SHIFT, at)) return 0;
  m->goal_x = (at[0] << FIX_SHIFT) + FIX_HALF;
  m->goal_y = (at[1] << FIX_SHIFT) + 9000;
  m->goal_z = (at[2] << FIX_SHIFT) + FIX_HALF;
  mob_state(m, GL_DRINK);
  m->c = 0;
  return 1;
}

/* On its way to a light, and drinking it. */
static void drink(struct Mob* m){
  int far = fx_near_hypot(m->goal_x - m->x, m->goal_z - m->z);
  int x = m->goal_x >> FIX_SHIFT;
  int y = m->goal_y >> FIX_SHIFT;
  int z = m->goal_z >> FIX_SHIFT;
  if (world_get(x, y, z) != BLOCK_TORCH || m->time > 1500){
    mob_state(m, MS_ROAM);
    return;
  }
  int yaw = mob_angle(m, m->goal_x, m->goal_z);
  if (far > 9000) mob_turn(m, yaw, 60);
  mob_go(m, yaw, fx_min(2600, far >> 3));
  m->vy += (fx_clamp((m->goal_y - m->y) >> 4, -2600, 2600) - m->vy) >> 3;
  if (m->wall) m->vy = 1800;
  m->pose = (short)(POSE_GLOOMLING_HOVER + g_ticks / 9 % 4);
  if (far > 24000) return;
  if (m->c++ % 70 == 0) sound_at(SFX_DIMLING_SUCK, m->x, m->y, m->z, 200);
  if (m->c % 6 == 0) spark_fly(m->goal_x, m->goal_y + 26000, m->goal_z, m->x, m->y + 40000, m->z, 0x6DF, 14);
  m->bright = (short)(m->c * 160 / GL_DRUNK);
  if (m->c < GL_DRUNK) return;
  /* It is out. The torch itself is not eaten: it lies there. */
  set_block(x, y, z, BLOCK_AIR);
  loot(m->goal_x, m->goal_y + 20000, m->goal_z, BLOCK_TORCH, 1);
  m->b = 1;
  mob_state(m, MS_ROAM);
}

void gloomling_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_GLOOMLING];
  int after = m->state == GL_DRINK ? 0 : mob_minds(m);
  int hang = m->b ? POSE_GLOOMLING_FAT + (g_ticks / 14 & 1) : POSE_GLOOMLING_HOVER + g_ticks / 9 % 4;
  m->bright = (short)(m->b ? 200 : 50);
  switch (m->state){
  case MS_ROAM:
    if (after) mob_state(m, MS_HUNT);
    else if (!thirst(m)) mob_roam(m, 1700);
    mob_hover(m, GL_HIGH, 3);
    m->pose = (short)hang;
    break;
  case GL_DRINK:
    drink(m);
    if (m->state == GL_DRINK && m->angry && mob_far(m) < GL_FROM) mob_state(m, MS_HUNT);
    break;
  case MS_HUNT: {
    int far = mob_far(m);
    if (!after){
      mob_state(m, MS_ROAM);
      break;
    }
    if (thirst(m)) break;
    int speed = m->b ? k->speed / 2 : k->speed;
    if (!m->sees) mob_toward(m, speed);
    else if (far < GL_SHY && !m->b){
      mob_turn(m, mob_angle(m, pl.x, pl.z), k->turn);
      mob_go(m, m->yaw + 2048 + (m->me & 1 ? 300 : -300), 5600);
    }
    else mob_circle(m, GL_RING, speed);
    mob_hover(m, GL_HIGH, 4);
    m->pose = (short)hang;
    if (m->time > 20 + (m->a & 31) && far < GL_FROM && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_GLOOM_SIGN, m->x, m->y, m->z, 245);
    }
    break;
  }
  case MS_SIGN:
    /* It goes back a little, like a hand that takes aim. */
    if (m->time < m->sign - GL_AIM) mob_turn(m, mob_angle(m, pl.x, pl.z), 160);
    mob_go(m, m->yaw + 2048, 1500);
    mob_hover(m, GL_HIGH - 10000, 0);
    m->pose = (short)(POSE_GLOOMLING_DRAW + fx_min(m->time * 3 / m->sign, 2));
    m->bright = (short)(50 + m->time * 4);
    if (m->time >= m->sign){
      mob_state(m, MS_BLOW);
      m->c = 0;
      sound_at(SFX_GLOOM_DART, m->x, m->y, m->z, 245);
    }
    break;
  case MS_BLOW:
    m->vx = fx_mul(fx_cos(m->yaw), GL_DART_SPEED);
    m->vz = fx_mul(fx_sin(m->yaw), GL_DART_SPEED);
    m->vy = fx_clamp((pl.y + 26000 - m->y) >> 4, -1600, 1600);
    m->pose = (short)(POSE_GLOOMLING_DART + (m->time / 3 & 1));
    if (m->time & 1) spark(m->x, m->y + 36000, m->z, 0, 0, 0, 0xA66, 18, 3);
    if (!m->c) m->c = mob_touch(m, 14000, k->harm, 4600);
    if (m->time > GL_DART || m->wall || m->c == 1){
      m->waits = 0;
      mob_state(m, m->c == 1 ? MS_HUNT : MS_OPEN);
    }
    break;
  case MS_OPEN:
  case MS_REEL:
    mob_go(m, m->yaw, 0);
    mob_hover(m, GL_HIGH - 16000, 2);
    mob_turn(m, mob_angle(m, pl.x, pl.z), 50);                         /* one is to see its eyes roll */
    m->pose = (short)(POSE_GLOOMLING_DIZZY + m->time / 5 % 4);
    if (m->state == MS_OPEN && m->time > GL_DIZZY) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  if (m->state != MS_BLOW) mob_beside(m);
}

int gloomling_hit(struct Mob* m, int harm){
  if (m->state != MS_BLOW) return harm;
  /* Right out of its dart. */
  g_quake = fx_max(g_quake, 8);
  return m->life;
}

/* The light it has drunk comes out again. */
void gloomling_bursts(struct Mob* m){
  if (!m->b) return;
  int y = m->y + 40000;
  spark_burst(m->x, y, m->z, 0x6DF, 40, 9000, 8);
  spark_trace(m->x, y, m->z, 0xBEF, 60);
  sound_at(SFX_LAMP_RUSH, m->x, m->y, m->z, 255);
  for (int i = 0; i < MOBS; ++i){
    struct Mob* o = &mobs[i];
    if (!o->kind || o == m || (mob_kinds[o->kind].flags & MF_PEACE) || fx_near_hypot(o->x - m->x, o->z - m->z) > GL_FLASH || fx_abs(o->y - m->y) > GL_FLASH) continue;
    mob_reel(o, 150);
    o->flash = 8;
  }
}
