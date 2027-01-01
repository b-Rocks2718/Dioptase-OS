/* Those of the Hollow (s_mob.h): cinderhounds, slaggers, the wisp-mother and her wisps, the choir,
 * hooksails, echoes.
 *
 * They are stronger than anything above, and each carries its own light: what glows on them
 * says what they are about to do and where they can be hurt. */
#include "s_mob.h"

/* She lights the place she is in. The light is one of the world's and follows her in steps. */
static struct Where mother_light;    /* y 0: there is none */
static int light_since;

/* A ring of small lights on the ground, or at a height. */
static void ring_lights(struct Frame* f, int x, int y, int z, int r, int colour, int size, int glow){
  int n = fx_clamp(r / 11000, 12, 44);
  for (int i = 0; i < n; ++i){
    int a = (i * ANGLE_COUNT / n + g_ticks * 5) & ANGLE_MASK;
    mob_spot(f, x + fx_mul(fx_cos(a), r), y, z + fx_mul(fx_sin(a), r), size, colour, glow);
  }
}

/* A blow that everybody feels who is there: 1 it hurt, 2 they dodged. */
static int strikes(struct Mob* m, int harm, int push){
  if (pl.lost || !mob_reaches(m, 60000)) return 0;
  if (fight_dodges()){
    fight_slipped();
    return 2;
  }
  if (!sand_hurt(harm, m->x, m->z, push)) return 0;
  g_quake = fx_max(g_quake, 8 + harm * 3);
  return 1;
}

/* Does a ring that runs over the ground meet the player's feet? Whoever is in the air is over it,
 * however low the one hangs from whom it comes. */
static int underfoot(struct Mob* m){ return pl.ground && fx_abs(pl.y - m->y) < 150000; }

/* ---- cinderhounds ----
 *
 * Three of them. One dances before one's eyes and barks; the other two go round to the sides, and
 * from there they leap, one after the other. Water is the end of them: whichever gets wet stands
 * there as ash, and the next blow breaks it. */

#define HO_ASH MS_OWN
#define HO_RING 310000               /* 4.7 blocks */
#define HO_FROM 400000
#define HO_LEAP 19                   /* ticks */
#define HO_FAST 15500
#define HO_OPEN 46
#define HO_ASH_TIME 360

/* The first of those that hunt is the one that dances. */
static int leads(struct Mob* m, int* how_many){
  int first = -1;
  int n = 0;
  for (int i = 0; i < MOBS; ++i) if (mobs[i].kind == m->kind && mobs[i].hunts && mobs[i].state != MS_DIES && mobs[i].state != HO_ASH){
    if (first < 0) first = i;
    n += 1;
  }
  *how_many = n;
  return first == m->me;
}

void hound_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_CINDERHOUND];
  int after = mob_minds(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int far = mob_far(m);
  int n;
  m->bright = 0;
  int wet = g_blocks[world_get(m->x >> FIX_SHIFT, (m->y + 16000) >> FIX_SHIFT, m->z >> FIX_SHIFT)].flags & BF_LIQUID;
  if (m->state != HO_ASH && ((wet && world_get(m->x >> FIX_SHIFT, (m->y + 16000) >> FIX_SHIFT, m->z >> FIX_SHIFT) != BLOCK_LAVA) || m->slow > 0)){
    mob_state(m, HO_ASH);
    sound_at(SFX_EMBER_HISS, m->x, m->y, m->z, 255);
    spark_burst(m->x, m->y + 40000, m->z, 0xDDD, 30, 3600, 0);
    m->waits = 0;
  }
  switch (m->state){
  case HO_ASH:
    m->vx = 0;
    m->vz = 0;
    m->pose = POSE_CINDERHOUND_ASH;
    if (m->time > HO_ASH_TIME && !wet && !m->slow) mob_state(m, MS_HUNT);
    break;
  case MS_ROAM:
    if (after) mob_state(m, MS_HUNT);
    mob_roam(m, 2800);
    m->pose = (short)(fx_abs(m->vx) + fx_abs(m->vz) > 500 ? POSE_CINDERHOUND_RUN + g_ticks / 6 % 4 : POSE_CINDERHOUND_STAND);
    break;
  case MS_HUNT: {
    if (!after){
      mob_state(m, MS_ROAM);
      break;
    }
    int first = leads(m, &n);
    int want_x;
    int want_z;
    if (first && n > 1){
      /* Before one's eyes, now to this side and now to that. */
      int a = (pl.yaw >> 4) + (fx_sin((g_ticks * 26) & ANGLE_MASK) >> 7);
      want_x = pl.x + fx_mul(fx_cos(a & ANGLE_MASK), HO_RING);
      want_z = pl.z + fx_mul(fx_sin(a & ANGLE_MASK), HO_RING);
      if (g_ticks % 80 == 0) sound_at(SFX_HOUND_BARK, m->x, m->y, m->z, 230);
    } else {
      int a = (pl.yaw >> 4) + (m->me & 1 ? 1050 : -1050);
      if (n < 2) a = aim + 2048 + (fx_sin((g_ticks * 14) & ANGLE_MASK) >> 7);
      want_x = pl.x + fx_mul(fx_cos(a & ANGLE_MASK), HO_RING);
      want_z = pl.z + fx_mul(fx_sin(a & ANGLE_MASK), HO_RING);
    }
    int left = fx_near_hypot(want_x - m->x, want_z - m->z);
    if (far > 9 << FIX_SHIFT || !m->sees) mob_toward(m, k->speed);
    else if (left > 50000){
      mob_turn(m, mob_angle(m, want_x, want_z), k->turn);
      mob_go(m, m->yaw, left > 160000 ? k->speed : 4200);
    } else {
      mob_go(m, m->yaw, 0);
      mob_turn(m, aim, k->turn);
    }
    int moves = fx_abs(m->vx) + fx_abs(m->vz) > 900;
    m->pose = (short)(moves ? POSE_CINDERHOUND_RUN + g_ticks / 4 % 4 : POSE_CINDERHOUND_STAND + (first && g_ticks % 80 < 16));
    /* The dancer seldom leaps itself. */
    if (m->time > (first && n > 1 ? 190 : 44) && far < HO_FROM && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_HOUND_SIGN, m->x, m->y, m->z, 255);
    }
    break;
  }
  case MS_SIGN:
    mob_go(m, m->yaw, 0);
    if (m->time < m->sign - 7) mob_turn(m, aim, 170);
    m->pose = (short)(POSE_CINDERHOUND_CROUCH + (m->time > 9));
    if (m->time % 3 == 0) spark(m->x, m->y + 50000, m->z, 0, 900, 0, 0x4AF, 22, 5);
    if (m->time < m->sign) break;
    m->vx = fx_mul(fx_cos(m->yaw), HO_FAST);
    m->vz = fx_mul(fx_sin(m->yaw), HO_FAST);
    m->vy = 240 * HO_LEAP / 2;
    m->ground = 0;
    m->b = 0;
    mob_state(m, MS_BLOW);
    sound_at(SFX_HOUND_BITE, m->x, m->y, m->z, 255);
    break;
  case MS_BLOW:
    m->pose = POSE_CINDERHOUND_LEAP;
    m->knock = 2;
    if (m->time & 1) spark(m->x, m->y + 40000, m->z, 0, 400, 0, 0x5BF, 20, 4);
    if (!m->b && m->time > 3) m->b = mob_touch(m, 12000, k->harm, 6000);
    if (m->ground && m->time > 5){
      m->waits = 0;
      mob_state(m, MS_OPEN);
    }
    break;
  case MS_OPEN:
  case MS_REEL:
    m->vx -= m->vx >> 3;
    m->vz -= m->vz >> 3;
    m->pose = POSE_CINDERHOUND_CROUCH;
    if (m->state == MS_OPEN && m->time > HO_OPEN) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  if (m->state != MS_BLOW) mob_beside(m);
}

