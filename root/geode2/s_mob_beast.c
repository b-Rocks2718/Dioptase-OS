/* The peaceful ones (s_mob.h): grazers, striders, mossbacks, deer, birds, fish.
 *
 * They make the land a place where somebody lives. They come in groups, far off or behind a
 * hill, and stay as long as the player is somewhere near. What one can do with them is done
 * with E: brush a grazer (fibre), pick the garden of a mossback, give a strider berries. A
 * strider that has had three carries whoever wants to ride. Who strikes one of a herd sees all
 * of it run. */
#include "s_mob.h"

#define BS_FLEES MS_OWN
#define BS_HIDES 9                   /* a mossback in its shell */
#define BS_RIDDEN 10
#define FULL_AGAIN 7200              /* ticks until wool and garden have grown again */
#define BERRIES 3
#define RIDE_SPEED 13100             /* 12 blocks a second, as fast as a ship */
#define RIDE_WALK 6500
#define RIDE_JUMP 8400               /* over two blocks */
#define SEAT 86000                   /* the height at which one sits: its head stays in the picture */
#define HERD_FAR (9 << FIX_SHIFT)

/* a: how it differs from the others, and for a herd the way it goes; b: ticks until it has wool,
 * a garden again; c: berries it has had, or 100: it is tame; d: its group. */

static int ridden = -1;              /* the strider under the player, or -1 */

/* waits: for a tame strider 1 + its place among those that the world remembers. */
#define WHISTLE_AFTER 26             /* ticks E is held, with nothing there that answers */
#define STEED_NEAR (26 << FIX_SHIFT) /* so near it only has to come running */
static int held_for;

void beast_kinds(void){
  static struct MobKind rows[6] = {
    /* grazer */ {MODEL_GRAZER, 10, 0, 0, 30000, 70000, 1500, 40, 200, MF_PEACE, 0, SFX_STEP_LEAVES},
    /* strider */ {MODEL_STRIDER, 18, 0, 0, 24000, 110000, 2600, 50, 120, MF_PEACE, 0, SFX_CLERK_CHIRP},
    /* mossback */ {MODEL_MOSSBACK, 30, 0, 0, 46000, 60000, 700, 14, 20, MF_PEACE, 0, SFX_DIG_STONE},
    /* deer */ {MODEL_LEAF_DEER, 8, 0, 0, 24000, 80000, 2400, 60, 200, MF_PEACE | MF_LIGHT, 0, SFX_STEP_LEAVES},
    /* bird */ {MODEL_WHITE_BIRD, 2, 0, 0, 12000, 20000, 6000, 90, 256, MF_PEACE | MF_FLIES | MF_LIGHT, 0, SFX_CLERK_CHIRP},
    /* fish */ {MODEL_FISH, 2, 0, 0, 12000, 18000, 2200, 60, 200, MF_PEACE | MF_FLIES, 0, SFX_SWIM}};
  for (int i = 0; i < 6; ++i) mob_kinds[MOB_GRAZER + i] = rows[i];
}

/* All of its group run away from a place. */
static void herd_flees(struct Mob* m){
  for (int i = 0; i < MOBS; ++i){
    struct Mob* o = &mobs[i];
    if (o->kind != m->kind || o->d != m->d || o->state == BS_RIDDEN || o->state == MS_DIES) continue;
    if (mob_far(o) > 24 << FIX_SHIFT) continue;
    o->goal_x = (mob_angle(o, pl.x, pl.z) + 2048 + mob_random(500) - 250) & ANGLE_MASK;
    mob_state(o, BS_FLEES);
  }
}

/* The middle of its group, if it has got too far from it: 1, and the angle there. */
static int astray(struct Mob* m, int* yaw){
  int x = 0;
  int z = 0;
  int n = 0;
  for (int i = 0; i < MOBS; ++i) if (mobs[i].kind == m->kind && mobs[i].d == m->d && i != m->me){
    x += (mobs[i].x - m->x) >> 4;
    z += (mobs[i].z - m->z) >> 4;
    n += 1;
  }
  if (!n) return 0;
  x /= n;
  z /= n;
  if (fx_near_hypot(x, z) < HERD_FAR >> 4) return 0;
  *yaw = fx_atan2(z, x) & ANGLE_MASK;
  return 1;
}

