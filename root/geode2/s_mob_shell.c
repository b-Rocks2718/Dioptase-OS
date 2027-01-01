/* Those that wear a shell (s_mob.h): skitters. */
#include "s_mob.h"

/* ---- skitters ----
 *
 * They come in packs, run round one in short dashes, and one or two at a time leap. Before it
 * leaps a skitter presses itself to the ground and the blade on its back stands up and burns.
 * It leaps at the place where one stood when it left the ground: whoever has gone aside sees
 * it land on its back, kicking. */

#define SK_LEAP 22                   /* ticks in the air */
#define SK_BACK 62                   /* and then on its back */
#define SK_FROM (6 << FIX_SHIFT)     /* so near it leaps */
#define SK_RING 295000               /* and so far from one it runs about: 4.5 blocks */
#define SK_CROWDED 215000            /* nearer than that it springs back, and then it leaps */
#define SK_AIM 9                     /* the last ticks of its sign, in which it does not aim any more */

void skitter_turn(struct Mob* m){
  int after = mob_minds(m);
  m->bright = 0;
  switch (m->state){
  case MS_ROAM:
    if (after) mob_state(m, MS_HUNT);
    mob_roam(m, 2600);
    m->pose = (short)(POSE_SKITTER_RUN + (fx_abs(m->vx) + fx_abs(m->vz) > 500 ? m->time / 4 % 4 : 0));
    break;
  case MS_HUNT: {
    if (!after){
      mob_state(m, MS_ROAM);
      break;
    }
    /* In dashes: 26 ticks run, 12 look. */
    int dash = (g_ticks + m->a) % 38 < 26;
    int far = mob_far(m);
    if (far < SK_CROWDED && m->ground && !m->knock && m->c <= 0 && m->time > 6){
      int away = mob_angle(m, pl.x, pl.z) + 2048 + (m->me & 1 ? 420 : -420);
      m->vx = fx_mul(fx_cos(away & ANGLE_MASK), 9800);
      m->vz = fx_mul(fx_sin(away & ANGLE_MASK), 9800);
      m->vy = 2500;
      m->knock = 14;
      m->c = 150;                                                      /* once, and not again so soon */
      m->time = fx_max(m->time, 60);
      sound_at(SFX_SKITTER_VOICE, m->x, m->y, m->z, 170);
    }
    if (m->c > 0) m->c -= 1;
    if (!dash){
      mob_go(m, m->yaw, 0);
      mob_turn(m, mob_angle(m, pl.x, pl.z), mob_kinds[MOB_SKITTER].turn);
    } else if (far > SK_FROM) mob_toward(m, mob_kinds[MOB_SKITTER].speed);
    else mob_circle(m, SK_RING, mob_kinds[MOB_SKITTER].speed);
    m->pose = (short)(POSE_SKITTER_RUN + (dash ? g_ticks / 3 % 4 : 0));
    if (m->time > 24 + (m->a & 31) && far < SK_FROM && m->ground && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_SKITTER_SIGN, m->x, m->y, m->z, 235);
    }
    break;
  }
  case MS_SIGN:
    mob_go(m, m->yaw, 0);
    if (m->time < m->sign - SK_AIM) mob_turn(m, mob_angle(m, pl.x, pl.z), 200);
    m->pose = (short)(POSE_SKITTER_CROUCH + (m->time < 7 ? 0 : 1 + (m->time / 3 & 1)));
    m->bright = (short)(m->time * 5);
    if (m->time >= m->sign){
      /* To where they are now, or as far as it can. */
      int far = fx_clamp(mob_far(m) + 30000, 100000, 400000);
      m->vx = fx_mul(fx_cos(m->yaw), far) / SK_LEAP;
      m->vz = fx_mul(fx_sin(m->yaw), far) / SK_LEAP;
      m->vy = 240 * SK_LEAP / 2 + fx_clamp((pl.y - m->y) / SK_LEAP, -1000, 3200);
      m->ground = 0;
      m->b = 0;
      mob_state(m, MS_BLOW);
      sound_at(SFX_SKITTER_LEAP, m->x, m->y, m->z, 230);
    }
    break;
  case MS_BLOW:
    m->pose = POSE_SKITTER_LEAP;
    m->bright = 160;
    if (!m->b && m->time > 3){
      int hit = mob_touch(m, 16000, mob_kinds[MOB_SKITTER].harm, 4200);
      if (hit){
        m->b = hit;
        if (hit == 1){
          /* It springs back off whom it has hit. */
          m->vx = -m->vx / 2;
          m->vz = -m->vz / 2;
          m->vy = 2600;
        }
      }
    }
    if (m->ground && m->time > 4){
      sound_at(SFX_PLACE_WOOD, m->x, m->y, m->z, 200);
      if (m->b == 1) mob_state(m, MS_HUNT);
      else mob_state(m, MS_OPEN);
      m->waits = 0;
    }
    break;
  case MS_OPEN:
  case MS_REEL:
    m->pose = (short)(POSE_SKITTER_BACK + m->time / 5 % POSES_SKITTER_BACK);
    mob_go(m, m->yaw, 0);
    if (m->time % 16 == 1) sound_at(SFX_DIG_WOOD, m->x, m->y, m->z, 70);
    if (m->state == MS_OPEN && m->time > SK_BACK){
      mob_state(m, MS_HUNT);
      m->vy = 2400;
    }
    break;
  }
  /* What stands in its way it climbs. */
  if (m->wall && (m->state == MS_HUNT || m->state == MS_ROAM) && !m->knock){
    m->vy = 3000;
    m->pose = (short)(POSE_SKITTER_WALL + (g_ticks / 5 & 1));
    m->round = 0;
  }
  mob_move(m);
  if (m->state != MS_BLOW) mob_beside(m);
}