int hound_hit(struct Mob* m, int harm, int how){
  if (m->state == HO_ASH){
    sound_at(SFX_BREAK_OLD_STONE, m->x, m->y, m->z, 255);
    spark_burst(m->x, m->y + 40000, m->z, 0xAAA, 40, 6000, 0);
    return m->life;
  }
  return how == HOW_FIRE ? -1 : harm;
}

/* ---- slaggers ----
 *
 * A furnace that walks. Its plates ring under any blade. It throws ladles of slag, which go on
 * burning where they fall, and stamps when one comes near; after either it has to draw breath,
 * the door in its belly goes up, and there is its core, white. */

#define SL_STAMPS MS_OWN             /* the sign for the foot */
#define SL_FROM (13 << FIX_SHIFT)
#define SL_CLOSE 215000              /* 3.3 blocks: here it stamps */
#define SL_WIDE 250000               /* and so far that is felt: 3.8 */
#define SL_STAMP_TIME 48
#define SL_OPEN 80
#define SL_POOLS 14
#define SL_BURNS 210                 /* ticks a pool of slag burns */
#define SL_POOL_WIDE 62000

struct Pool {
  int x;
  int y;
  int z;
  int left;
};
static struct Pool pools[SL_POOLS];

void slag_lands(int x, int y, int z){
  int at = 0;
  for (int i = 0; i < SL_POOLS; ++i) if (pools[i].left < pools[at].left) at = i;
  int by = y >> FIX_SHIFT;
  int k = 0;
  while (k < 4 && !(g_blocks[world_get(x >> FIX_SHIFT, by - 1, z >> FIX_SHIFT)].flags & BF_SOLID)){
    by -= 1;
    k += 1;
  }
  pools[at].x = x;
  pools[at].y = by << FIX_SHIFT;
  pools[at].z = z;
  pools[at].left = SL_BURNS;
  spark_burst(x, (by << FIX_SHIFT) + 12000, z, 0x4AF, 14, 4600, 6);
  sound_at(SFX_EMBER_HISS, x, y, z, 230);
}

void deep_shift(int dx, int dz){
  for (int i = 0; i < SL_POOLS; ++i){
    pools[i].x -= dx;
    pools[i].z -= dz;
  }
}

void deep_clear(void){
  for (int i = 0; i < SL_POOLS; ++i) pools[i].left = 0;
  mother_light.y = 0;
}

static void pools_tick(void){
  for (int i = 0; i < SL_POOLS; ++i){
    struct Pool* p = &pools[i];
    if (!p->left) continue;
    p->left -= 1;
    if (p->left % 5 == 0){
      int at[3];
      mob_about(p->x, p->y + 6000, p->z, SL_POOL_WIDE * 2 / 3, 1, at);
      spark(at[0], at[1], at[2], 0, 700, 0, p->left & 8 ? 0x39F : 0x5CF, 24, 5);
    }
    if (p->left > 12 && !pl.lost && !power(HEART_RED) && fx_near_hypot(pl.x - p->x, pl.z - p->z) < SL_POOL_WIDE && fx_abs(pl.y - p->y) < 24000) sand_hurt(3, p->x, p->z, 0);
  }
}

void slagger_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_SLAGGER];
  int after = mob_minds(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int far = mob_far(m);
  int moves = fx_abs(m->vx) + fx_abs(m->vz) > 500;
  m->bright = (short)(m->state == MS_OPEN || m->state == MS_REEL ? 120 : 0);
  switch (m->state){
  case MS_ROAM:
    if (after) mob_state(m, MS_HUNT);
    mob_roam(m, 1300);
    m->pose = (short)(POSE_SLAGGER_WALK + (moves ? g_ticks / 14 % 4 : 0));
    break;
  case MS_HUNT:
    if (!after){
      mob_state(m, MS_ROAM);
      break;
    }
    if (far > 6 << FIX_SHIFT || !m->sees) mob_toward(m, k->speed);
    else {
      mob_turn(m, aim, k->turn);
      mob_go(m, m->yaw, far > SL_CLOSE ? k->speed : 0);
    }
    m->pose = (short)(POSE_SLAGGER_WALK + (moves ? g_ticks / 11 % 4 : 0));
    if (moves && g_ticks % 22 == 0){
      sound_at(SFX_STEP_METAL, m->x, m->y, m->z, 255);
      if (far < 7 << FIX_SHIFT) g_quake = fx_max(g_quake, 6);
    }
    if (m->time < 34) break;
    if (far < SL_CLOSE && mob_may(m)){
      m->sign = SL_STAMP_TIME;
      m->waits = 0;
      mob_state(m, SL_STAMPS);
      sound_at(SFX_SLAG_LIFTS, m->x, m->y, m->z, 255);
    } else if (far >= SL_CLOSE && far < SL_FROM && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_SLAG_LADLE, m->x, m->y, m->z, 255);
    }
    break;
  case MS_SIGN:
    mob_go(m, m->yaw, 0);
    mob_turn(m, aim, 40);
    m->pose = (short)(POSE_SLAGGER_LADLE + (m->time > 16));
    if (m->time < m->sign) break;
    {
      /* One where they are, the others to both sides of it: to the side is not far enough, but towards it
       * is. */
      int many = m->life * 2 < k->life ? 5 : 3;
      int x = m->x + fx_cos(m->yaw) / 2;
      int y = m->y + 160000;
      int z = m->z + fx_sin(m->yaw) / 2;
      for (int i = 0; i < many; ++i){
        int side = (i + 1) / 2 * (i & 1 ? 1 : -1) * 105000;
        int v[3];
        shot_aim(x, y, z, pl.x - fx_mul(fx_sin(aim), side), pl.y + 6000, pl.z + fx_mul(fx_cos(aim), side), 34 + (far >> FIX_SHIFT) * 2, v);
        shot_new(SHOT_SLAG, x, y, z, v[0], v[1], v[2], k->harm - 2, 0, 0);
      }
    }
    sound_at(SFX_SLAG_THROWS, m->x, m->y, m->z, 255);
    m->waits = 0;
    mob_state(m, MS_OPEN);
    break;
  case SL_STAMPS:
    mob_go(m, m->yaw, 0);
    m->pose = POSE_SLAGGER_STAMP;
    if (m->time < m->sign) break;
    sound_at(SFX_THORN_CRASH, m->x, m->y, m->z, 255);
    sound_at(SFX_STEAM, m->x, m->y, m->z, 255);
    g_quake = fx_max(g_quake, far < 9 << FIX_SHIFT ? 40 : 6);
    for (int i = 0; i < 24; ++i){
      int a = i * 170 & ANGLE_MASK;
      spark(m->x + fx_mul(fx_cos(a), 60000), m->y + 8000, m->z + fx_mul(fx_sin(a), 60000), fx_cos(a) >> 3, 600, fx_sin(a) >> 3, i & 1 ? 0x4AF : 0x8CF, 26, 5);
    }
    if (far < SL_WIDE && pl.y < m->y + 90000) strikes(m, k->harm, 11000);
    m->waits = 0;
    mob_state(m, MS_BLOW);
    break;
  case MS_BLOW:
    m->pose = POSE_SLAGGER_STAMP + 1;
    if (m->time > 14) mob_state(m, MS_OPEN);
    break;
  case MS_OPEN:
  case MS_REEL:
    mob_go(m, m->yaw, 0);
    mob_turn(m, aim, 16);                                              /* it can not hide it */
    m->pose = (short)(m->state == MS_REEL ? POSE_SLAGGER_SLUMP + (m->time / 9 & 1) : POSE_SLAGGER_OPEN + (m->time < 8 ? 0 : 1 + (m->time / 7 & 1)));
    if (m->time % 24 == 8) sound_at(SFX_GNAWER_FAR, m->x, m->y, m->z, 180);
    if (m->state == MS_OPEN && m->time > SL_OPEN) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  mob_beside(m);
}