/* Runs for some seconds; round what is in the way. */
static void flees(struct Mob* m, int speed){
  if (m->wall) m->goal_x = (m->goal_x + 700 + mob_random(700)) & ANGLE_MASK;
  mob_turn(m, m->goal_x, 90);
  mob_go(m, m->yaw, speed);
  if (m->time > 200 && mob_far(m) > 14 << FIX_SHIFT) mob_state(m, MS_ROAM);
  if (m->time > 420) mob_state(m, MS_ROAM);
}

/* ---- on four legs ---- */

static void grazer_turn(struct Mob* m){
  int shorn = m->b > 0;
  int moves = fx_abs(m->vx) + fx_abs(m->vz) > 400;
  int yaw;
  if (m->state == BS_FLEES) flees(m, 5400);
  else {
    if (m->time % 200 == 1 && astray(m, &yaw)) m->goal_x = yaw;
    mob_roam(m, 1300);
  }
  if (shorn) m->pose = (short)(POSE_GRAZER_SHORN + (moves ? g_ticks / 7 % 4 : (g_ticks + m->a) % 500 < 300 ? 2 : 0));
  else if (moves) m->pose = (short)(POSE_GRAZER_WALK + g_ticks / (m->state == BS_FLEES ? 4 : 9) % 4);
  else m->pose = (short)((g_ticks + m->a) % 500 < 330 ? POSE_GRAZER_GRAZE + ((g_ticks + m->a) / 16 & 1) : POSE_GRAZER_STAND);
  if ((g_ticks + m->a * 3) % 900 == 0) sound_at(SFX_PUFF_CROSS, m->x, m->y, m->z, 110);
}

static void deer_turn(struct Mob* m){
  int moves = fx_abs(m->vx) + fx_abs(m->vz) > 500;
  int far = mob_far(m);
  /* Whoever treads softly gets close. */
  if (m->state != BS_FLEES && far < (pl.soft ? 4 : 11) << FIX_SHIFT && !pl.lost && ((g_ticks + m->me) & 7) == 0) herd_flees(m);
  if (m->state == BS_FLEES){
    flees(m, 8200);
    if (m->ground && m->time % 34 == 0) m->vy = 3800;
  } else mob_roam(m, 2000);
  if (m->state == BS_FLEES) m->pose = (short)(POSE_LEAF_DEER_WALK + g_ticks / 3 % POSES_LEAF_DEER_WALK);
  else if (moves) m->pose = (short)(POSE_LEAF_DEER_WALK + g_ticks / 7 % POSES_LEAF_DEER_WALK);
  else m->pose = (short)(POSE_LEAF_DEER_GRAZE + g_ticks / 30 % POSES_LEAF_DEER_GRAZE);
}

static void mossback_turn(struct Mob* m){
  int moves = fx_abs(m->vx) + fx_abs(m->vz) > 150;
  if (m->state == BS_HIDES){
    mob_go(m, m->yaw, 0);
    m->pose = POSE_MOSSBACK_HIDDEN;
    if (m->time > 420) mob_state(m, MS_ROAM);
    return;
  }
  mob_roam(m, mob_kinds[MOB_MOSSBACK].speed);
  m->pose = (short)((m->b > 0 ? POSE_MOSSBACK_BARE : POSE_MOSSBACK_WALK) + (moves ? g_ticks / 16 % 4 : 0));
}

/* ---- in the air and in the water ---- */