int skitter_hit(struct Mob* m, int harm){
  /* Out of the air, or flung: it comes down on its back. */
  if (m->state != MS_OPEN && m->state != MS_REEL) mob_state(m, MS_OPEN);
  return harm;
}

/* ---- thornbacks ----
 *
 * The mother of the skitters: a low beast as large as a table, armoured from the horn to the
 * tail. It scrapes the ground and runs in a straight line, faster than anybody can. From the
 * front nothing touches it, and even from behind a blade only scratches. But it can not stop:
 * whoever stands before a wall and goes aside at the last moment sees it turn over, with its
 * belly up. A hammer cracks the armour, and then it is a beast like any other. */

#define TB_SKID MS_OWN               /* it has missed and tries to stop */
#define TB_FROM (15 << FIX_SHIFT)
#define TB_FAST 15200                /* 14 blocks a second */
#define TB_CRASH 8000                /* so fast it has to be to turn over at a wall */
#define TB_RUN 95                    /* ticks */
#define TB_OVER 150
#define TB_AIM 13                    /* the last ticks of its sign, in which it does not aim any more */
#define TB_FRONT 720                 /* 63 degrees to both sides */
#define TB_CRACKS 3                  /* blows of a hammer */

/* What is under it flies up behind it. */
static void kicks_up(struct Mob* m, int back){
  int x = (m->x - fx_mul(fx_cos(m->yaw), back)) >> FIX_SHIFT;
  int z = (m->z - fx_mul(fx_sin(m->yaw), back)) >> FIX_SHIFT;
  int y = (m->y - 9000) >> FIX_SHIFT;
  int type = world_get(x, y, z);
  if (type != BLOCK_AIR) dust(x, y + 1, z, type, 3);
}

/* It runs over whoever is in its way. */
static void bowls_over(struct Mob* m){
  for (int i = 0; i < MOBS; ++i){
    struct Mob* o = &mobs[i];
    if (!o->kind || o == m || o->knock || o->state == MS_DIES) continue;
    int near = mob_kinds[o->kind].half + mob_kinds[m->kind].half + 9000;
    if (fx_abs(o->x - m->x) > near || fx_abs(o->z - m->z) > near || fx_abs(o->y - m->y) > FIX_ONE) continue;
    mob_hurt(o, 5, m->yaw + (i & 1 ? 400 : -400) & ANGLE_MASK, 11000, HOW_BLAST);
  }
}