int slagger_hit(struct Mob* m, int harm, int how){
  if (m->state == MS_OPEN || m->state == MS_REEL) return harm;
  if (how == HOW_HAMMER) return fx_max(harm / 3, 1);
  return -1;
}

void slagger_draw(struct Frame* f, struct Mob* m){
  if (m->state != SL_STAMPS) return;
  int part = m->time * 256 / fx_max(m->sign, 1);
  ring_lights(f, m->x, m->y + 4000, m->z, SL_WIDE, 0x49F, 4, 2 + part * 5 / 256);
  ring_lights(f, m->x, m->y + 4000, m->z, fx_mul(SL_WIDE, part << 8), 0x8CF, 3, 4);
}

/* ---- the wisp-mother ----
 *
 * A bell of light with a skirt of threads, and around it five lights of hers. As long as one of
 * them is alive it heals her, and a blow at her does little. Now and then she sings, and sends some
 * of them after one, or tolls: a ring of light runs outwards over the ground. When the last of
 * them is out she goes dark and sinks down, and that is the time to strike, until she has borne
 * new ones. */

#define WM_TOLLS MS_OWN
#define WM_WISPS 5
#define WM_LOW 6000                  /* over the ground: her threads just touch it */
#define WM_RING 330000               /* she keeps about 5 blocks away */
#define WM_TOLL_TIME 50
#define WM_TOLL_PACE 9000
#define WM_TOLL_FAR 620000
#define WM_DARK 250                  /* ticks she lies there */
#define WI_ORBIT 175000
#define WM_SHINES 13                 /* blocks her light reaches */
#define WM_CARRIES 44                /* ticks for which it stays at one place at least */

/* Her light goes with her, or out. */
static void mother_lights(struct Mob* m, int on){
  int x = 0;
  int y = 0;
  int z = 0;
  int there = mother_light.y && where_at(&mother_light, &x, &y, &z);
  if (on){
    int at_x = m->x >> FIX_SHIFT;
    int at_y = (m->y + 110000) >> FIX_SHIFT;
    int at_z = m->z >> FIX_SHIFT;
    if (there && (g_ticks - light_since < WM_CARRIES || fx_abs(at_x - x) + fx_abs(at_y - y) + fx_abs(at_z - z) < 3)) return;
    if (world_get(at_x, at_y, at_z) != BLOCK_AIR) return;
    if (there) light_remove(x, y, z);
    light_add(at_x, at_y, at_z, WM_SHINES, HUE_ICE);
    where_is(&mother_light, at_x, at_y, at_z);
    light_since = g_ticks;
  } else if (mother_light.y){
    if (there) light_remove(x, y, z);
    mother_light.y = 0;
  }
}

static int wisps_of(struct Mob* m){
  int n = 0;
  for (int i = 0; i < MOBS; ++i) n += mobs[i].kind == MOB_WISP && mobs[i].d == m->me + 1 && mobs[i].state != MS_DIES;
  return n;
}

static void bears(struct Mob* m, int many){
  for (int i = 0; i < many; ++i){
    int at = mob_new(MOB_WISP, m->x, m->y + 110000, m->z);
    if (at < 0) return;
    mobs[at].d = m->me + 1;
    mobs[at].a = i * ANGLE_COUNT / many;
    mobs[at].hunts = m->hunts;
  }
  spark_burst(m->x, m->y + 110000, m->z, 0xFEB, 30, 5200, 7);
  sound_at(SFX_WISP_BORN, m->x, m->y, m->z, 255);
}