static void bird_turn(struct Mob* m){
  int far = mob_far(m);
  if (m->state == MS_ROAM){
    /* On the ground: it hops about and picks. */
    m->knock = 2;
    if (m->ground){
      m->vx -= m->vx >> 2;
      m->vz -= m->vz >> 2;
      if ((g_ticks + m->a) % 70 == 0){
        m->yaw = mob_random(ANGLE_COUNT);
        m->vx = fx_cos(m->yaw) >> 5;
        m->vz = fx_sin(m->yaw) >> 5;
        m->vy = 1400;
      }
    }
    m->pose = (short)(POSE_WHITE_BIRD_PERCH + ((g_ticks + m->a) / 20 & 1));
    if (far < (pl.soft ? 3 : 7) << FIX_SHIFT && !pl.lost){
      herd_flees(m);
      sound_at(SFX_MOTH_WING, m->x, m->y, m->z, 150);
    }
    return;
  }
  /* Up and away, and down again somewhere else. */
  m->knock = 0;
  mob_turn(m, m->goal_x, 30);
  if (m->wall) m->goal_x = (m->goal_x + 1000) & ANGLE_MASK;
  mob_go(m, m->yaw, 7000);
  m->vy += ((m->time < 160 ? 2600 : m->time < 420 ? 0 : -1500) - m->vy) >> 4;
  m->pose = (short)(POSE_WHITE_BIRD_FLY + g_ticks / 4 % 4);
  if (m->time > 420 && m->ground) mob_state(m, MS_ROAM);
  if (m->time > 1500) mob_free(m);
}

static int wet(int x, int y, int z){ return g_blocks[world_get(x >> FIX_SHIFT, y >> FIX_SHIFT, z >> FIX_SHIFT)].flags & BF_LIQUID; }

static void fish_turn(struct Mob* m){
  int ahead_x = m->x + fx_cos(m->yaw);
  int ahead_z = m->z + fx_sin(m->yaw);
  int hurry = m->state == BS_FLEES || (pl.wet && mob_far3(m) < 4 << FIX_SHIFT);
  if (!wet(m->x, m->y, m->z)){
    /* Out of the water it jumps about, and does not for long. */
    m->knock = 2;
    if (m->ground && m->time % 16 == 0) m->vy = 2200;
    if (++m->c > 260) m->life = 0;
    if (m->life <= 0) mob_state(m, MS_DIES);
    return;
  }
  m->c = 0;
  if (!wet(ahead_x, m->y, ahead_z) || m->wall) m->goal_x = (m->yaw + 1200 + mob_random(900)) & ANGLE_MASK;
  else if ((g_ticks + m->a) % 160 == 0) m->goal_x = (m->goal_x + mob_random(1200) - 600) & ANGLE_MASK;
  mob_turn(m, m->goal_x, hurry ? 110 : 40);
  mob_go(m, m->yaw, hurry ? 5200 : 1700);
  int want = wet(m->x, m->y + FIX_ONE, m->z) ? fx_sin((g_ticks * 16 + m->a * 4) & ANGLE_MASK) >> 7 : -700;
  m->vy += (want - m->vy) >> 3;
  m->pose = (short)(POSE_FISH_SWIM + g_ticks / (hurry ? 3 : 8) % 4);
  if (m->state == BS_FLEES && m->time > 120) mob_state(m, MS_ROAM);
}

/* ---- striders ---- */

static void strider_turn(struct Mob* m){
  int moves = fx_near_hypot(m->vx, m->vz);
  int tame = m->c >= BERRIES;
  if (m->state == BS_FLEES && !tame) flees(m, 9000);
  else if (tame){
    /* It stays about where one has left it, and comes when it is far. */
    if (m->round > 0 && mob_far(m) > 170000){
      m->round -= 1;
      m->sees = m->round & 32;                                         /* now straight, now round what is in the way */
      int left = m->round;
      mob_toward(m, 8600);
      m->round = (short)left;
    } else if (mob_far(m) > 10 << FIX_SHIFT && mob_far(m) < 30 << FIX_SHIFT) mob_toward(m, 5200);
    else if (mob_far(m) < 5 << FIX_SHIFT){
      mob_turn(m, mob_angle(m, pl.x, pl.z), 20);
      mob_go(m, m->yaw, 0);
    } else mob_roam(m, 1500);
  } else {
    /* With berries in the hand one is worth a visit. */
    struct Stack* s = pack_hand();
    int wants = s->count && s->item == ITEM_BERRY && mob_far(m) < 9 << FIX_SHIFT;
    if (wants && mob_far(m) > 130000){
      mob_turn(m, mob_angle(m, pl.x, pl.z), 40);
      mob_go(m, m->yaw, 2600);
    } else if (wants) mob_go(m, m->yaw, 0);
    else mob_roam(m, mob_kinds[MOB_STRIDER].speed);
  }
  if (moves > 5000) m->pose = (short)(POSE_STRIDER_RUN + g_ticks / 4 % 6);
  else if (moves > 500) m->pose = (short)(POSE_STRIDER_WALK + g_ticks / 6 % 6);
  else m->pose = (short)((g_ticks + m->a) % 420 < 120 ? POSE_STRIDER_PECK + ((g_ticks + m->a) / 14 & 1) : POSE_STRIDER_STAND + ((g_ticks + m->a) / 40 & 1));
}