void thornback_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_THORNBACK];
  int after = mob_minds(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int cracked = m->c >= TB_CRACKS;
  int walk = cracked ? POSE_THORNBACK_CRACKED : POSE_THORNBACK_WALK;
  switch (m->state){
  case MS_ROAM:
    if (after) mob_state(m, MS_HUNT);
    mob_roam(m, 1500);
    m->pose = (short)(walk + (fx_abs(m->vx) + fx_abs(m->vz) > 400 ? m->time / 11 % 4 : 0));
    break;
  case MS_HUNT:
    if (!after){
      mob_state(m, MS_ROAM);
      break;
    }
    mob_toward(m, k->speed);
    m->pose = (short)(walk + g_ticks / 8 % 4);
    if (g_ticks % 32 == 0) sound_at(SFX_STEP_STONE, m->x, m->y, m->z, 200);
    if (m->time > 40 && mob_far(m) < TB_FROM && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_THORN_SNORT, m->x, m->y, m->z, 255);
    }
    break;
  case MS_SIGN:
    /* Three strokes of the claw, and the horn goes down. */
    mob_go(m, m->yaw, 0);
    if (m->time < m->sign - TB_AIM) mob_turn(m, aim, 90);
    m->pose = (short)(POSE_THORNBACK_SCRAPE + m->time / 5 % 3);
    if (m->time % 15 == 6){
      kicks_up(m, 40000);
      sound_at(SFX_DIG_STONE, m->x, m->y, m->z, 255);
    }
    if (m->time >= m->sign){
      mob_state(m, MS_BLOW);
      m->b = 0;
      m->d = 0;
      sound_at(SFX_GNAWER_BREAK, m->x, m->y, m->z, 200);
    }
    break;
  case MS_BLOW: {
    int speed = fx_min(5200 + m->time * 620, TB_FAST);
    int vx = m->vx;
    int vz = m->vz;
    mob_turn(m, aim, 5);
    m->vx = fx_mul(fx_cos(m->yaw), speed);
    m->vz = fx_mul(fx_sin(m->yaw), speed);
    m->pose = (short)(POSE_THORNBACK_CHARGE + m->time / 3 % 3);
    if (m->time % 4 == 0) kicks_up(m, 60000);
    if (m->time % 9 == 0) sound_at(SFX_STEP_STONE, m->x, m->y, m->z, 255);
    bowls_over(m);
    /* From a stand it only shoves; it has to have some speed to hurt. */
    if (!m->b && m->time > 10) m->b = mob_touch(m, 9000, k->harm, 13000);
    if (m->wall && fx_near_hypot(vx, vz) > TB_CRASH){
      /* Over it goes. */
      m->vx = -vx / 4;
      m->vz = -vz / 4;
      m->vy = 3000;
      m->knock = 20;
      m->life -= 3;
      m->flash = 5;
      m->stop = 7;
      mob_state(m, m->life > 0 ? MS_OPEN : MS_DIES);
      for (int i = 0; i < 5; ++i) kicks_up(m, -60000 + i * 9000);
      sound_at(SFX_THORN_CRASH, m->x, m->y, m->z, 255);
      g_quake = fx_max(g_quake, mob_far(m) < 12 << FIX_SHIFT ? 44 : 10);
      break;
    }
    /* Past the player: it notices, some blocks later. */
    int ahead = fx_mul(pl.x - m->x, fx_cos(m->yaw)) + fx_mul(pl.z - m->z, fx_sin(m->yaw));
    m->d = ahead < 0 ? m->d + 1 : 0;
    if (m->time > TB_RUN || m->d > 48) mob_state(m, TB_SKID);
    break;
  }
  case TB_SKID:
    m->vx -= m->vx >> 4;
    m->vz -= m->vz >> 4;
    m->pose = POSE_THORNBACK_SCRAPE;
    if (m->time % 4 == 0) kicks_up(m, -50000);
    if (m->time > 55){
      m->waits = 0;
      mob_state(m, MS_HUNT);
    }
    break;
  case MS_OPEN:
  case MS_REEL:
    m->pose = (short)(POSE_THORNBACK_OVER + m->time / 6 % 3);
    mob_go(m, m->yaw, 0);
    if (m->time % 24 == 3) sound_at(SFX_DIG_WOOD, m->x, m->y, m->z, 150);
    if (m->state == MS_OPEN && m->time > TB_OVER){
      m->vy = 3000;
      m->knock = 0;
      mob_state(m, MS_HUNT);
      sound_at(SFX_LAND, m->x, m->y, m->z, 255);
    }
    break;
  }
  mob_move(m);
  if (m->state != MS_BLOW) mob_beside(m);
}

int thornback_hit(struct Mob* m, int harm, int yaw, int how){
  if (m->state == MS_OPEN || m->state == MS_REEL || how == HOW_BLAST) return harm;
  /* Does the blow come from before it? */
  int off = ((yaw + 2048 - m->yaw + 2048) & ANGLE_MASK) - 2048;
  int front = fx_abs(off) < TB_FRONT;
  if (how == HOW_HAMMER && m->c < TB_CRACKS){
    m->c += 1;
    sound_at(SFX_BREAK_OLD_STONE, m->x, m->y, m->z, 255);
    if (m->c == TB_CRACKS){
      spark_burst(m->x, m->y + 60000, m->z, 0x5AF, 34, 8000, 7);
      sound_at(SFX_BREAK_CRYSTAL, m->x, m->y, m->z, 255);
      g_quake = fx_max(g_quake, 24);
    }
    return harm / 2;
  }
  if (m->c >= TB_CRACKS) return harm;
  return front ? -1 : fx_max(harm / 3, 1);
}