/* b: how far the ring is that she has tolled; c: 1 when she has borne her first ones. */
void mother_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_WISP_MOTHER];
  int after = mob_minds(m);
  int far = mob_far(m);
  int mine = wisps_of(m);
  if (!m->c){
    m->c = 1;
    m->b = 0;
    bears(m, WM_WISPS);
    mine = WM_WISPS;
  }
  m->bright = (short)(m->state == MS_OPEN || m->state == MS_REEL ? 40 : 200);
  if (mine && m->life < k->life && g_ticks % fx_max(110 / mine, 1) == 0){
    /* One sees who heals her. */
    m->life += 1;
    for (int i = 0; i < MOBS; ++i) if (mobs[i].kind == MOB_WISP && mobs[i].d == m->me + 1) spark_fly(mobs[i].x, mobs[i].y + 14000, mobs[i].z, m->x, m->y + 110000, m->z, 0xFEB, 26);
  }
  if (m->b){
    m->b += WM_TOLL_PACE;
    if (m->b > WM_TOLL_FAR) m->b = 0;
    else if (fx_abs(far - m->b) < 32000 && underfoot(m)) strikes(m, k->harm, 7000);
  }
  switch (m->state){
  case MS_ROAM:
    if (after) mob_state(m, MS_HUNT);
    mob_roam(m, 1100);
    mob_hover(m, WM_LOW, 6);
    m->pose = (short)(POSE_WISP_MOTHER_HOVER + g_ticks / 11 % 6);
    break;
  case MS_HUNT:
    if (!after && far > 20 << FIX_SHIFT){
      mob_state(m, MS_ROAM);
      break;
    }
    if (!mine){
      mob_state(m, MS_OPEN);
      sound_at(SFX_WISP_DIMS, m->x, m->y, m->z, 255);
      break;
    }
    if (!m->sees) mob_toward(m, k->speed);
    else mob_circle(m, WM_RING, k->speed);
    mob_hover(m, WM_LOW, 6);
    m->pose = (short)(POSE_WISP_MOTHER_HOVER + g_ticks / 9 % 6);
    if (m->time > 80 && far < 11 << FIX_SHIFT && mob_may(m)){
      m->sign = WM_TOLL_TIME;
      m->waits = 0;
      mob_state(m, WM_TOLLS);
      sound_at(SFX_WISP_TOLL, m->x, m->y, m->z, 255);
    }
    break;
  case WM_TOLLS:
    mob_go(m, m->yaw, 0);
    mob_hover(m, WM_LOW, 1);
    m->pose = (short)(POSE_WISP_MOTHER_SING + fx_min(m->time * 3 / m->sign, 2));
    if (m->time >= m->sign){
      m->b = 1;
      sound_at(SFX_BELL_3, m->x, m->y, m->z, 255);
      mob_state(m, MS_HUNT);
    }
    break;
  case MS_OPEN:
  case MS_REEL:
    mob_go(m, m->yaw, 0);
    m->vy = -900;
    m->pose = (short)(POSE_WISP_MOTHER_DIM + (m->time / 26 & 1));
    if (mine && m->state == MS_REEL && m->time < m->sign) break;
    if (m->time < WM_DARK) break;
    bears(m, m->life * 5 < k->life * 2 ? 3 : 4);
    mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  mob_beside(m);
  /* Motes come off the rim of the bell and sink. */
  if (m->bright > 100 && g_ticks % 5 == 0){
    int a = mob_random(ANGLE_COUNT);
    int up = 100000 + mob_random(30000);
    spark(m->x + fx_mul(fx_cos(a), 62000), m->y + up, m->z + fx_mul(fx_sin(a), 62000), 0, -260, 0, g_ticks & 8 ? 0xFDA : 0xF9D, 70, 2);
  }
}

int mother_hit(struct Mob* m, int harm){
  if (m->state == MS_OPEN || (m->state == MS_REEL && !wisps_of(m))) return harm;
  /* Her children take it from her. */
  for (int i = 0; i < MOBS; ++i) if (mobs[i].kind == MOB_WISP && mobs[i].d == m->me + 1) mobs[i].bright = 255;
  return fx_max(harm / 5, 1);
}

void mother_draw(struct Frame* f, struct Mob* m){
  if (m->state == WM_TOLLS) ring_lights(f, m->x, m->y + 5000, m->z, 70000 + m->time * 900, 0xFCA, 4, 3);
  if (!m->b) return;
  ring_lights(f, m->x, m->y + 5000, m->z, m->b, 0xFEB, 6, 7);
  ring_lights(f, m->x, m->y + 14000, m->z, fx_max(m->b - 16000, 0), 0xE9C, 5, 5);
}

/* The light a wisp has about it: it grows before it flies. */
void wisp_draw(struct Frame* f, struct Mob* m){
  int more = m->state == MS_SIGN ? m->time * 6 / fx_max(m->sign, 1) : m->state == MS_BLOW ? 4 : 0;
  mob_spot(f, m->x, m->y + 28000, m->z, 5 + more, 0xFEB, 6 + more);
}

/* A wisp goes round her; when its turn comes it stands still, brightens, and flies at one, not
 * fast. One blow puts it out. */
void wisp_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_WISP];
  struct Mob* mother = m->d > 0 && mobs[m->d - 1].kind == MOB_WISP_MOTHER ? &mobs[m->d - 1] : NULL;
  int after = mob_minds(m);
  if (mother && mother->hunts) m->hunts = 1;
  m->bright = (short)fx_max(m->bright - 3, 225);
  m->pose = (short)(POSE_WISP_FLOAT + g_ticks / 6 % 4);
  switch (m->state){
  case MS_ROAM:
  case MS_HUNT: {
    int x = pl.x;
    int y = pl.y + 90000;
    int z = pl.z;
    if (mother){
      m->a = (m->a + 21) & ANGLE_MASK;
      x = mother->x + fx_mul(fx_cos(m->a), WI_ORBIT);
      y = mother->y + 96000 + (fx_sin((m->a * 3) & ANGLE_MASK) >> 2);
      z = mother->z + fx_mul(fx_sin(m->a), WI_ORBIT);
    } else if (!after || mob_far(m) < 3 << FIX_SHIFT){
      x = m->x + fx_cos((g_ticks * 9 + m->a) & ANGLE_MASK);
      z = m->z + fx_sin((g_ticks * 9 + m->a) & ANGLE_MASK);
      y = m->y;
    }
    m->vx += (fx_clamp((x - m->x) >> 3, -7000, 7000) - m->vx) >> 2;
    m->vy += (fx_clamp((y - m->y) >> 3, -5000, 5000) - m->vy) >> 2;
    m->vz += (fx_clamp((z - m->z) >> 3, -7000, 7000) - m->vz) >> 2;
    m->yaw = (m->a + 1024) & ANGLE_MASK;
    if (m->time > 90 + (m->me * 37 & 127) && m->hunts && mob_far(m) < 9 << FIX_SHIFT && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_WISP_SIGN, m->x, m->y, m->z, 230);
    }
    break;
  }
  case MS_SIGN:
    m->vx -= m->vx >> 2;
    m->vy -= m->vy >> 2;
    m->vz -= m->vz >> 2;
    m->yaw = mob_angle(m, pl.x, pl.z);
    m->bright = 255;
    if (m->time % 3 == 0) spark_trace(m->x, m->y + 14000, m->z, 0xFEB, 12);
    if (m->time >= m->sign){
      m->b = 0;
      mob_state(m, MS_BLOW);
    }
    break;
  case MS_BLOW: {
    /* It follows, but it turns slowly. */
    int dx = pl.x - m->x;
    int dy = pl.y + 60000 - m->y;
    int dz = pl.z - m->z;
    int all = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 256);
    m->vx += (fx_mul(fx_div(dx, all), 9600) - m->vx) >> 4;
    m->vy += (fx_mul(fx_div(dy, all), 9600) - m->vy) >> 4;
    m->vz += (fx_mul(fx_div(dz, all), 9600) - m->vz) >> 4;
    m->yaw = fx_atan2(m->vz, m->vx) & ANGLE_MASK;
    m->pose = (short)(POSE_WISP_DART + (m->time / 4 & 1));
    if (m->time % 3 == 0) spark(m->x, m->y + 14000, m->z, 0, 0, 0, 0xD8B, 20, 3);
    if (!m->b) m->b = mob_touch(m, 10000, k->harm, 3600);
    if (m->b || m->time > 90 || m->wall){
      m->waits = 0;
      mob_state(m, MS_HUNT);
    }
    break;
  }
  case MS_OPEN:
  case MS_REEL:
    m->vx -= m->vx >> 3;
    m->vz -= m->vz >> 3;
    m->vy = -300;
    if (m->time > 60) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
}