static void dismount(void){
  if (ridden < 0) return;
  struct Mob* m = &mobs[ridden];
  ridden = -1;
  if (m->kind != MOB_STRIDER) return;
  mob_state(m, MS_ROAM);
  /* Beside it, on whichever side there is room. */
  for (int i = 0; i < 8; ++i){
    int a = (m->yaw + 1024 + i * 512) & ANGLE_MASK;
    int x = m->x + fx_cos(a);
    int z = m->z + fx_sin(a);
    if (!body_fits(x, m->y + 2000, z, BODY_HALF, BODY_HEIGHT)) continue;
    pl.x = x;
    pl.y = m->y + 2000;
    pl.z = z;
    break;
  }
  pl.vy = 0;
}

int beast_ride(struct Input* in){
  steeds_tick(in);
  if (ridden < 0) return 0;
  struct Mob* m = &mobs[ridden];
  if (m->kind == MOB_HOOKSAIL){
    /* Hanging from a hook; E or a jump lets go. */
    if ((in->pressed & (IN_USE | IN_JUMP)) || !sail_carries(m)){
      in->pressed &= ~IN_USE;
      sail_let_go(m);
      ridden = -1;
      pl.vx = m->vx;
      pl.vy = 1500;
      pl.vz = m->vz;
      return 1;
    }
    pl.vx = 0;
    pl.vy = 0;
    pl.vz = 0;
    pl.ground = 1;                                                     /* so that it is no fall */
    pl.air = 0;
    pl.stride = 0;
    pl.eye = EYE_HEIGHT;
    return 1;
  }
  if (m->kind != MOB_STRIDER || m->state != BS_RIDDEN || pl.lost || (in->pressed & IN_USE)){
    in->pressed &= ~IN_USE;
    dismount();
    return 1;
  }
  int ahead = ((in->held & IN_FORWARD) != 0) - ((in->held & IN_BACK) != 0);
  int aside = ((in->held & IN_RIGHT) != 0) - ((in->held & IN_LEFT) != 0);
  int speed = ahead > 0 ? (in->held & IN_RUN ? RIDE_SPEED : RIDE_WALK) : ahead < 0 ? -2600 : 0;
  int look = pl.yaw >> 4;
  /* It turns after the look, the faster it runs the wider. */
  mob_turn(m, look + aside * 300, 64 - fx_near_hypot(m->vx, m->vz) / 420);
  int wish_x = fx_mul(fx_cos(m->yaw), speed);
  int wish_z = fx_mul(fx_sin(m->yaw), speed);
  m->vx += (wish_x - m->vx) >> 4;
  m->vz += (wish_z - m->vz) >> 4;
  if ((in->held & IN_JUMP) && m->ground){
    m->vy = RIDE_JUMP;
    m->ground = 0;
    audio_effect(SFX_JUMP, 120);
  }
  m->knock = 0;
  mob_move(m);
  int moves = fx_near_hypot(m->vx, m->vz);
  m->pose = (short)(moves > 7000 ? POSE_STRIDER_RUN + g_ticks / 3 % 6 : moves > 500 ? POSE_STRIDER_WALK + g_ticks / 5 % 6 : POSE_STRIDER_STAND);
  if (m->ground && moves > 2000 && g_ticks % (moves > 7000 ? 12 : 22) == 0) audio_effect(SFX_STEP_SOIL, 90);
  if (!body_fits(m->x, m->y + SEAT, m->z, BODY_HALF, BODY_HEIGHT)){
    dismount();
    return 1;
  }
  pl.x = m->x;
  pl.y = m->y + SEAT;
  pl.z = m->z;
  pl.vx = 0;
  pl.vy = 0;
  pl.vz = 0;
  pl.ground = 1;
  pl.air = 0;
  pl.stride = 0;
  pl.eye = EYE_HEIGHT;                                                 /* walking has taken it for a step down */
  return 1;
}