/* ---- gnawers ----
 *
 * A thief. One hears it scratch before one sees it: it comes through the ground, a trail of
 * crumbs over it, breaks out beside one, bites, and has something out of the pack. Then it runs,
 * for some seconds, and digs itself in again. Whoever catches it has everything back, and what
 * it has stolen from others. It leaves alone what people have built. */

#define GN_DIGS MS_OWN               /* under the ground, on its way */
#define GN_FLEES 9
#define GN_IN 10                     /* it digs itself in */
#define GN_PACE 3300                 /* 3 blocks a second through the ground */
#define GN_NEAR 150000               /* 2.3 blocks: here it comes out */
#define GN_BITE 13
#define GN_RUNS 420                  /* ticks before it looks for a place to dig */
#define GN_SAFE (9 << FIX_SHIFT)
#define GN_DIG_TIME 75
#define GN_GIVES_UP 260              /* ticks for which it finds no soft ground near the player */

/* The ground over it: the first air above, near the player's own height. -1: there is none. */
static int crust(int x, int z, int near){
  for (int y = near + 3; y > near - 7 && y > 2; --y)
    if ((g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID) && !(g_blocks[world_get(x, y, z)].flags & BF_SOLID)) return y;
  return -1;
}

/* Would it dig there? Not through what is hard, nor through what somebody has built, unless it
 * is only earth. */
static int soft_there(int x, int y, int z){
  int type = world_get(x, y, z);
  return (g_blocks[type].flags & BF_SOLID) && y > 2 && g_blocks[type].spare[1] <= 1 && (g_blocks[type].dig == DIG_SOFT || !keep_made(win_x + x, y, win_z + z));
}

/* It takes something out of the pack: what there is many of. */
static void steals(struct Mob* m){
  int from = mob_random(PACK);
  if (sb.mode == SB_CREATIVE) return;
  for (int i = 0; i < PACK; ++i){
    struct Stack* s = &sb.pack[(from + i) % PACK];
    if (!s->count || item_info(s->item)->stack < 20) continue;
    int n = fx_min(s->count, 4 + mob_random(12));
    m->a = s->item;
    m->b = n;
    s->count -= n;
    if (!s->count) s->item = 0;
    sand_hud_got(m->a, -n);
    audio_effect(SFX_GNAW_LAUGH, 220);
    return;
  }
}