/* ---- the choir ----
 *
 * Masks without anybody behind them. They stand round one and sing in turns: one of them begins to
 * shine, and that one leads. From it a ring of sound runs outwards, on the ground (blue, a low
 * note: jump) or as high as one's head (gold, a high note: duck, with the key for treading
 * softly). Only the one that shines can be broken, and only as long as it does. */

#define CH_RING 370000               /* 5.6 blocks */
#define CH_REST 34                   /* ticks between two verses */
#define CH_SIGN 50
#define CH_PACE 8600
#define CH_FAR 860000
#define CH_SHINES 96                 /* ticks it still shines when the ring has left it */

static int verse;                    /* which one this is */
static int verse_time;
static int verse_tick;               /* the last tick it was counted */
static int verse_ring;               /* how far the ring has come, 0: none */
static int verse_high;
static int verse_twice;
static int verse_lead = -1;          /* whose it is */

int choir_ring(int* high){
  *high = verse_high;
  return verse_ring;
}

/* The one that leads this verse, and how many there are. */
static struct Mob* choir_lead(int* n){
  struct Mob* all[8];
  *n = 0;
  for (int i = 0; i < MOBS && *n < 8; ++i) if (mobs[i].kind == MOB_CHOIR && mobs[i].state != MS_DIES && mobs[i].hunts) all[(*n)++] = &mobs[i];
  return *n ? all[verse % *n] : NULL;
}

/* The verse goes on, once a tick for all of them. */
static void sing(struct Mob* lead, int n){
  if (verse_tick == g_ticks) return;
  /* Another one leads, because the last has fallen: its ring goes with it. */
  if (g_ticks - verse_tick > 60 || g_ticks < verse_tick || lead->me != verse_lead){
    verse_lead = lead->me;
    verse_time = 0;
    verse_ring = 0;
  }
  verse_tick = g_ticks;
  /* The leader holds still while it is hit, and the verse with it. */
  if (lead->stop) return;
  verse_time += 1;
  int rest = CH_REST - (3 - fx_min(n, 3)) * 8;
  if (verse_time == rest){
    verse_high = mob_random(2);
    verse_twice = n == 1;
    sound_at(verse_high ? SFX_CHOIR_HIGH : SFX_CHOIR_LOW, lead->x, lead->y, lead->z, 255);
  }
  if (verse_time == rest + CH_SIGN) verse_ring = 1;
  if (!verse_ring) return;
  verse_ring += CH_PACE;
  int far = mob_far(lead);
  if (!pl.lost && fx_abs(far - verse_ring) < 30000){
    int feet = pl.y - lead->y;
    int ducks = pl.soft > 6;
    if (verse_high ? !ducks && feet < 60000 && feet > -90000 : underfoot(lead)) strikes(lead, mob_kinds[MOB_CHOIR].harm, 5600);
  }
  if (verse_ring > CH_FAR) verse_ring = 0;
  /* The last of them sings two rings, one after the other. */
  if (verse_twice && verse_time == rest + CH_SIGN + 44){
    verse_twice = 0;
    verse_high ^= 1;
    verse_time = rest;
    verse_ring = 0;
    sound_at(verse_high ? SFX_CHOIR_HIGH : SFX_CHOIR_LOW, lead->x, lead->y, lead->z, 255);
  }
}