int beast_riding(void){ return ridden >= 0; }

/* ---- those that belong to somebody ---- */

/* A strider has become tame: it gets a place, that of the one that is farthest off if both are
 * taken. */
static void remember(struct Mob* m){
  int at = 0;
  int most = -1;
  for (int i = 0; i < STEEDS; ++i){
    struct Where* w = &sb.steeds[i];
    int far = !w->y || w->realm != win_realm ? 1 << 28 : fx_near_hypot(w->X - win_x - (pl.x >> FIX_SHIFT), w->Z - win_z - (pl.z >> FIX_SHIFT));
    if (!w->y) far += 1;
    if (far <= most) continue;
    most = far;
    at = i;
  }
  for (int i = 0; i < MOBS; ++i) if (mobs[i].kind == MOB_STRIDER && mobs[i].waits == at + 1) mobs[i].waits = 0;
  m->waits = (short)(at + 1);
  where_is(&sb.steeds[at], m->x >> FIX_SHIFT, fx_max(m->y >> FIX_SHIFT, 1), m->z >> FIX_SHIFT);
}

static struct Mob* steed_there(int i){
  for (int k = 0; k < MOBS; ++k) if (mobs[k].kind == MOB_STRIDER && mobs[k].waits == i + 1) return &mobs[k];
  return NULL;
}

/* It stands there again, tame as it was. */
static struct Mob* steed_back(int i, int x, int y, int z){
  int at = mob_new(MOB_STRIDER, (x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF);
  if (at < 0) return NULL;
  mobs[at].c = BERRIES;
  mobs[at].waits = (short)(i + 1);
  return &mobs[at];
}

/* A whistle: the nearest one comes, from wherever it is, out of a place that one does not see. */
static void whistle(void){
  int which = -1;
  int least = 1 << 29;
  audio_effect(SFX_WHISTLE, 220);
  noise(pl.x, pl.y, pl.z, 120);
  for (int i = 0; i < STEEDS; ++i){
    struct Where* w = &sb.steeds[i];
    struct Mob* m = steed_there(i);
    int far = m ? mob_far(m) >> FIX_SHIFT : w->realm == win_realm ? fx_near_hypot(w->X - win_x - (pl.x >> FIX_SHIFT), w->Z - win_z - (pl.z >> FIX_SHIFT)) : 1 << 28;
    if (!w->y || far >= least) continue;
    least = far;
    which = i;
  }
  if (which < 0) return;
  struct Mob* m = steed_there(which);
  if (!m || mob_far(m) > STEED_NEAR){
    /* From behind, or from where a wall hides it. */
    for (int k = 0; k < 24; ++k){
      int a = (pl.yaw >> 4) + 2048 + (k & 1 ? k : -k) * 80;
      int far = 13 + k % 5 * 2;
      int x = (pl.x >> FIX_SHIFT) + (fx_cos(a & ANGLE_MASK) * far >> FIX_SHIFT);
      int z = (pl.z >> FIX_SHIFT) + (fx_sin(a & ANGLE_MASK) * far >> FIX_SHIFT);
      int y = (pl.y >> FIX_SHIFT) + 7;
      while (y > (pl.y >> FIX_SHIFT) - 7 && !(g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID)) y -= 1;
      if (!(g_blocks[world_get(x, y - 1, z)].flags & BF_SOLID) || !body_fits((x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, mob_kinds[MOB_STRIDER].half, mob_kinds[MOB_STRIDER].height)) continue;
      if (m) mob_free(m);
      m = steed_back(which, x, y, z);
      break;
    }
  }
  if (m) m->round = 400;                                               /* it comes all the way to one's hand */
}

void steeds_tick(struct Input* in){
  /* E held in the open, where nothing answers. */
  int free = !pl.aim && !pl.lost && ridden < 0 && !thing_near;
  held_for = (in->held & IN_USE) && (free || held_for) ? held_for + 1 : 0;
  if (held_for == WHISTLE_AFTER && free) whistle();
  if (g_ticks % 30) return;
  for (int i = 0; i < STEEDS; ++i){
    struct Where* w = &sb.steeds[i];
    int x;
    int y;
    int z;
    if (!w->y) continue;
    struct Mob* m = steed_there(i);
    if (m){
      where_is(w, m->x >> FIX_SHIFT, fx_max(m->y >> FIX_SHIFT, 1), m->z >> FIX_SHIFT);
      continue;
    }
    /* Its place has come back into the window. */
    if (!where_at(w, &x, &y, &z) || fx_near_hypot((x << FIX_SHIFT) - pl.x, (z << FIX_SHIFT) - pl.z) > 70 << FIX_SHIFT) continue;
    for (int k = 0; k < 6 && !body_fits((x << FIX_SHIFT) + FIX_HALF, y << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF, mob_kinds[MOB_STRIDER].half, mob_kinds[MOB_STRIDER].height); ++k) y += 1;
    steed_back(i, x, y, z);
  }
}

/* ---- E ---- */

/* The one the player looks at, within three blocks and nearer than any wall. */
static struct Mob* before_one(void){
  struct Mob* best = NULL;
  int least = 260000;                  /* four blocks */
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || !(mob_kinds[m->kind].flags & MF_PEACE) || m->state == MS_DIES) continue;
    int far = mob_far(m) - mob_kinds[m->kind].half;
    if (far > least || fx_abs(m->y - pl.y) > 2 * FIX_ONE) continue;
    int off = ((mob_angle(m, pl.x, pl.z) + 2048 - (pl.yaw >> 4) + 2048) & ANGLE_MASK) - 2048;
    if (fx_abs(off) > 420) continue;
    least = far;
    best = m;
  }
  return best;
}