void gnawer_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_GNAWER];
  int aim = mob_angle(m, pl.x, pl.z);
  int far = mob_far(m);
  int after = m->state == GN_FLEES || m->state == GN_IN ? 1 : mob_minds(m);
  int x = m->x >> FIX_SHIFT;
  int z = m->z >> FIX_SHIFT;
  m->model = MODEL_GNAWER;
  switch (m->state){
  case MS_ROAM:
    if (m->time < 2){
      m->a = 0;
      m->b = 0;
    }
    /* It does not stay above. */
    mob_state(m, m->a ? GN_FLEES : GN_IN);
    break;
  case GN_DIGS: {
    m->model = -1;
    m->yaw = aim;
    m->x += fx_mul(fx_cos(aim), GN_PACE);
    m->z += fx_mul(fx_sin(aim), GN_PACE);
    int y = crust(x, z, pl.y >> FIX_SHIFT);
    if (y > 0) m->y = (y - 1) << FIX_SHIFT;
    if (y > 0 && m->time % 7 == 0) dust(x, y, z, world_get(x, y - 1, z), 2);
    if (m->time % 58 == 1) sound_at(far > 7 << FIX_SHIFT ? SFX_GNAWER_FAR : SFX_GNAWER_NEAR, m->x, pl.y, m->z, 255);
    if (pl.lost || far > 40 << FIX_SHIFT || m->time > 2400){
      mob_free(m);
      return;
    }
    if (far > GN_NEAR || m->time < 90) return;
    if (y < 0 || !soft_there(x, y - 1, z) || !mob_may(m)){
      /* Not here: once round the player, and if there is no soft place at all it goes. */
      if (++m->round > GN_GIVES_UP){
        sound_at(SFX_GNAWER_FAR, m->x, pl.y, m->z, 200);
        mob_free(m);
        return;
      }
      m->x += fx_mul(fx_cos(aim + 1024), GN_PACE * 2) - fx_mul(fx_cos(aim), GN_PACE);
      m->z += fx_mul(fx_sin(aim + 1024), GN_PACE * 2) - fx_mul(fx_sin(aim), GN_PACE);
      return;
    }
    m->round = 0;
    mob_sign(m);
    sound_at(SFX_GNAWER_NEAR, m->x, m->y, m->z, 255);
    return;
  }
  case MS_SIGN: {
    /* The ground heaves where it is going to come out. */
    m->model = -1;
    int type = world_get(x, m->y >> FIX_SHIFT, z);
    if (m->time % 3 == 0 && type != BLOCK_AIR) dust(x, (m->y >> FIX_SHIFT) + 1, z, type, 3);
    if (m->time < m->sign) return;
    int y = m->y >> FIX_SHIFT;
    if (soft_there(x, y, z)) set_block(x, y, z, BLOCK_AIR);
    dust(x, y + 1, z, type, 16);
    sound_at(SFX_GNAWER_BREAK, m->x, m->y, m->z, 210);
    m->x = (x << FIX_SHIFT) + FIX_HALF;
    m->z = (z << FIX_SHIFT) + FIX_HALF;
    m->y += FIX_ONE;
    m->yaw = aim;
    m->vx = fx_mul(fx_cos(aim), 9500);
    m->vz = fx_mul(fx_sin(aim), 9500);
    m->vy = 2600;
    m->ground = 0;
    m->c = 0;
    mob_state(m, MS_BLOW);
    break;
  }
  case MS_BLOW:
    m->pose = (short)(POSE_GNAWER_BITE + fx_min(m->time / 5, 2));
    if (!m->c){
      m->c = mob_touch(m, 12000, k->harm, 3600);
      if (m->c == 1) steals(m);
    }
    if (m->time > GN_BITE && m->ground) mob_state(m, m->c == 1 ? GN_FLEES : MS_OPEN);
    break;
  case GN_FLEES:
    /* Away, in a crooked line. */
    mob_turn(m, aim + 2048 + (fx_sin((m->time * 34) & ANGLE_MASK) >> 7), 80);
    if (m->wall) m->round = 30;
    if (m->round > 0){
      m->round -= 1;
      mob_turn(m, m->yaw + 900, 90);
    }
    mob_go(m, m->yaw, k->speed);
    m->pose = (short)(POSE_GNAWER_CRAWL + g_ticks / 3 % 6);
    if (g_ticks % 70 == 0) sound_at(SFX_GNAW_LAUGH, m->x, m->y, m->z, 200);
    if ((m->time > GN_RUNS || far > 18 << FIX_SHIFT) && far > GN_SAFE && m->ground && soft_there(x, (m->y >> FIX_SHIFT) - 1, z)) mob_state(m, GN_IN);
    break;
  case GN_IN:
    mob_go(m, m->yaw, 0);
    m->pose = (short)(POSE_GNAWER_DIG + m->time / 5 % 4);
    if (m->time % 6 == 0) kicks_up(m, 0);
    if (m->time % 30 == 1) sound_at(SFX_GNAWER_NEAR, m->x, m->y, m->z, 200);
    if (m->time < GN_DIG_TIME) break;
    if (m->a){
      mob_puff(m, 0x456, 14);                                          /* gone, with what it has */
      mob_free(m);
      return;
    }
    mob_state(m, GN_DIGS);
    return;
  case MS_HUNT:
    mob_state(m, GN_IN);
    break;
  case MS_OPEN:
  case MS_REEL:
    m->pose = (short)(POSE_GNAWER_CURL + (m->time / 14 & 1));
    mob_go(m, m->yaw, 0);
    if (m->state == MS_OPEN && m->time > 60) mob_state(m, GN_IN);
    break;
  }
  if (!after && m->state == MS_HUNT) mob_state(m, GN_IN);
  mob_move(m);
  if (m->state != MS_BLOW) mob_beside(m);
}

void gnawer_below(struct Mob* m){
  m->model = -1;
  mob_state(m, GN_DIGS);
}

int gnawer_hit(struct Mob* m, int harm){
  /* Under the ground nobody hits it. */
  if (m->model < 0) return -2;
  if (m->state != MS_REEL) mob_state(m, m->a ? GN_FLEES : MS_OPEN);
  return harm;
}

/* What it carries hangs out of its mouth. */
void gnawer_draw(struct Frame* f, struct Mob* m){
  if (!m->a || m->model < 0) return;
  mob_spot(f, m->x + fx_mul(fx_cos(m->yaw), 60000), m->y + 34000, m->z + fx_mul(fx_sin(m->yaw), 60000), 9, m->a, 8);
  f->spot[f->spots - 1].over = SPOT_THING;
}