void choir_turn(struct Mob* m){
  int after = mob_minds(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int n;
  m->bright = 0;
  mob_hover(m, 9000, 4);
  if (m->state == MS_ROAM){
    m->pose = POSE_CHOIR_MUTE;
    if (after) mob_state(m, MS_HUNT);
    mob_roam(m, 900);
    mob_move(m);
    return;
  }
  if (!after){
    mob_state(m, MS_ROAM);
    return;
  }
  struct Mob* lead = choir_lead(&n);
  if (!lead) return;
  sing(lead, n);
  int rest = CH_REST - (3 - fx_min(n, 3)) * 8;
  if (m->state == MS_REEL){
    m->pose = POSE_CHOIR_FALLS;
    mob_go(m, m->yaw, 0);
  } else {
    /* Each has its place in the round. */
    int place = 0;
    for (int i = 0; i < m->me; ++i) place += mobs[i].kind == MOB_CHOIR && mobs[i].hunts;
    int a = (place * ANGLE_COUNT / fx_max(n, 1) + verse * 330 + 400) & ANGLE_MASK;
    int x = pl.x + fx_mul(fx_cos(a), CH_RING);
    int z = pl.z + fx_mul(fx_sin(a), CH_RING);
    int shines = m == lead && verse_time >= rest;
    if (!shines && fx_near_hypot(x - m->x, z - m->z) > 40000) mob_go(m, mob_angle(m, x, z), 5200);
    else mob_go(m, m->yaw, 0);
    mob_turn(m, aim, 60);
    if (shines){
      if (m->state != MS_OPEN) mob_state(m, MS_OPEN);
      m->bright = 235;
      m->pose = (short)(POSE_CHOIR_LEADS + (verse_ring ? 2 : fx_min((verse_time - rest) * 3 / CH_SIGN, 2)));
    } else {
      if (m->state == MS_OPEN) mob_state(m, MS_HUNT);
      m->pose = (short)(verse_time >= rest ? POSE_CHOIR_SINGS + (g_ticks / 12 & 1) : POSE_CHOIR_MUTE);
    }
  }
  if (m == lead && verse_time > rest + CH_SIGN + CH_SHINES){
    /* The next one has it. */
    verse += 1;
    verse_time = 0;
    verse_ring = 0;
  }
  mob_move(m);
  mob_beside(m);
}

int choir_hit(struct Mob* m, int harm){ return m->state == MS_OPEN || m->state == MS_REEL ? harm : -1; }

/* The ring is drawn once, by the one it comes from. */
void choir_draw(struct Frame* f, struct Mob* m){
  int n;
  if (m->state != MS_OPEN || choir_lead(&n) != m) return;
  int y = m->y + (verse_high ? 100000 : 4000);
  int colour = verse_high ? 0x5DF : 0xFB5;
  if (!verse_ring){
    ring_lights(f, m->x, y, m->z, 60000 + (g_ticks * 1400 & 32767), colour, 4, 4);
    return;
  }
  ring_lights(f, m->x, y, m->z, verse_ring, colour, 7, 7);
  ring_lights(f, m->x, y - 9000, m->z, verse_ring, colour, 5, 5);
}

/* ---- hooksails ----
 *
 * It hangs from the roof, folded, and is taken for something that grows there. When one is under
 * it, it creaks and trembles, and drops: a sail with a hook at each corner that sweeps over the
 * ground. Struck as it comes it falls. But while it glides one can also take hold of a hook (E), and
 * then it goes where one looks, for a while. */

#define HS_HANGS MS_OWN
#define HS_GLIDES 9
#define HS_CARRIES 10
#define HS_UNDER 330000              /* 5 blocks to the side of it */
#define HS_FAST 15000
#define HS_LOCK 170000
#define HS_DOWN 100
#define HS_CARRY 560                 /* ticks it carries somebody */

/* The rock over a place, 16.16, or 0. */
static int roof_over(int x, int y, int z){
  for (int k = 2; k < 40; ++k){
    int by = (y >> FIX_SHIFT) + k;
    if (by >= WORLD_H - 1) return 0;
    if (g_blocks[world_get(x >> FIX_SHIFT, by, z >> FIX_SHIFT)].flags & BF_SOLID) return by << FIX_SHIFT;
  }
  return 0;
}

/* Up to the roof with one that has just come. */
void sail_hangs(struct Mob* m){
  int roof = roof_over(m->x, m->y, m->z);
  if (!roof) return;
  m->y = roof - 34 * 4096;
  mob_state(m, HS_HANGS);
}

/* b: whether this dive has hit; c: dives until it hangs itself up again. */
void hooksail_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_HOOKSAIL];
  int after = mob_minds(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int far = mob_far(m);
  switch (m->state){
  case MS_ROAM: {
    /* Up to the roof with it, wherever it is. */
    int roof = roof_over(m->x, m->y, m->z);
    if (!roof || m->time > 500){
      mob_state(m, roof ? HS_HANGS : HS_GLIDES);
      break;
    }
    m->pose = (short)(POSE_HOOKSAIL_GLIDES + g_ticks / 8 % 3);
    mob_go(m, m->yaw, 1200);
    m->vy = 3200;
    if (m->y + 150000 < roof) break;
    m->y = roof - 34 * 4096;
    mob_state(m, HS_HANGS);
    break;
  }
  case HS_HANGS:
    /* Up there it has forgotten whom it was after. */
    if (m->time < 2){
      m->hunts = 0;
      m->sees = 0;
      m->angry = 0;
    }
    m->vx = 0;
    m->vy = 0;
    m->vz = 0;
    m->pose = POSE_HOOKSAIL_HANGS;
    if (pl.lost || (sb.mode == SB_CREATIVE && !m->angry)) return;
    if ((m->angry || far < HS_UNDER) && pl.y < m->y && m->y - pl.y < 32 << FIX_SHIFT && m->time > 30){
      m->hunts = 1;
      m->sees = 1;
      if (!mob_may(m)) return;
      m->c = 3;
      mob_sign(m);
      sound_at(SFX_SAIL_CREAKS, pl.x, pl.y + 3 * FIX_ONE, pl.z, 250);
    }
    return;
  case HS_GLIDES:
  case MS_HUNT: {
    int side = m->me & 1 ? 1 : -1;
    int off = fx_clamp((far - 470000) / 200, -900, 900);
    m->state = HS_GLIDES;
    mob_turn(m, aim + side * (1024 - off), k->turn);
    mob_go(m, m->yaw, k->speed);
    m->vy += (fx_clamp((pl.y + 400000 - m->y) >> 5, -3400, 3400) - m->vy) >> 3;
    if (m->wall) m->yaw = (m->yaw + 1100) & ANGLE_MASK;
    m->pose = (short)(POSE_HOOKSAIL_GLIDES + g_ticks / 9 % 3);
    if (!after && m->time > 200){
      mob_state(m, MS_ROAM);
      break;
    }
    m->waits = 0;
    if (m->time > 90 && mob_may(m)){
      if (m->c <= 0 && roof_over(m->x, m->y, m->z)){
        mob_state(m, MS_ROAM);
        break;
      }
      mob_sign(m);
      sound_at(SFX_SAIL_CREAKS, m->x, m->y, m->z, 250);
    }
    break;
  }
  case MS_SIGN:
    if (m->pose == POSE_HOOKSAIL_HANGS){
      /* It lets go one hook after the other: crumbs fall. */
      if (m->time % 6 == 0) dust(m->x >> FIX_SHIFT, (m->y >> FIX_SHIFT) + 1, m->z >> FIX_SHIFT, BLOCK_STONE, 4);
      m->yaw = (aim + (m->time & 2 ? 60 : -60)) & ANGLE_MASK;
    } else {
      mob_turn(m, aim, 130);
      mob_go(m, m->yaw, 600);
      m->vy -= m->vy >> 3;
      m->pose = POSE_HOOKSAIL_DIVES;
    }
    if (m->time < m->sign) break;
    m->b = 0;
    m->d = 0;
    m->c -= 1;
    mob_state(m, MS_BLOW);
    sound_at(SFX_WING_DIVE, m->x, m->y, m->z, 255);
    break;
  case MS_BLOW: {
    int all3 = mob_far3(m);
    m->pose = (short)(m->time < 10 ? POSE_HOOKSAIL_DIVES : POSE_HOOKSAIL_GLIDES);
    if (!m->d){
      int dx = pl.x - m->x;
      int dy = pl.y + 60000 - m->y;
      int dz = pl.z - m->z;
      int all = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 256);
      m->vx += (fx_mul(fx_div(dx, all), HS_FAST) - m->vx) >> 2;
      m->vy += (fx_mul(fx_div(dy, all), HS_FAST) - m->vy) >> 2;
      m->vz += (fx_mul(fx_div(dz, all), HS_FAST) - m->vz) >> 2;
      if (fx_near_hypot(dx, dz) > 30000) m->yaw = aim;
      if (all3 < HS_LOCK) m->d = 1;
    } else {
      m->vy += (500 - m->vy) >> 2;
      int fast = fx_near_hypot(m->vx, m->vz);
      if (fast < 9000){
        m->vx += fx_cos(m->yaw) >> 5;
        m->vz += fx_sin(m->yaw) >> 5;
      }
    }
    if (!m->b) m->b = mob_touch(m, 9000, k->harm, 8000);
    if (m->time > 110 || (m->d && all3 > 6 << FIX_SHIFT) || m->wall || (m->ground && m->d)) mob_state(m, HS_GLIDES);
    break;
  }
  case HS_CARRIES:
    m->pose = (short)(POSE_HOOKSAIL_GLIDES + g_ticks / 10 % 3);
    return;                                                            /* sail_carries moves it */
  case MS_OPEN:
  case MS_REEL:
    m->pose = POSE_HOOKSAIL_GLIDES;
    m->knock = 3;
    if (m->time > HS_DOWN || (m->state == MS_REEL && m->time >= m->sign)){
      m->knock = 0;
      m->vy = 5600;
      mob_state(m, HS_GLIDES);
    }
    break;
  }
  mob_move(m);
}

