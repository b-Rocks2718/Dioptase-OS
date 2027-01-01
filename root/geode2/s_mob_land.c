/* Those that belong each to one land (s_mob.h): still ones in ruins, lanternjaws in deep water,
 * furrows under the sand, shardbacks among the crystals, icehorns on the white crown, bogmaws in
 * the mire. */
#include "s_mob.h"

/* ---- light on the ground that says where a blow will fall ---- */

/* A line of small lights from a place along an angle. `part` 0 .. 256: how much of the sign has
 * gone by; it brightens. */
static void sign_line(struct Frame* f, int x, int y, int z, int yaw, int from, int to, int part, int colour){
  int c = fx_cos(yaw & ANGLE_MASK);
  int s = fx_sin(yaw & ANGLE_MASK);
  for (int far = from + (g_ticks * 1500 & 32767); far < to; far += 32768) mob_spot(f, x + fx_mul(c, far), y + 4000, z + fx_mul(s, far), 3, colour, 2 + part * 5 / 256);
}

/* ---- still ones ----
 *
 * A figure of old stone. It moves only when nobody looks: one hears it scrape, turns round, and
 * there it stands, nearer, in another posture. Right behind one it lifts its arm, which takes a
 * while and is loud. In the dark a blade does nothing to it. Where light falls on it from a torch
 * or by day it can be hurt; that wakes it for a while, and then it fights like anybody. */

#define ST_AWAY MS_OWN               /* it has struck, and draws back into the dark */
#define ST_WAKES 9                   /* it has been hurt: it moves though one looks */
#define ST_SEES (24 << FIX_SHIFT)
#define ST_PACE 7800
#define ST_NEAR 120000               /* 1.8 blocks */
#define ST_REACH 60000
#define ST_LIT 9                     /* of 31: so much light has to be there */
#define ST_AWAKE 420                 /* ticks */

/* Does the player see it: before their eyes, and nothing between? */
static int watched(struct Mob* m){
  int off = ((mob_angle(m, pl.x, pl.z) + 2048 - (pl.yaw >> 4) + 2048) & ANGLE_MASK) - 2048;
  if (fx_abs(off) > 560 && mob_far(m) > 40000) return 0;
  return mob_clear_line(pl.x, pl.y + pl.eye, pl.z, m->x, m->y + 100000, m->z) || mob_clear_line(pl.x, pl.y + pl.eye, pl.z, m->x, m->y + 26000, m->z);
}

/* Does light fall on it that is not the player's own? */
static int lit(struct Mob* m){
  int y = fx_clamp((m->y + FIX_ONE) >> FIX_SHIFT, 0, WORLD_H - 1);
  int lite = g_lite[(CELL(m->x >> FIX_SHIFT, m->z >> FIX_SHIFT) << COLUMN_SHIFT) + y];
  return !(lite & LITE_BLOCKED) && (LITE_GLOW(lite) >= ST_LIT || (LITE_SUN(lite) > 8 && sky_night() < 60));
}