int beast_use(void){
  int sail = ridden < 0 ? sail_near() : -1;
  if (sail >= 0){
    ridden = sail;
    sail_taken(&mobs[sail]);
    return 1;
  }
  struct Mob* m = before_one();
  if (!m) return 0;
  int y = m->y + mob_kinds[m->kind].height;
  if (m->kind == MOB_GRAZER){
    if (m->b > 0) return 1;
    m->b = FULL_AGAIN;
    mob_leaves(m, ITEM_FIBRE, 2, 4, 256);
    spark_burst(m->x, y, m->z, 0xBDE, 14, 2600, 0);
    audio_effect(SFX_BREAK_SOFT, 130);
    return 1;
  }
  if (m->kind == MOB_MOSSBACK){
    if (m->b > 0 || m->state == BS_HIDES) return 1;
    m->b = FULL_AGAIN;
    mob_leaves(m, ITEM_BERRY, 2, 4, 256);
    mob_leaves(m, BLOCK_TOADSTOOL, 1, 1, 200);
    mob_leaves(m, BLOCK_FLOWERS, 1, 2, 200);
    audio_effect(SFX_BREAK_SOFT, 130);
    return 1;
  }
  if (m->kind != MOB_STRIDER) return 0;
  if (m->c < BERRIES){
    if (pack_hand()->item != ITEM_BERRY || !pack_take(ITEM_BERRY, 1)) return 1;
    m->c += 1;
    /* A light for each berry it has had: who sees them knows how many it wants. */
    for (int i = 0; i < BERRIES; ++i) spark(m->x + (i - 1) * 16000, y + 44000, m->z, 0, 260, 0, i < m->c ? 0x59F : 0x555, 60, 4);
    audio_effect(SFX_DROP_0 + m->c, 150);
    if (m->c == BERRIES){
      audio_effect(SFX_LAMP_ON, 160);
      remember(m);
    }
    return 1;
  }
  ridden = m->me;
  mob_state(m, BS_RIDDEN);
  audio_effect(SFX_STEP_LEAVES, 150);
  return 1;
}

/* ---- all of them ---- */