int hooksail_hit(struct Mob* m, int harm){
  if (m->state == MS_OPEN || m->state == MS_REEL || m->state == HS_CARRIES) return harm;
  if (m->state == MS_BLOW) harm = harm * 3 / 2;
  m->vy = 1000;
  mob_state(m, MS_OPEN);
  sound_at(SFX_BREAK_WOOD, m->x, m->y, m->z, 230);
  return harm;
}

/* Is there one whose hook one can take hold of? Its number, or -1. */
int sail_near(void){
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (m->kind != MOB_HOOKSAIL || (m->state != HS_GLIDES && m->state != MS_BLOW && m->state != MS_SIGN && m->state != MS_OPEN && m->state != MS_REEL)) continue;
    if (mob_far(m) < 230000 && m->y - pl.y < 290000 && pl.y - m->y < 60000) return i;
  }
  return -1;
}

void sail_taken(struct Mob* m){
  mob_state(m, HS_CARRIES);
  m->knock = 0;
  m->c = 3;
  m->y = fx_max(m->y, pl.y + 126000);
  audio_effect(SFX_SAIL_CREAKS, 200);
  audio_effect(SFX_HAND_GRIP, 160);
}

/* It carries the player where they look: up a little, or down, and always on. 0: no more. */
int sail_carries(struct Mob* m){
  if (m->kind != MOB_HOOKSAIL || m->state != HS_CARRIES || m->time > HS_CARRY || pl.lost) return 0;
  mob_turn(m, pl.yaw >> 4, 30);
  int up = fx_clamp(pl.pitch / 3, -3800, 2400) - 500 - m->time * 2;    /* it gets tired */
  m->vx += (fx_mul(fx_cos(m->yaw), 11000) - m->vx) >> 4;
  m->vz += (fx_mul(fx_sin(m->yaw), 11000) - m->vz) >> 4;
  m->vy += (up - m->vy) >> 4;
  /* The two of them go together through what there is. */
  int x = m->x + m->vx;
  int y = m->y + m->vy;
  int z = m->z + m->vz;
  int hang = y - 124000;
  if (!body_fits(x, hang, z, BODY_HALF, BODY_HEIGHT + 60000)){
    if (body_fits(m->x, m->y - 124000 + 2600, m->z, BODY_HALF, BODY_HEIGHT + 60000)){
      m->vx >>= 1;
      m->vz >>= 1;
      m->y += 2600;
    } else return 0;
  } else {
    m->x = x;
    m->y = y;
    m->z = z;
  }
  pl.x = m->x;
  pl.y = m->y - 124000;
  pl.z = m->z;
  return 1;
}

void sail_let_go(struct Mob* m){
  if (m->kind == MOB_HOOKSAIL && m->state == HS_CARRIES) mob_state(m, HS_GLIDES);
}

/* ---- echoes ----
 *
 * One's own shadow. It does what one has done three seconds ago, walks where one has walked, and
 * strikes where one has struck. So one knows every one of its blows, if one remembers them; and
 * whoever stands still is soon stood upon. Has it long struck nothing, it turns and strikes by itself. Badly hurt it comes closer: then it is hardly two seconds. */

#define EC_FORMS MS_OWN              /* it gathers where one has been */
#define EC_LATE 180                  /* ticks */
#define EC_SOONER 108
#define EC_SIGN 40                   /* it lifts its blade so long before a blow that it remembers */
#define EC_REACH 200000
#define EC_OWN 170                   /* ticks after which it strikes by itself */
#define EC_OPEN 62                   /* after a blow of its own that has missed, or once it has gripped */
#define EC_GRIPS 26                  /* ticks one can stand in it before it hurts; it brightens meanwhile */
#define TRACKS 256
struct Track {
  int x;
  int y;
  int z;
  short yaw;
  short struck;
};
static struct Track tracks[TRACKS];
static int track_now;                /* counts up; the place is the rest by TRACKS */
static int track_wanted;             /* ticks for which it is still kept: an echo hunts */
static int struck_now;

void echo_struck(void){ struck_now = 1; }

void echo_shift(int dx, int dz){
  for (int i = 0; i < TRACKS; ++i){
    tracks[i].x -= dx;
    tracks[i].z -= dz;
  }
}

/* Every tick, even in those in which the echo itself stands still because it has been hit. */
static void remember_track(void){
  if (track_wanted > 0) track_wanted -= 1;
  else track_now = 0;
  track_now += 1;
  struct Track* t = &tracks[track_now & 255];
  t->x = pl.x;
  t->y = pl.y;
  t->z = pl.z;
  t->yaw = (short)(pl.yaw >> 4);
  t->struck = (short)struck_now;
  struck_now = 0;
}

/* The blow itself: the wedge before it. */
static void echo_strikes(struct Mob* m){
  mob_state(m, MS_BLOW);
  sound_at(SFX_SWISH_HEAVY, m->x, m->y, m->z, 255);
  int off = ((mob_angle(m, pl.x, pl.z) - m->yaw + 2048) & ANGLE_MASK) - 2048;
  if (mob_far(m) < EC_REACH && fx_abs(off) < 560 && fx_abs(pl.y - m->y) < 2 * FIX_ONE) strikes(m, mob_kinds[MOB_ECHO].harm, 8000);
}