void still_turn(struct Mob* m){
  int far = mob_far(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int light = lit(m);
  m->bright = (short)(light ? 150 : 0);
  if (light && g_ticks % 9 == 0){
    int at[3];
    mob_about(m->x, m->y + 60000, m->z, 20000, 55000, at);
    spark(at[0], at[1], at[2], 0, -200, 0, 0x8DF, 26, 3);
  }
  if (m->c > 0) m->c -= 1;                                             /* awake for so long */
  int awake = m->c > 0;
  int seen = !awake && watched(m);
  int after = !pl.lost && far < ST_SEES && fx_abs(pl.y - m->y) < 6 << FIX_SHIFT && (sb.mode != SB_CREATIVE || m->angry);
  m->hunts = (short)after;
  m->sees = (short)(after && (awake || mob_clear_line(m->x, m->y + 100000, m->z, pl.x, pl.y + pl.eye, pl.z)));
  if (seen || !after){
    /* Stone. Even its fall waits until nobody looks. */
    m->vx = 0;
    m->vz = 0;
    if (m->time > 0 && m->state != MS_REEL) m->time -= 1;
    if (!m->ground) mob_move(m);
    return;
  }
  switch (m->state){
  case MS_ROAM:
    mob_state(m, MS_HUNT);
    break;
  case MS_HUNT:
    if (far > (awake ? ST_NEAR * 7 / 4 : ST_NEAR)){
      mob_toward(m, awake ? 5200 : ST_PACE);
      if (g_ticks % (awake ? 24 : 34) == 0) sound_at(SFX_STILL_MOVE, m->x, m->y, m->z, 255);
      if (g_ticks % 12 == 0) m->pose = (short)(far < 5 << FIX_SHIFT ? 2 : g_ticks / 12 % 3 == 0 ? 0 : 1);
    } else {
      mob_go(m, m->yaw, 0);
      mob_turn(m, aim, 200);
      if (m->time > 20 && mob_attackers < 3){
        /* Its turn it takes itself: from behind is where it comes from. */
        m->sign = (short)(awake ? 34 : 52);
        m->waits = 0;
        mob_state(m, MS_SIGN);
        mob_attackers += 1;
        sound_at(SFX_STILL_RAISE, m->x, m->y, m->z, 255);
      }
    }
    break;
  case MS_SIGN:
    mob_go(m, m->yaw, 0);
    if (m->time < m->sign - 10) mob_turn(m, aim, 120);
    m->pose = 3;
    if (m->time >= m->sign) mob_state(m, MS_BLOW);
    break;
  case MS_BLOW:
    m->pose = 2;
    if (m->time < 8){
      /* It falls forward into its blow. */
      m->vx = fx_mul(fx_cos(m->yaw), awake ? 15000 : 8000);
      m->vz = fx_mul(fx_sin(m->yaw), awake ? 15000 : 8000);
    } else mob_go(m, m->yaw, 0);
    if (m->time == 3) sound_at(SFX_SWISH_HEAVY, m->x, m->y, m->z, 255);
    if (m->time == 7 && fx_abs(((aim - m->yaw + 2048) & ANGLE_MASK) - 2048) < 700) mob_touch(m, ST_REACH + 22000, mob_kinds[MOB_STILL].harm, 9500);
    if (m->time <= 12) break;
    /* Awake and half broken it strikes a second time. */
    if (awake && !m->d && m->life * 2 < mob_kinds[MOB_STILL].life){
      m->d = 1;
      m->sign = 30;
      mob_state(m, MS_SIGN);
      sound_at(SFX_STILL_RAISE, m->x, m->y, m->z, 255);
      break;
    }
    m->d = 0;
    mob_state(m, awake ? MS_OPEN : ST_AWAY);
    break;
  case ST_AWAY:
    /* Back into the dark, so that one does not have it on one's back all the time. */
    mob_turn(m, aim + 2048, 200);
    mob_go(m, m->yaw, 5600);
    if (g_ticks % 34 == 0) sound_at(SFX_STILL_MOVE, m->x, m->y, m->z, 200);
    m->pose = 1;
    if (m->time > 100) mob_state(m, MS_HUNT);
    break;
  case ST_WAKES:
    mob_go(m, m->yaw, 0);
    m->pose = 5;
    if (m->time > 24) mob_state(m, MS_HUNT);
    break;
  case MS_OPEN:
  case MS_REEL:
    mob_go(m, m->yaw, 0);
    m->pose = 4;
    if (m->state == MS_OPEN && m->time > 54) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  mob_beside(m);
}

int still_hit(struct Mob* m, int harm, int how){
  if (!lit(m) && how != HOW_BLAST) return -1;
  if (m->c <= 0){
    mob_state(m, ST_WAKES);
    sound_at(SFX_GATE_OPEN, m->x, m->y, m->z, 180);
  }
  m->c = ST_AWAKE;
  if (how == HOW_HAMMER) return harm * 5 / 4;
  return m->state == MS_OPEN || m->state == MS_REEL ? harm : fx_max(harm / 2, 1);
}

/* ---- lanternjaws ----
 *
 * Deep down there is a small warm light, as if somebody had left it there. Whoever swims to it
 * sees it flicker; then a mouth opens behind it, as wide as a gate, and draws in the water and
 * all that is in it. The pull goes straight before it: who swims aside is out of it, and it shuts
 * on nothing. A blow into the open mouth puts out its light. */

#define LJ_LEAVES MS_OWN             /* it has had enough for the moment, and swims off */
#define LJ_SEES (17 << FIX_SHIFT)
#define LJ_FROM 400000               /* 6 blocks */
#define LJ_AIM 8
#define LJ_PULLS 56                  /* ticks its mouth is open */
#define LJ_REACH 500000
#define LJ_WIDE 420                  /* 37 degrees to both sides */
#define LJ_PULL 760                  /* nobody swims away from it, but out of its way */
#define LJ_BITE 100000
#define LJ_OPEN 64
#define LJ_DARK 105

static int wet_at(int x, int y, int z){ return g_blocks[world_get(x >> FIX_SHIFT, y >> FIX_SHIFT, z >> FIX_SHIFT)].flags & BF_LIQUID; }

/* It keeps under water, and as deep as it wants to be. */
static void swims(struct Mob* m, int want){
  int high = mob_kinds[m->kind].height;
  if (!wet_at(m->x, m->y + high, m->z)) want = m->y - FIX_ONE;
  m->vy += (fx_clamp((want - m->y) >> 4, -2200, 2200) - m->vy) >> 3;
  if (!wet_at(m->x + m->vx * 12, m->y + high / 2, m->z) ) m->vx = 0;
  if (!wet_at(m->x, m->y + high / 2, m->z + m->vz * 12)) m->vz = 0;
}

void lanternjaw_turn(struct Mob* m){
  int high = mob_kinds[MOB_LANTERNJAW].height;
  int far = mob_far3(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int prey = pl.wet && !pl.lost && far < LJ_SEES && (sb.mode != SB_CREATIVE || m->angry);
  int level = pl.y + 50000 - high / 2;
  if (!wet_at(m->x, m->y + high / 2, m->z)){
    /* On dry land it is only a large fish. */
    m->knock = 2;
    m->pose = (short)(POSE_LANTERNJAW_DARK + (m->time / 9 & 1));
    if (m->ground && m->time % 20 == 0) m->vy = 2200;
    mob_move(m);
    return;
  }
  if (((g_ticks + m->me) & 7) == 0) m->sees = (short)(prey && mob_clear_line(m->x, m->y + high, m->z, pl.x, pl.y + pl.eye, pl.z));
  m->hunts = (short)prey;
  m->bright = 0;
  switch (m->state){
  case MS_ROAM:
    /* It hangs there and waits. */
    if (prey && m->sees) mob_state(m, MS_HUNT);
    mob_turn(m, m->yaw + (m->me & 1 ? 40 : -40), 3);
    mob_go(m, m->yaw, 500);
    swims(m, m->y);
    m->pose = (short)(POSE_LANTERNJAW_SWIM + g_ticks / 16 % 4);
    break;
  case MS_HUNT:
    if (!prey){
      mob_state(m, MS_ROAM);
      break;
    }
    mob_turn(m, aim, 26);
    mob_go(m, m->yaw, far > LJ_FROM * 3 / 4 ? mob_kinds[MOB_LANTERNJAW].speed : 0);
    swims(m, level);
    m->pose = (short)(POSE_LANTERNJAW_SWIM + g_ticks / 9 % 4);
    if (m->time > 24 && far < LJ_FROM && mob_may(m)){
      mob_sign(m);
      sound_at(SFX_LANTERN_SIGN, m->x, m->y, m->z, 255);
    }
    break;
  case MS_SIGN:
    if (m->time < m->sign - LJ_AIM) mob_turn(m, aim, 30);
    mob_go(m, m->yaw, 0);
    swims(m, level);
    /* Its light stutters. */
    m->pose = (short)(POSE_LANTERNJAW_FLICKER + ((m->time * m->time >> 5) & 1));
    if (m->time % 13 == 0) sound_at(SFX_WIRE_PULSE, m->x, m->y, m->z, 200);
    if (m->time >= m->sign){
      mob_state(m, MS_BLOW);
      sound_at(SFX_LISTENER_CLOSE, m->x, m->y, m->z, 255);
      sound_at(SFX_SWIM, m->x, m->y, m->z, 255);
    }
    break;
  case MS_BLOW: {
    int c = fx_cos(m->yaw);
    int s = fx_sin(m->yaw);
    int mx = m->x + c;
    int my = m->y + high * 2 / 5;
    int mz = m->z + s;
    int off = ((aim - m->yaw + 2048) & ANGLE_MASK) - 2048;
    m->pose = (short)(POSE_LANTERNJAW_GAPE + (m->time > 6));
    m->vx = 0;
    m->vz = 0;
    swims(m, m->y);
    /* The water runs into it. */
    for (int i = 0; i < 3; ++i){
      int a = (mob_random(LJ_WIDE * 2) - LJ_WIDE + m->yaw) & ANGLE_MASK;
      int out = 160000 + mob_random(300000);
      int bx = m->x + fx_mul(fx_cos(a), out);
      int by = my + mob_random(150000) - 75000;
      int bz = m->z + fx_mul(fx_sin(a), out);
      spark(bx, by, bz, (mx - bx) / 26, (my - by) / 26, (mz - bz) / 26, 0xCB9, 26, 1);
    }
    if (pl.wet && far < LJ_REACH && fx_abs(off) < LJ_WIDE && !pl.lost){
      int dx = mx - pl.x;
      int dy = my - pl.y - 50000;
      int dz = mz - pl.z;
      int all = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 256);
      pl.vx += fx_mul(fx_div(dx, all), LJ_PULL);
      pl.vy += fx_mul(fx_div(dy, all), LJ_PULL);
      pl.vz += fx_mul(fx_div(dz, all), LJ_PULL);
      if (all < LJ_BITE){
        if (sand_hurt(mob_kinds[MOB_LANTERNJAW].harm, m->x, m->z, 9000)) g_quake = fx_max(g_quake, 24);
        sound_at(SFX_HIT_HARD, m->x, m->y, m->z, 255);
        m->waits = 0;
        mob_state(m, LJ_LEAVES);
        break;
      }
    }
    if (m->time > LJ_PULLS){
      sound_at(SFX_PLACE_WOOD, m->x, m->y, m->z, 255);
      m->waits = 0;
      mob_state(m, MS_OPEN);
      m->sign = LJ_OPEN;
    }
    break;
  }
  case MS_OPEN:
  case MS_REEL:
    m->pose = (short)(POSE_LANTERNJAW_DARK + (m->time / 14 & 1));
    mob_go(m, m->yaw, 0);
    swims(m, m->y - 3000);
    if (m->state == MS_OPEN && m->time > m->sign) mob_state(m, LJ_LEAVES);
    break;
  case LJ_LEAVES:
    mob_turn(m, aim + 2048 + (m->me & 1 ? 500 : -500), 40);
    mob_go(m, m->yaw, 3600);
    swims(m, level - 2 * FIX_ONE);
    m->pose = (short)(POSE_LANTERNJAW_SWIM + g_ticks / 6 % 4);
    if (m->time > 110) mob_state(m, prey ? MS_HUNT : MS_ROAM);
    break;
  }
  mob_move(m);
  if (m->state != MS_BLOW) mob_beside(m);
}

int lanternjaw_hit(struct Mob* m, int harm){
  /* Its hide is thick; what counts is its light. */
  if (m->state == MS_OPEN || m->state == MS_REEL) return harm;
  if (m->state != MS_BLOW) return fx_max(harm / 3, 1);
  /* Into its light: it is dark, and does not know where it is. */
  spark_burst(m->x + fx_cos(m->yaw), m->y + mob_kinds[m->kind].height, m->z + fx_sin(m->yaw), 0x7DF, 20, 4200, 7);
  sound_at(SFX_BREAK_CRYSTAL, m->x, m->y, m->z, 230);
  m->waits = 0;
  mob_state(m, MS_OPEN);
  m->sign = LJ_DARK;
  return harm * 3 / 2;
}

/* ---- furrows ----
 *
 * A ridge runs through the sand towards whoever runs. It hears feet: who treads softly or stands
 * still is not there for it. Where it has heard them last the sand begins to turn; then it breaks
 * out of it, over one's head in a high arch, and lies on the ground for a while with its soft side
 * up. On rock one is safe from it. */

#define FU_UNDER MS_OWN
#define FU_PACE 8200
#define FU_HEARS_RUN 26              /* blocks */
#define FU_HEARS_WALK 9
#define FU_RINGS 100000              /* so wide the sand turns */
#define FU_HITS 118000               /* and here one is hit */
#define FU_UP 8400                   /* over two blocks high */
#define FU_AHEAD 5200
#define FU_LIES 84

static int sandy(int x, int y, int z){
  int type = world_get(x, y, z);
  return type == BLOCK_DUNE || type == BLOCK_SAND || type == BLOCK_SEABED || type == BLOCK_ASH || type == BLOCK_SNOW || type == BLOCK_STARDUST;
}

/* The first air over the sand in a column, or -1. */
static int sand_top(int x, int z, int near){
  for (int y = near + 5; y > near - 8 && y > 3; --y)
    if ((g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID) && !(g_blocks[world_get(x, y, z)].flags & BF_SOLID)) return sandy(x, y - 1, z) ? y : -1;
  return -1;
}

/* a: ticks since it has heard somebody; b: whether this arch has hit. */
void furrow_turn(struct Mob* m){
  int x = m->x >> FIX_SHIFT;
  int z = m->z >> FIX_SHIFT;
  m->model = -1;
  if (m->state == MS_ROAM || m->state == MS_HUNT){
    if (m->time < 2) m->a = 9999;
    mob_state(m, FU_UNDER);
  }
  switch (m->state){
  case FU_UNDER: {
    int pace = fx_near_hypot(pl.vx, pl.vz);
    int hears = pl.soft || !pl.ground ? 0 : pace > 5600 ? FU_HEARS_RUN : pace > 1200 ? FU_HEARS_WALK : 0;
    int far = mob_far(m);
    if (!pl.lost && far < hears << FIX_SHIFT && fx_abs(pl.y - m->y) < 6 << FIX_SHIFT && (sb.mode != SB_CREATIVE || m->angry)){
      m->goal_x = pl.x;
      m->goal_z = pl.z;
      if (m->a > 200) sound_at(SFX_FURROW_RUNS, m->x, m->y, m->z, 235);
      m->a = 0;
      m->hunts = 1;
    } else m->a += 1;
    if (m->a > 420){
      /* Nobody: it draws wide rings. */
      m->hunts = 0;
      m->yaw = (m->yaw + 7) & ANGLE_MASK;
      m->vx = fx_cos(m->yaw) >> 5;
      m->vz = fx_sin(m->yaw) >> 5;
    } else {
      int left = fx_near_hypot(m->goal_x - m->x, m->goal_z - m->z);
      if (left > 60000){
        m->yaw = mob_angle(m, m->goal_x, m->goal_z);
        m->vx = fx_mul(fx_cos(m->yaw), FU_PACE);
        m->vz = fx_mul(fx_sin(m->yaw), FU_PACE);
      } else {
        m->vx = 0;
        m->vz = 0;
        if (m->time > 70 && m->a < 150 && mob_attackers < 3){
          m->sign = (short)(sb.level == SB_HARD ? 38 : 46);
          mob_attackers += 1;
          mob_state(m, MS_SIGN);
          sound_at(SFX_FURROW_TURNS, m->x, m->y, m->z, 255);
          break;
        }
      }
    }
    int nx = (m->x + m->vx * 6) >> FIX_SHIFT;
    int nz = (m->z + m->vz * 6) >> FIX_SHIFT;
    int y = sand_top(nx, nz, m->y >> FIX_SHIFT);
    if (y < 0){
      /* Rock: it goes along its edge. */
      m->yaw = (m->yaw + 500) & ANGLE_MASK;
      if (m->a < 420 && m->a > 60) m->a = 420;
      return;
    }
    m->x += m->vx;
    m->z += m->vz;
    y = sand_top(m->x >> FIX_SHIFT, m->z >> FIX_SHIFT, m->y >> FIX_SHIFT);
    if (y > 0) m->y = y << FIX_SHIFT;
    if (m->hunts && m->time % 4 == 0) dust(x, m->y >> FIX_SHIFT, z, world_get(x, (m->y >> FIX_SHIFT) - 1, z), 3);
    if (m->hunts && m->time % 60 == 30) sound_at(SFX_FURROW_RUNS, m->x, m->y, m->z, 200);
    return;
  }
  case MS_SIGN: {
    /* The sand turns, and slides towards the middle. For the first half it still follows feet. */
    if (m->time < m->sign - 24 && !pl.soft && mob_far(m) < 5 << FIX_SHIFT && fx_near_hypot(pl.vx, pl.vz) > 1200){
      m->x += fx_clamp(pl.x - m->x, -4200, 4200);
      m->z += fx_clamp(pl.z - m->z, -4200, 4200);
      x = m->x >> FIX_SHIFT;
      z = m->z >> FIX_SHIFT;
      int top = sand_top(x, z, m->y >> FIX_SHIFT);
      if (top > 0) m->y = top << FIX_SHIFT;
    }
    int type = world_get(x, (m->y >> FIX_SHIFT) - 1, z);
    if (m->time % 2 == 0){
      int a = (m->time * 260) & ANGLE_MASK;
      dust(x + (fx_cos(a) >> 15), m->y >> FIX_SHIFT, z + (fx_sin(a) >> 15), type, 3);
    }
    if (mob_far(m) < 3 << FIX_SHIFT) g_quake = fx_max(g_quake, 3 + m->time / 5);
    if (m->time < m->sign) return;
    for (int i = 0; i < 4; ++i) dust(x + (i & 1), m->y >> FIX_SHIFT, z + (i >> 1), type, 9);
    m->yaw = pl.lost ? m->yaw : mob_far(m) > 20000 ? mob_angle(m, pl.x, pl.z) : pl.yaw >> 4;
    m->vx = fx_mul(fx_cos(m->yaw), FU_AHEAD);
    m->vz = fx_mul(fx_sin(m->yaw), FU_AHEAD);
    m->vy = FU_UP;
    m->ground = 0;
    m->b = 0;
    mob_state(m, MS_BLOW);
    sound_at(SFX_FURROW_BREAKS, m->x, m->y, m->z, 255);
    g_quake = fx_max(g_quake, mob_far(m) < 8 << FIX_SHIFT ? 26 : 6);
    if (mob_far(m) < FU_HITS && !pl.lost && pl.y - m->y < FIX_ONE + FIX_HALF){
      if (fight_dodges()) fight_slipped();
      else if (sand_hurt(mob_kinds[MOB_FURROW].harm, m->x - m->vx, m->z - m->vz, 7000)) pl.vy = 8200;
      m->b = 1;
    }
    break;
  }
  case MS_BLOW:
    m->model = MODEL_FURROW;
    m->knock = 9;                                                      /* nothing turns it in the air */
    m->pose = (short)(POSE_FURROW_ARCH + (m->vy < 0));
    mob_move(m);
    if (m->time % 3 == 0) dust(m->x >> FIX_SHIFT, m->y >> FIX_SHIFT, m->z >> FIX_SHIFT, BLOCK_DUNE, 1);
    if (!m->b && m->time > 8) m->b = mob_touch(m, 4000, mob_kinds[MOB_FURROW].harm - 1, 6000);
    if (m->ground && m->time > 8){
      m->waits = 0;
      mob_state(m, MS_OPEN);
      sound_at(SFX_LAND, m->x, m->y, m->z, 255);
      g_quake = fx_max(g_quake, mob_far(m) < 8 << FIX_SHIFT ? 16 : 4);
    }
    return;
  case MS_OPEN:
  case MS_REEL:
    m->model = MODEL_FURROW;
    m->pose = (short)(POSE_FURROW_LIES + m->time / 9 % 4);
    mob_go(m, m->yaw, 0);
    mob_move(m);
    mob_beside(m);
    if (m->time < (m->state == MS_REEL ? m->sign : FU_LIES)) return;
    /* In again, if there is sand; else it crawls on. */
    if (!sandy(x, (m->y >> FIX_SHIFT) - 1, z)){
      m->yaw = (m->yaw + 300) & ANGLE_MASK;
      m->vx = fx_cos(m->yaw) >> 4;
      m->vz = fx_sin(m->yaw) >> 4;
      m->vy = 2600;
      m->time = FU_LIES - 40;
      return;
    }
    dust(x, m->y >> FIX_SHIFT, z, world_get(x, (m->y >> FIX_SHIFT) - 1, z), 24);
    sound_at(SFX_FURROW_TURNS, m->x, m->y, m->z, 180);
    /* Badly hurt it comes again at once. */
    m->a = 60;
    mob_state(m, FU_UNDER);
    if (m->life * 2 < mob_kinds[MOB_FURROW].life){
      m->a = 0;
      m->goal_x = pl.x;
      m->goal_z = pl.z;
      m->time = 40;
    }
    return;
  }
}

/* What one sees of it under the sand: a ridge that sinks again behind it; and before it breaks out, a
 * ring that draws in. */
void furrow_draw(struct Frame* f, struct Mob* m){
  if (m->model >= 0) return;
  if (m->state == MS_SIGN){
    int part = m->time * 256 / fx_max(m->sign, 1);
    for (int i = 0; i < 9; ++i){
      int a = (i * 455 + m->time * 60) & ANGLE_MASK;
      int far = FU_RINGS - part * 130;
      int x = m->x + fx_mul(fx_cos(a), far);
      int z = m->z + fx_mul(fx_sin(a), far);
      int type = world_get(x >> FIX_SHIFT, (m->y >> FIX_SHIFT) - 1, z >> FIX_SHIFT);
      if (g_blocks[type].flags & BF_SOLID) mob_cube(f, type, x, m->y - 52000 + part * 90, z, a, 0);
    }
    return;
  }
  int fast = fx_near_hypot(m->vx, m->vz);
  if (fast < 1500) return;
  for (int i = 0; i < 6; ++i){
    int x = m->x - fx_mul(fx_cos(m->yaw), i * 46000);
    int z = m->z - fx_mul(fx_sin(m->yaw), i * 46000);
    int type = world_get(x >> FIX_SHIFT, (m->y >> FIX_SHIFT) - 1, z >> FIX_SHIFT);
    if (!(g_blocks[type].flags & BF_SOLID) || (g_blocks[world_get(x >> FIX_SHIFT, m->y >> FIX_SHIFT, z >> FIX_SHIFT)].flags & BF_SOLID)) continue;
    mob_cube(f, type, x, m->y - 40000 - i * i * 760 + (fx_sin((g_ticks * 200 + i * 900) & ANGLE_MASK) >> 5), z, m->yaw + (i & 1 ? 300 : -200) & ANGLE_MASK, 0);
  }
}

/* ---- shardbacks ----
 *
 * A slow beast with a grove of crystals on its back, which wants nothing from anybody. Struck or
 * crowded it curls up, and eight lines of light run out from it over the ground: along these its
 * spines will fly. One stands between two of them. Then its back is bare and pink, until new ones
 * have grown. Badly hurt it shoots twice, the second time between the first. */

#define SH_GROWS MS_OWN
#define SH_CROWD 190000              /* 2.9 blocks */
#define SH_PATIENCE 70               /* ticks */
#define SH_FROM (8 << FIX_SHIFT)
#define SH_SECOND 40                 /* ticks from the first volley to the second */
#define SH_BARE 88
#define SH_FAST 15500
#define SH_LINE (11 << FIX_SHIFT)

static void volley(struct Mob* m){
  for (int i = 0; i < 8; ++i){
    int a = (m->yaw + m->b + i * 512) & ANGLE_MASK;
    int c = fx_cos(a);
    int s = fx_sin(a);
    shot_new(SHOT_SHARD, m->x + fx_mul(c, 50000), m->y + 52000, m->z + fx_mul(s, 50000), fx_mul(c, SH_FAST), 0, fx_mul(s, SH_FAST), mob_kinds[MOB_SHARDBACK].harm, 0, 0);
  }
  sound_at(SFX_SHARD_SHOTS, m->x, m->y, m->z, 255);
  spark_burst(m->x, m->y + 70000, m->z, 0xF9D, 26, 5600, 7);
  g_quake = fx_max(g_quake, mob_far(m) < 9 << FIX_SHIFT ? 14 : 3);
}

/* b: how the lines are turned; c: ticks somebody has been too close; d: second volley to come. */
void shardback_turn(struct Mob* m){
  int far = mob_far(m);
  int moves = fx_abs(m->vx) + fx_abs(m->vz) > 300;
  m->bright = 60;
  if (!m->angry && sb.mode != SB_CREATIVE && !pl.lost){
    m->c = far < SH_CROWD && fx_abs(pl.y - m->y) < 2 * FIX_ONE ? m->c + 1 : fx_max(m->c - 2, 0);
    if (m->c > SH_PATIENCE) m->angry = 1;
  }
  if (m->angry){
    mob_minds(m);
    if (!m->hunts && m->state == MS_HUNT && far > 20 << FIX_SHIFT) m->angry = 0;
  }
  switch (m->state){
  case MS_ROAM:
    m->sees = 0;
    if (m->angry) mob_state(m, MS_HUNT);
    mob_roam(m, 900);
    m->pose = (short)(POSE_SHARDBACK_WALK + (moves ? m->time / 14 % 4 : 0));
    break;
  case MS_HUNT:
    if (!m->angry){
      mob_state(m, MS_ROAM);
      break;
    }
    if (far > 3 << FIX_SHIFT) mob_toward(m, mob_kinds[MOB_SHARDBACK].speed);
    else mob_go(m, m->yaw, 0);
    m->pose = (short)(POSE_SHARDBACK_WALK + (moves ? g_ticks / 9 % 4 : 0));
    if (m->time > 24 && far < SH_FROM && mob_may(m)){
      m->b = mob_random(512);
      m->d = m->life * 2 < mob_kinds[MOB_SHARDBACK].life;
      mob_sign(m);
      sound_at(SFX_SHARD_CURLS, m->x, m->y, m->z, 250);
    }
    break;
  case MS_SIGN:
    mob_go(m, m->yaw, 0);
    m->pose = (short)(POSE_SHARDBACK_CURL + (m->time > 9));
    m->bright = (short)(60 + m->time * 4);
    if (m->time >= m->sign){
      volley(m);
      mob_state(m, MS_BLOW);
    }
    break;
  case MS_BLOW:
    /* Half of them are still there if a second volley is to come. */
    m->pose = m->d ? POSE_SHARDBACK_CURL : POSE_SHARDBACK_BARE;
    if (!m->d){
      if (m->time > 8) mob_state(m, MS_OPEN);
    } else if (m->time == 6){
      m->b += 256;
      sound_at(SFX_SHARD_CURLS, m->x, m->y, m->z, 250);
    } else if (m->time >= 6 + SH_SECOND){
      volley(m);
      m->d = 0;
      m->time = 0;
    }
    break;
  case MS_OPEN:
  case MS_REEL:
    mob_turn(m, mob_angle(m, pl.x, pl.z) + 2048, 14);
    mob_go(m, m->yaw, 1300);                                           /* it knows that it is bare, and makes off */
    m->pose = (short)(POSE_SHARDBACK_BARE + g_ticks / 9 % 4);
    m->waits = 0;
    if (m->state == MS_OPEN && m->time > SH_BARE) mob_state(m, SH_GROWS);
    break;
  case SH_GROWS:
    mob_go(m, m->yaw, 0);
    m->pose = (short)(POSE_SHARDBACK_GROWS + (m->time > 26));
    if (m->time % 9 == 0) sound_at(SFX_DROP_0 + mob_random(4), m->x, m->y, m->z, 120);
    if (m->time > 56) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  mob_beside(m);
}

int shardback_hit(struct Mob* m, int harm, int how){
  if (m->state == MS_OPEN || m->state == MS_REEL || m->state == SH_GROWS || how == HOW_BLAST) return harm;
  if (how == HOW_HAMMER) return fx_max(harm / 3, 1);
  return -1;
}

void shardback_draw(struct Frame* f, struct Mob* m){
  int part = m->state == MS_SIGN ? m->time * 256 / fx_max(m->sign, 1) : m->state == MS_BLOW && m->d && m->time > 6 ? (m->time - 6) * 256 / SH_SECOND : -1;
  if (part < 0) return;
  for (int i = 0; i < 8; ++i) sign_line(f, m->x, m->y, m->z, m->yaw + m->b + i * 512, FIX_ONE, SH_LINE, part, 0xF9C);
}

/* ---- icehorns ----
 *
 * A stag of glass on the white crown. It looks at whoever comes, bows its head to who comes too
 * close, and lets everybody go who understands that. Else it charges, and where it has run there is
 * ice. Its antlers turn every blade aside; but it runs on for a while after it has missed, and then its
 * flank is there. Badly hurt it rears and stamps, and three rows of ice break out of the ground. */

#define IH_WARNS MS_OWN
#define IH_REARS 9
#define IH_STAMPS 10
#define IH_LOOKS (11 << FIX_SHIFT)
#define IH_WARN 400000               /* 6 blocks */
#define IH_ENOUGH 240000             /* 3.7 */
#define IH_PATIENCE 110
#define IH_AIM 11
#define IH_FAST 15800
#define IH_RUN 78
#define IH_TIRED 84
#define IH_FRONT 800
#define IH_REAR_TIME 48
#define IH_FAN 330                   /* between two rows, in angles */
#define IH_ROW_FROM 215000           /* they begin 3.3 blocks out: right before its hooves there are none */
#define IH_ROW (9 << FIX_SHIFT)
#define IH_ROW_PACE 21000            /* the ice breaks out so fast along a row */
#define IH_ROW_WIDE 41000

#define PATCHES 40
#define PATCH_TIME 540
struct Patch {
  int x;
  int y;
  int z;
  int left;
};
static struct Patch patches[PATCHES];
static int next_patch;
static int slip_x;                   /* how one came on to the ice */
static int slip_z;

static void ice_there(int x, int y, int z){
  int bx = x >> FIX_SHIFT;
  int by = (y >> FIX_SHIFT) - 1;
  int bz = z >> FIX_SHIFT;
  if (!(g_blocks[world_get(bx, by, bz)].flags & BF_SOLID)) return;
  for (int i = 0; i < PATCHES; ++i) if (patches[i].left && patches[i].x == bx && patches[i].y == by && patches[i].z == bz){
    patches[i].left = PATCH_TIME;
    return;
  }
  struct Patch* p = &patches[next_patch];
  next_patch = (next_patch + 1) % PATCHES;
  p->x = bx;
  p->y = by;
  p->z = bz;
  p->left = PATCH_TIME;
}

/* On the ice of a trail one goes on as one was going. */
void lands_tick(void){
  int on = 0;
  int x = pl.x >> FIX_SHIFT;
  int y = ((pl.y + 2000) >> FIX_SHIFT) - 1;
  int z = pl.z >> FIX_SHIFT;
  for (int i = 0; i < PATCHES; ++i) if (patches[i].left){
    patches[i].left -= 1;
    on |= patches[i].x == x && patches[i].y == y && patches[i].z == z;
  }
  if (on && pl.ground && !fight_dodges()){
    pl.vx = slip_x + ((pl.vx - slip_x) >> 3);
    pl.vz = slip_z + ((pl.vz - slip_z) >> 3);
  }
  slip_x = pl.vx;
  slip_z = pl.vz;
}

void lands_draw(struct Frame* f){
  for (int i = 0; i < PATCHES; ++i){
    struct Patch* p = &patches[i];
    if (!p->left) continue;
    /* A skin of blue ice over the block; it sinks away at the end. */
    int up = p->left > 40 ? 2600 : p->left * 65;
    mob_cube(f, BLOCK_BLUE_ICE, (p->x << FIX_SHIFT) + FIX_HALF, (p->y << FIX_SHIFT) + up, (p->z << FIX_SHIFT) + FIX_HALF, 0, 0);
  }
}

void lands_clear(void){ for (int i = 0; i < PATCHES; ++i) patches[i].left = 0; }
void lands_shift(int dx, int dz){
  for (int i = 0; i < PATCHES; ++i){
    patches[i].x -= dx;
    patches[i].z -= dz;
  }
}

/* b: whether this blow has hit; c: ticks somebody has been too close; d: what it did last. */
void icehorn_turn(struct Mob* m){
  struct MobKind* k = &mob_kinds[MOB_ICEHORN];
  int far = mob_far(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int moves = fx_abs(m->vx) + fx_abs(m->vz) > 500;
  int near = !pl.lost && sb.mode != SB_CREATIVE && fx_abs(pl.y - m->y) < 4 << FIX_SHIFT;
  m->bright = (short)(m->state == MS_SIGN || m->state == IH_REARS ? 235 : 190);
  if (m->angry) mob_minds(m);
  switch (m->state){
  case MS_ROAM:
    if (m->angry){
      mob_state(m, MS_HUNT);
      break;
    }
    if (near && far < IH_LOOKS){
      /* It lifts its head and looks. */
      mob_go(m, m->yaw, 0);
      mob_turn(m, aim, 24);
      m->pose = POSE_ICEHORN_STAND;
      if (far < IH_WARN){
        mob_state(m, IH_WARNS);
        sound_at(SFX_ICE_SNORT, m->x, m->y, m->z, 200);
      }
    } else {
      mob_roam(m, 1700);
      m->pose = (short)(moves ? POSE_ICEHORN_WALK + g_ticks / 9 % 4 : POSE_ICEHORN_STAND + ((g_ticks + m->a) % 600 > 380));
    }
    break;
  case IH_WARNS:
    mob_go(m, m->yaw, 0);
    mob_turn(m, aim, 40);
    m->pose = POSE_ICEHORN_BOW;
    if (m->time % 50 == 0) sound_at(SFX_ICE_SNORT, m->x, m->y, m->z, 220);
    if (!near || far > IH_WARN * 5 / 4) mob_state(m, MS_ROAM);
    else if (far < IH_ENOUGH ? m->time > 36 : m->time > IH_PATIENCE * 3) m->angry = 1;
    if (m->angry) mob_state(m, MS_HUNT);
    break;
  case MS_HUNT:
    if (!m->hunts || far > 26 << FIX_SHIFT){
      m->angry = 0;                                                    /* one has understood */
      mob_state(m, MS_ROAM);
      break;
    }
    if (far < 5 << FIX_SHIFT){
      mob_turn(m, aim, k->turn);
      mob_go(m, m->yaw + 2048, 3800);
    } else if (far > 13 << FIX_SHIFT || !m->sees) mob_toward(m, k->speed);
    else mob_circle(m, 9 << FIX_SHIFT, 3000);
    m->pose = (short)(POSE_ICEHORN_WALK + g_ticks / 6 % 4);
    if (m->time > 46 && far < 14 << FIX_SHIFT && mob_may(m)){
      m->b = 0;
      if (m->life * 5 < k->life * 3 && !m->d){
        m->d = 1;
        m->sign = IH_REAR_TIME;
        m->goal_x = aim;
        mob_state(m, IH_REARS);
        sound_at(SFX_ICE_SNORT, m->x, m->y, m->z, 255);
      } else {
        m->d = 0;
        mob_sign(m);
        sound_at(SFX_ICE_SNORT, m->x, m->y, m->z, 255);
      }
    }
    break;
  case MS_SIGN:
    mob_go(m, m->yaw, 0);
    if (m->time < m->sign - IH_AIM) mob_turn(m, aim, 100);
    m->pose = (short)(POSE_ICEHORN_BOW + (m->time > 12));
    if (m->time % 16 == 8){
      sound_at(SFX_ICE_CRACK, m->x, m->y, m->z, 200);
      dust(m->x >> FIX_SHIFT, m->y >> FIX_SHIFT, m->z >> FIX_SHIFT, BLOCK_SNOW, 5);
    }
    if (m->time >= m->sign){
      mob_state(m, MS_BLOW);
      sound_at(SFX_ICE_RUN, m->x, m->y, m->z, 255);
    }
    break;
  case MS_BLOW: {
    int speed = fx_min(6000 + m->time * 700, IH_FAST);
    mob_turn(m, aim, m->time < 12 ? 7 : 3);
    m->vx = fx_mul(fx_cos(m->yaw), speed);
    m->vz = fx_mul(fx_sin(m->yaw), speed);
    m->pose = (short)(POSE_ICEHORN_RUN + m->time / 3 % 4);
    if (m->time % 3 == 0) ice_there(m->x, m->y, m->z);
    if (m->time % 6 == 0) spark(m->x, m->y + 20000, m->z, 0, 700, 0, 0xFEC, 24, 3);
    if (!m->b && m->time > 8) m->b = mob_touch(m, 14000, k->harm, 13500);
    int ahead = fx_mul(pl.x - m->x, fx_cos(m->yaw)) + fx_mul(pl.z - m->z, fx_sin(m->yaw));
    if (m->time > IH_RUN || m->wall || (ahead < -200000 && m->time > 20)){
      m->waits = 0;
      mob_state(m, MS_OPEN);
      if (m->wall) g_quake = fx_max(g_quake, 16);
    }
    break;
  }
  case IH_REARS:
    mob_go(m, m->yaw, 0);
    if (m->time < m->sign - 16){
      mob_turn(m, aim, 90);
      m->goal_x = m->yaw;
    }
    m->pose = (short)(POSE_ICEHORN_REAR + (m->time > 12));
    if (m->time >= m->sign){
      mob_state(m, IH_STAMPS);
      sound_at(SFX_ICE_STAMP, m->x, m->y, m->z, 255);
      g_quake = fx_max(g_quake, 30);
    }
    break;
  case IH_STAMPS: {
    /* Three rows, and nothing between them. */
    m->pose = POSE_ICEHORN_BOW + 1;
    int front = m->time * IH_ROW_PACE;
    for (int i = -1; i <= 1 && !m->b; ++i){
      int a = (m->goal_x + i * IH_FAN) & ANGLE_MASK;
      int along = fx_mul(pl.x - m->x, fx_cos(a)) + fx_mul(pl.z - m->z, fx_sin(a));
      int across = fx_mul(pl.z - m->z, fx_cos(a)) - fx_mul(pl.x - m->x, fx_sin(a));
      if (along < IH_ROW_FROM || along > IH_ROW || fx_abs(across) > IH_ROW_WIDE || fx_abs(along - front) > IH_ROW_PACE || pl.y > m->y + 90000 || pl.lost) continue;
      m->b = 1;
      if (fight_dodges()) fight_slipped();
      else if (sand_hurt(k->harm, m->x, m->z, 5000)) pl.vy = 5600;
    }
    if (m->time > 46){
      m->waits = 0;
      mob_state(m, MS_OPEN);
      m->time = 24;
    }
    break;
  }
  case MS_OPEN:
  case MS_REEL:
    m->vx -= m->vx >> 4;
    m->vz -= m->vz >> 4;
    m->pose = (short)(POSE_ICEHORN_TIRED + (m->time / 16 & 1));
    if (m->state == MS_OPEN && m->time > IH_TIRED) mob_state(m, MS_HUNT);
    break;
  }
  mob_move(m);
  if (m->state != MS_BLOW) mob_beside(m);
}

int icehorn_hit(struct Mob* m, int harm, int yaw, int how){
  if (m->state == MS_OPEN || m->state == MS_REEL || m->state == MS_ROAM || how == HOW_BLAST) return harm;
  int off = ((yaw + 2048 - m->yaw + 2048) & ANGLE_MASK) - 2048;
  return fx_abs(off) < IH_FRONT ? -1 : harm;
}

void icehorn_draw(struct Frame* f, struct Mob* m){
  if (m->state == IH_REARS) for (int i = -1; i <= 1; ++i) sign_line(f, m->x, m->y, m->z, (m->time < m->sign - 16 ? m->yaw : m->goal_x) + i * IH_FAN, IH_ROW_FROM, IH_ROW, m->time * 256 / fx_max(m->sign, 1), 0xFEB);
  if (m->state != IH_STAMPS) return;
  /* Blocks of blue ice that shoot up one after the other, and sink again. */
  int front = m->time * IH_ROW_PACE;
  for (int i = -1; i <= 1; ++i) for (int j = 0; j < 6; ++j){
    int along = IH_ROW_FROM + 20000 + j * 66000;
    int since = (front - along) / IH_ROW_PACE;
    if (since < 0 || along > IH_ROW) continue;
    int a = (m->goal_x + i * IH_FAN) & ANGLE_MASK;
    int up = since < 4 ? since * 17000 : fx_max(60000 - (since - 4) * 1900, 0);
    if (!up) continue;
    mob_cube(f, BLOCK_BLUE_ICE, m->x + fx_mul(fx_cos(a), along), m->y - FIX_ONE + up, m->z + fx_mul(fx_sin(a), along), a + j * 700 & ANGLE_MASK, 0);
  }
}

/* ---- bogmaws ----
 *
 * Among the lily pads of the mire lies one that is a little larger, and one edge of it is red. Who
 * steps near it sees it curl; then it shuts. Whoever is in it is held and chewed until they have
 * struck their way out. At somebody out of reach it throws its tongue. It shuts just as gladly on
 * a block that one puts on it: then it has its mouth full, and can do nothing. */

#define BM_CHEWS MS_OWN              /* the player is in it */
#define BM_TONGUE 9                  /* the sign for the tongue */
#define BM_LICKS 10
#define BM_FULL 11
#define BM_NEAR 150000               /* 2.3 blocks: it curls */
#define BM_CATCH 88000               /* 1.35: who is in there when it shuts is caught */
#define BM_LONG 370000               /* its tongue: 5.6 blocks */
#define BM_TONGUE_WIDE 42000
#define BM_TONGUE_TIME 46
#define BM_BLOWS 3                   /* so many of one's own set one free */
#define BM_SHUT 80
#define BM_FULL_TIME 260

/* b: blows it has had while it chews; c: the block it has swallowed; goal_x: where its tongue goes. */
void bogmaw_turn(struct Mob* m){
  int far = mob_far(m);
  int aim = mob_angle(m, pl.x, pl.z);
  int x = m->x >> FIX_SHIFT;
  int y = (m->y + 9000) >> FIX_SHIFT;
  int z = m->z >> FIX_SHIFT;
  int prey = !pl.lost && pl.y - m->y < 2 * FIX_ONE && m->y - pl.y < 2 * FIX_ONE && (sb.mode != SB_CREATIVE || m->angry);
  m->vx = 0;
  m->vy = 0;
  m->vz = 0;
  if (((g_ticks + m->me) & 7) == 0) m->sees = (short)(prey && far < 12 << FIX_SHIFT);
  m->hunts = (short)(prey && far < 8 << FIX_SHIFT);
  /* Somebody has put something on it. */
  int on = world_get(x, y, z);
  if (on != BLOCK_AIR && on != BLOCK_LILYPAD && !(g_blocks[on].flags & BF_LIQUID) && m->state != BM_CHEWS && m->state != BM_FULL){
    set_block(x, y, z, BLOCK_AIR);
    m->c = on;
    m->waits = 0;
    mob_state(m, BM_FULL);
    sound_at(SFX_BOG_SNAP, m->x, m->y, m->z, 250);
    sound_at(SFX_PLACE_SOFT + hand_voice(on), m->x, m->y, m->z, 200);
  }
  switch (m->state){
  case MS_ROAM:
  case MS_HUNT:
    m->pose = POSE_BOGMAW_FLAT;
    if (!prey) break;
    if (far < BM_NEAR && m->time > 30){
      m->waits = 0;
      mob_sign(m);
      sound_at(SFX_BOG_CURLS, m->x, m->y, m->z, 240);
    } else if (m->angry && far < BM_LONG && m->time > 26 && mob_may(m)){
      m->sign = BM_TONGUE_TIME;
      mob_state(m, BM_TONGUE);
      sound_at(SFX_BOG_CURLS, m->x, m->y, m->z, 255);
    } else if (!m->angry && far < 3 << FIX_SHIFT) m->angry = 1;
    break;
  case MS_SIGN:
    m->pose = (short)(POSE_BOGMAW_CURLS + fx_min(m->time * 3 / m->sign, 2));
    if (m->time < m->sign) break;
    sound_at(SFX_BOG_SNAP, m->x, m->y, m->z, 255);
    mob_state(m, MS_BLOW);
    if (far < BM_CATCH && prey){
      if (fight_dodges()) fight_slipped();
      else if (sand_hurt(mob_kinds[MOB_BOGMAW].harm, m->x, m->z, 0)){
        m->b = 0;
        mob_state(m, BM_CHEWS);
      }
    }
    break;
  case MS_BLOW:
    m->pose = POSE_BOGMAW_SHUT;
    if (m->time > 8) mob_state(m, MS_OPEN);
    break;
  case BM_CHEWS:
    /* One is in there, and it goes up and down. */
    m->pose = (short)(POSE_BOGMAW_SHUT + (m->time / 9 & 1));
    pl.x += (m->x - pl.x) >> 2;
    pl.z += (m->z - pl.z) >> 2;
    pl.vx = 0;
    pl.vz = 0;
    pl.vy = fx_min(pl.vy, 0);
    if (m->time % 40 == 39){
      pl.safe = 0;
      sand_hurt(1, m->x, m->z, 0);
      sound_at(SFX_BOG_CURLS, m->x, m->y, m->z, 200);
    }
    if (m->b >= BM_BLOWS || m->time > 200 || pl.lost){
      pl.vy = 6000;
      pl.vx = fx_mul(fx_cos(pl.yaw >> 4), -7000);
      pl.vz = fx_mul(fx_sin(pl.yaw >> 4), -7000);
      pl.ground = 0;
      pl.safe = 50;
      m->waits = 0;
      mob_state(m, MS_OPEN);
      sound_at(SFX_PUFF_BURST, m->x, m->y, m->z, 200);
    }
    break;
  case BM_TONGUE:
    if (m->time < m->sign - 12) m->goal_x = aim;
    m->pose = (short)(POSE_BOGMAW_CURLS + (m->time / 6 & 1));
    if (m->time >= m->sign){
      m->d = 0;
      mob_state(m, BM_LICKS);
      sound_at(SFX_SWISH_HEAVY, m->x, m->y, m->z, 250);
    }
    break;
  case BM_LICKS: {
    m->pose = POSE_BOGMAW_CURLS + 2;
    int out = fx_min(m->time * 46000, BM_LONG);
    int along = fx_mul(pl.x - m->x, fx_cos(m->goal_x)) + fx_mul(pl.z - m->z, fx_sin(m->goal_x));
    int across = fx_mul(pl.z - m->z, fx_cos(m->goal_x)) - fx_mul(pl.x - m->x, fx_sin(m->goal_x));
    if (!m->d && m->time < 12 && prey && along > 0 && along < out + 20000 && fx_abs(across) < BM_TONGUE_WIDE){
      m->d = 1;
      if (fight_dodges()) fight_slipped();
      else if (sand_hurt(2, m->x, m->z, 0)) m->d = 2;
    }
    /* It has them, and draws them in; the next moment one may still get away. */
    if (m->d == 2 && far > 110000){
      pl.vx = -fx_mul(fx_cos(m->goal_x), 11000);
      pl.vz = -fx_mul(fx_sin(m->goal_x), 11000);
    }
    if (m->time > (m->d == 2 ? 26 : 34)) mob_state(m, m->d == 2 ? MS_HUNT : MS_OPEN);
    if (m->state == MS_HUNT) m->time = 31;
    break;
  }
  case BM_FULL:
    m->pose = (short)(POSE_BOGMAW_FULL + (m->time / 16 & 1));
    if (m->time < BM_FULL_TIME) break;
    loot(m->x, m->y + 40000, m->z, m->c, 1);
    m->c = 0;
    mob_state(m, MS_HUNT);
    break;
  case MS_OPEN:
  case MS_REEL:
    m->pose = (short)(m->time < 40 ? POSE_BOGMAW_SHUT : POSE_BOGMAW_FULL + (m->time / 12 & 1));
    m->waits = 0;
    if (m->state == MS_OPEN && m->time > BM_SHUT) mob_state(m, MS_HUNT);
    break;
  }
}

int bogmaw_hit(struct Mob* m, int harm, int how){
  if (m->state == BM_CHEWS) m->b += 1;
  if (m->state == BM_FULL) return harm * 2;
  /* Flat on the water there is little to hit. */
  if (m->state == MS_ROAM || m->state == MS_HUNT || m->state == BM_TONGUE) return how == HOW_FIRE ? harm : fx_max(harm / 4, 1);
  return harm;
}

void bogmaw_draw(struct Frame* f, struct Mob* m){
  int y = m->y + 12000;
  if (m->state == BM_TONGUE) sign_line(f, m->x, m->y, m->z, m->goal_x, 60000, BM_LONG, m->time * 256 / fx_max(m->sign, 1), 0x55F);
  if (m->state != BM_LICKS) return;
  int out = m->time < 9 ? m->time * 46000 : fx_max((34 - m->time) * 15000, 0);
  out = fx_min(out, BM_LONG);
  for (int far = 20000; far < out; far += 16000) mob_spot(f, m->x + fx_mul(fx_cos(m->goal_x), far), y + (fx_sin((far >> 6) + g_ticks * 200 & ANGLE_MASK) >> 5), m->z + fx_mul(fx_sin(m->goal_x), far), far > out - 40000 ? 6 : 4, far > out - 40000 ? 0x77F : 0x33C, 0);
}