void beast_turn(struct Mob* m){
  if (m->b > 0) m->b -= 1;
  if (m->state == BS_RIDDEN){
    if (ridden != m->me) mob_state(m, MS_ROAM);
    return;                                                            /* beast_ride moves it */
  }
  switch (m->kind){
  case MOB_GRAZER: grazer_turn(m); break;
  case MOB_STRIDER: strider_turn(m); break;
  case MOB_MOSSBACK: mossback_turn(m); break;
  case MOB_DEER: deer_turn(m); break;
  case MOB_BIRD: bird_turn(m); break;
  case MOB_FISH: fish_turn(m); break;
  }
  if (!m->kind || m->state == MS_DIES) return;
  mob_move(m);
  mob_beside(m);
}

int beast_hit(struct Mob* m, int harm){
  if (m->kind == MOB_MOSSBACK){
    int hidden = m->state == BS_HIDES;
    mob_state(m, BS_HIDES);
    return hidden ? -1 : fx_max(harm / 3, 1);
  }
  if (m->c < BERRIES || m->kind != MOB_STRIDER) herd_flees(m);
  return harm;
}

void beast_leaves(struct Mob* m){
  if (m->kind == MOB_GRAZER){
    mob_leaves(m, ITEM_MEAT, 1, 3, 256);
    mob_leaves(m, ITEM_HIDE, 1, 2, 256);
  } else if (m->kind == MOB_DEER){
    mob_leaves(m, ITEM_MEAT, 1, 2, 256);
    mob_leaves(m, ITEM_HIDE, 1, 1, 200);
  } else if (m->kind == MOB_STRIDER){
    if (m->waits) sb.steeds[m->waits - 1].y = 0;
    mob_leaves(m, ITEM_FEATHER, 2, 5, 256);
    mob_leaves(m, ITEM_MEAT, 1, 2, 200);
  } else if (m->kind == MOB_BIRD) mob_leaves(m, ITEM_FEATHER, 1, 2, 256);
  else if (m->kind == MOB_FISH) mob_leaves(m, ITEM_FISH, 1, 1, 256);
  else if (m->kind == MOB_MOSSBACK) mob_leaves(m, ITEM_PLATE, 1, 3, 256);
}

/* ---- where they live ---- */

#define BEASTS 16                    /* about at one time */
struct Home {
  unsigned char kind;
  unsigned char least;
  unsigned char most;
  unsigned char weight;
  int lands;                         /* bit BIOME_* */
};
#define HOMES 9
/* Meadow 0, broadwood 1, pinefell 2, white crown 3, dunes 4, redsteps 5, capwood 6, mire 7,
 * shardlands 8, ashlands 9, blossom 10, shallows 11, deep 12, beach 13. */
static struct Home homes[HOMES] = {
  {MOB_GRAZER, 3, 5, 30, 0x40D}, {MOB_STRIDER, 1, 3, 14, 0x431}, {MOB_STRIDER, 1, 2, 6, 0x001}, {MOB_MOSSBACK, 1, 1, 12, 0x4C3},
  {MOB_DEER, 2, 4, 20, 0x446}, {MOB_BIRD, 3, 6, 18, 0x2C93}, {MOB_BIRD, 2, 4, 8, 0x130}, {MOB_FISH, 3, 6, 40, 0x3880}, {MOB_FISH, 2, 4, 14, 0x403}};
static int next_herd;
static int filled;                   /* how often one has looked round since the land came up */
static int welcomed;                 /* herds that stand before the eyes of whoever begins */

/* A place for one of a kind in a column, or -1. */
static int home_floor(int kind, int x, int z){
  if (x < 2 || z < 2 || x >= WORLD_W - 2 || z >= WORLD_W - 2 || !win_ready(x, z)) return -1;
  int y = fx_clamp(terra_height(win_x + x, win_z + z) + 3, 6, WORLD_H - 6);
  for (int k = 0; k < 8 && y > 4; ++k, --y){
    int below = world_get(x, y - 1, z);
    int here = world_get(x, y, z);
    if (kind == MOB_FISH){
      if (here == BLOCK_WATER && below == BLOCK_WATER) return y - 1;
      continue;
    }
    if (!(g_blocks[below].flags & BF_SOLID)) continue;
    if ((g_blocks[here].flags & (BF_SOLID | BF_LIQUID)) || (g_blocks[world_get(x, y + 1, z)].flags & BF_SOLID)) return -1;
    return g_blocks[below].dig == DIG_SOFT || below == BLOCK_SAND || below == BLOCK_DUNE ? y : -1;
  }
  return -1;
}