void echo_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_ECHO];
  int late = m->life * 2 < k->life ? EC_SOONER : EC_LATE;
  int near = !pl.lost && mob_far(m) < 26 << FIX_SHIFT && (sb.mode != SB_CREATIVE || m->angry);
  m->hunts = (short)near;
  m->sees = (short)near;
  m->bright = 90;
  if (!near){
    if (m->state != MS_ROAM) mob_state(m, MS_ROAM);
    mob_go(m, m->yaw, 0);
    m->pose = POSE_ECHO_STAND;
    mob_move(m);
    return;
  }
  track_wanted = 60;
  if (m->state == MS_ROAM){
    mob_state(m, EC_FORMS);
    sound_at(SFX_ECHO_FORMS, m->x, m->y, m->z, 235);
  }
  if (track_now <= late + 2){
    /* Not long enough yet: it only turns and looks. */
    mob_turn(m, mob_angle(m, pl.x, pl.z), 40);
    m->pose = POSE_ECHO_STAND;
    mob_go(m, m->yaw, 0);
    mob_move(m);
    return;
  }
  if (m->state == MS_REEL || m->state == MS_OPEN){
    m->pose = (short)(POSE_ECHO_TORN + (m->time / 7 & 1));
    mob_go(m, m->yaw, 0);
    mob_move(m);
    if (m->time < (m->state == MS_REEL ? 14 : EC_OPEN)) return;
    m->a = 0;
    /* Torn, it comes back with its blade lifted. */
    m->d = m->state == MS_REEL ? EC_OWN : 0;
    mob_state(m, EC_FORMS);
    spark_burst(m->x, m->y + 60000, m->z, 0xF7A, 20, 3600, 5);
    return;
  }
  struct Track* t = &tracks[(track_now - late) & 255];
  struct Track* soon = &tracks[(track_now - late + EC_SIGN) & 255];
  if ((m->state == MS_SIGN || m->state == MS_BLOW) && m->a){
    /* A blow of its own: it stands where it is, and aims until shortly before. */
    m->pose = m->state == MS_SIGN ? POSE_ECHO_LIFT : POSE_ECHO_STRIKE;
    m->bright = 200;
    mob_go(m, m->yaw, 0);
    mob_move(m);
    if (m->state == MS_SIGN){
      if (m->time < EC_SIGN - 14) mob_turn(m, mob_angle(m, pl.x, pl.z), 60);
      if (m->time >= EC_SIGN - 1) echo_strikes(m);
    } else if (m->time > 14) mob_state(m, MS_OPEN);
    return;
  }
  if (m->state == EC_FORMS){
    /* It comes to its place on the trail, as fast as it can. */
    int left = fx_near_hypot(t->x - m->x, t->z - m->z);
    m->pose = (short)(POSE_ECHO_WALK + g_ticks / 4 % 4);
    m->yaw = mob_angle(m, t->x, t->z);
    m->x += fx_clamp(t->x - m->x, -13000, 13000);
    m->y += fx_clamp(t->y - m->y, -13000, 13000);
    m->z += fx_clamp(t->z - m->z, -13000, 13000);
    if (g_ticks % 2 == 0) spark(m->x, m->y + 50000, m->z, 0, 200, 0, 0xA46, 22, 3);
    if (left < 16000 && m->time > 26) mob_state(m, MS_HUNT);
    return;
  }
  int moves = fx_near_hypot(t->x - m->x, t->z - m->z);
  m->x = t->x;
  m->y = t->y;
  m->z = t->z;
  m->yaw = t->yaw;
  m->b = moves > 600 ? m->b + 1 : 0;
  if (m->state == MS_HUNT){
    m->d += 1;
    if (m->d > (late == EC_SOONER ? EC_OWN / 2 : EC_OWN) && mob_far(m) < EC_REACH - 20000 && !soon->struck){
      m->a = 1;
      m->sign = EC_SIGN;
      mob_state(m, MS_SIGN);
      sound_at(SFX_ECHO_LIFTS, m->x, m->y, m->z, 235);
      return;
    }
    m->pose = (short)(m->b ? POSE_ECHO_WALK + g_ticks / 5 % 4 : POSE_ECHO_STAND);
    if (soon->struck){
      m->sign = EC_SIGN;
      mob_state(m, MS_SIGN);
      sound_at(SFX_ECHO_LIFTS, m->x, m->y, m->z, 235);
      m->c = 0;
    } else if (mob_far(m) < 36000 && fx_abs(pl.y - m->y) < 60000){
      /* One has stood still for too long. */
      m->c += 1;
      m->bright = (short)(90 + m->c * 4);
      if (m->c == 4) sound_at(SFX_ECHO_FORMS, m->x, m->y, m->z, 200);
      if (m->c > EC_GRIPS && strikes(m, k->harm - 3, 8000)){
        m->c = 0;
        mob_state(m, MS_OPEN);
      }
    } else m->c = 0;
  } else if (m->state == MS_SIGN){
    m->pose = POSE_ECHO_LIFT;
    m->bright = 200;
    m->d = 0;
    if (m->time >= EC_SIGN - 1) echo_strikes(m);
  } else if (m->state == MS_BLOW){
    m->pose = POSE_ECHO_STRIKE;
    if (m->time > 9) mob_state(m, MS_HUNT);
  }
}

int echo_hit(struct Mob* m, int harm){
  /* As long as it only gathers there is nothing to hit. */
  if (m->state == MS_ROAM || m->state == EC_FORMS || m->state == MS_REEL || track_now <= EC_LATE) return -2;
  if (m->state == MS_OPEN) return harm;
  /* Hardly anything hurts it that does not come after a blow of its own; and it does not let go
   * of that blow. Any other time it is torn, and gathers anew. */
  if (!m->a) mob_state(m, MS_REEL);
  return fx_max(harm / 2, 1);
}

/* Where it will strike, it shows: the wedge before it brightens. */
void echo_draw(struct Frame* f, struct Mob* m){
  if (m->state != MS_SIGN) return;
  for (int i = 0; i < 13; ++i){
    int a = (m->yaw + (i - 6) * 88) & ANGLE_MASK;
    mob_spot(f, m->x + fx_mul(fx_cos(a), EC_REACH), m->y + 40000, m->z + fx_mul(fx_sin(a), EC_REACH), 3, 0xF6B, 2 + m->time / 6);
  }
}

/* ---- every tick ---- */

/* Whoever carries her light: the first mother there is, as long as she shines. */
static void light_tick(void){
  struct Mob* m = NULL;
  for (int i = 0; i < MOBS && !m; ++i) if (mobs[i].kind == MOB_WISP_MOTHER && mobs[i].state != MS_DIES && mobs[i].state != MS_OPEN) m = &mobs[i];
  if (m) mother_lights(m, 1);
  else mother_lights(NULL, 0);
}

void deep_tick(void){
  light_tick();
  pools_tick();
  remember_track();
}

void deep_draw(struct Frame* f){
  for (int i = 0; i < SL_POOLS; ++i){
    struct Pool* p = &pools[i];
    if (!p->left) continue;
    int wide = p->left > 30 ? SL_POOL_WIDE : SL_POOL_WIDE * p->left / 30;
    for (int j = 0; j < 9; ++j){
      int a = (j * 455 + i * 300) & ANGLE_MASK;
      int out = j == 8 ? 0 : wide * (j & 1 ? 5 : 3) / 6;
      mob_spot(f, p->x + fx_mul(fx_cos(a), out), p->y + 2500, p->z + fx_mul(fx_sin(a), out), 6, (g_ticks / 7 + j) & 1 ? 0x28F : 0x4BF, 5);
    }
  }
}