/* So many of a kind come together around a column. */
static void herd(int kind, int many, int x, int z){
  next_herd += 1;
  for (int i = 0; i < many; ++i){
    int bx = x + (i ? mob_random(9) - 4 : 0);
    int bz = z + (i ? mob_random(9) - 4 : 0);
    int by = home_floor(kind, bx, bz);
    if (by < 0) continue;
    int at = mob_new(kind, (bx << FIX_SHIFT) + FIX_HALF, by << FIX_SHIFT, (bz << FIX_SHIFT) + FIX_HALF);
    if (at < 0) return;
    mobs[at].d = next_herd;
    mobs[at].goal_x = mobs[at].yaw;
    mobs[at].time = 1 + mob_random(190);
  }
}

/* Where a new world begins some animals are in sight at once: a herd on the grass ahead, and birds
 * or something larger beside it. */
#define WELCOMES 3
static void welcome(void){
  static unsigned char who[WELCOMES] = {MOB_GRAZER, MOB_BIRD, MOB_STRIDER};
  if (welcomed >= WELCOMES || sb.ticks % 3) return;
  int kind = who[welcomed];
  for (int k = 0; k < 8; ++k){
    int a = ((pl.yaw >> 4) + mob_random(900) - 450) & ANGLE_MASK;
    int far = (kind == MOB_BIRD ? 9 : 13) + mob_random(12);
    int x = (pl.x >> FIX_SHIFT) + (fx_cos(a) * far >> FIX_SHIFT);
    int z = (pl.z >> FIX_SHIFT) + (fx_sin(a) * far >> FIX_SHIFT);
    int y = home_floor(kind, x, z);
    if (y < 0 || !mob_clear_line(pl.x, pl.y + pl.eye, pl.z, (x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + 50000, (z << FIX_SHIFT) + FIX_HALF)) continue;
    herd(kind, kind == MOB_STRIDER ? 1 : 4, x, z);
    welcomed += 1;
    return;
  }
  /* No such place there: the next kind has its turn after some tries. */
  if (sb.ticks > 100 * (welcomed + 1)) welcomed += 1;
}

void beast_come(void){
  if (win_realm != SB_SURFACE || mob_alone) return;
  /* When one enters the world some are there already. */
  if (sb.ticks < 400) welcome();
  int hurry = filled < 12;
  if (g_ticks % (hurry ? 5 : 150)) return;
  filled += 1;
  int n = 0;
  for (int i = 0; i < MOBS; ++i) n += mobs[i].kind >= MOB_GRAZER;
  if (n >= BEASTS) return;
  int a = mob_random(ANGLE_COUNT);
  int far = (hurry ? 18 : 44) + mob_random(hurry ? 40 : 26);
  int x = (pl.x >> FIX_SHIFT) + (fx_cos(a) * far >> FIX_SHIFT);
  int z = (pl.z >> FIX_SHIFT) + (fx_sin(a) * far >> FIX_SHIFT);
  if (x < 3 || z < 3 || x >= WORLD_W - 3 || z >= WORLD_W - 3) return;
  int land = 1 << terra_biome(win_x + x, win_z + z);
  int all = 0;
  struct Home* h = NULL;
  for (int i = 0; i < HOMES; ++i) if (homes[i].lands & land){
    all += homes[i].weight;
    if (mob_random(all) < homes[i].weight) h = &homes[i];
  }
  if (!h) return;
  int y = home_floor(h->kind, x, z);
  if (y < 0 || (!hurry && mob_clear_line(pl.x, pl.y + pl.eye, pl.z, (x << FIX_SHIFT) + FIX_HALF, (y + 1) << FIX_SHIFT, (z << FIX_SHIFT) + FIX_HALF) && far < 60)) return;
  herd(h->kind, h->least + mob_random(h->most - h->least + 1), x, z);
}

void beasts_clear(void){
  ridden = -1;
  filled = 0;
  welcomed = 0;
}
