/* Things: what is in a world and is not a block (game.h). Lamp posts, suns, what one
 * finds, and the small creatures that are at home in more than one world; the great
 * ones have files of their own. */
#include "game.h"
#include "air.h"
#include "models.h"
#include "sand.h"

struct Thing things[THINGS_MAX];
int thing_count;
struct Thing* thing_near;

#define DARK_COLOUR 0x210
#define GOLD 0x4BF                   /* 0x0BGR */
#define PALE 0xEFF
#define TEAL_SPARK 0xDF8

/* The colour in which the crystals of a world shine, 0x0BGR. */
static short crystal_colour[WORLD_COUNT] = {0xBCF, 0x8E5, 0xFB5, 0xFEE, 0x5DF, 0xF6B, 0x8E5, 0x45F, 0xDCF, 0xA88, 0xFDC, 0xEFF, 0xEFF};

/* The ladder that somebody has left leaning in this world, or NULL. */
static struct Thing* ladder;
#define CALL_PACE (14*TICKS)         /* from one guiding light to the next, however many suns take turns */
#define SEA_DIVE 84                  /* the approach to the lock, after the three stops */
#define SMITHY_DOOR 1                /* the grating before the heart of the Ember */
#define THERE (20 << FIX_SHIFT)       /* so near a guiding light has led its follower */
#define TREE_DOOR 1                  /* the door of the Old Tree in the Underwood */
#define TREE_ROUND (18 << FIX_SHIFT) /* whoever is nearer to its middle is in it already */
static int called;                   /* sun bits already announced on this visit */
static int call_wait;
static int last_call;                /* index of the last sun to send a light */
static int beyond;                   /* alternate the destinations after completion */
#define LADDER_TOP 170000            /* its highest rung for a foot, 16.16 */
#define LADDER_GRASP 45000

void things_shift(int dx, int dz){
  for (int i = 0; i < thing_count; ++i){
    things[i].x -= dx << FIX_SHIFT;
    things[i].z -= dz << FIX_SHIFT;
  }
}

void things_clear(void){
  /* The crane can still be humming when a lamp takes us out of the Works. */
  audio_hum(HUM_ENGINE, 0);
  audio_hum(HUM_BELL_1, 0);
  audio_hum(HUM_BELL_4, 0);
  audio_hum(HUM_BELL_0, 0);
  thing_count = 0;
  thing_near = NULL;
  ladder = NULL;
}

int thing_climbed(int x, int y, int z){
  if (!ladder) return 0;
  if (fx_abs(x - ladder->x) > LADDER_GRASP || fx_abs(z - ladder->z) > LADDER_GRASP || y < ladder->y - FIX_HALF) return 0;
  return y < ladder->y + LADDER_TOP ? 1 : y < ladder->y + LADDER_TOP + FIX_HALF ? 2 : 0;
}

struct Thing* thing_new(int kind, int x, int y, int z){
  int i = 0;
  while (i < thing_count && things[i].kind) i += 1;
  if (i == THINGS_MAX) return NULL;
  if (i == thing_count) thing_count += 1;
  struct Thing* t = &things[i];
  t->kind = (short)kind;
  t->state = 0;
  t->timer = 0;
  t->x = x;
  t->y = y;
  t->z = z;
  t->vx = 0;
  t->vy = 0;
  t->vz = 0;
  t->yaw = 0;
  t->model = -1;
  t->pose = 0;
  t->number = 0;
  t->mark = NULL;
  t->a = 0;
  t->b = 0;
  t->c = 0;
  t->d = 0;
  return t;
}

struct Thing* thing_find(int kind, int number){
  for (int i = 0; i < thing_count; ++i) if (things[i].kind == kind && things[i].number == number) return &things[i];
  return NULL;
}

struct Mark* mark_find(int kind, int number){
  for (int i = 0; i < g_mark_count; ++i) if (g_marks[i].kind == kind && g_marks[i].p[0] == number) return &g_marks[i];
  return NULL;
}

/* What each world's keepsake looks like. */
static short keepsake_models[WORLD_COUNT] = {
  MODEL_HAND_LAMP, MODEL_WATERING_CAN, MODEL_WOODEN_BOWL, MODEL_KITE, MODEL_TOOL_BOX, MODEL_BELL, 0, MODEL_FIRE_PAN, MODEL_BLANKET, MODEL_LADDER, 0, 0, 0};

int keepsake_model(int world){ return keepsake_models[world]; }

void things_from_marks(void){
  things_clear();
  called = HERE->suns;
  call_wait = CALL_PACE;
  last_call = -1;
  beyond = 0;
  for (int i = 0; i < g_mark_count; ++i){
    struct Mark* m = &g_marks[i];
    int kind = 0;
    if (m->kind == MARK_LAMP) kind = THING_LAMP;
    else if (m->kind == MARK_SUN) kind = THING_SUN;
    else if (m->kind == MARK_HEART) kind = THING_HEART;
    else if (m->kind == MARK_SHARD) kind = THING_SHARD;
    else if (m->kind == MARK_MOTE) kind = HERE->motes >> m->p[0] & 1 ? 0 : THING_MOTE;
    else if (m->kind == MARK_KEEPSAKE) kind = HERE->keepsake ? 0 : THING_KEEPSAKE;
    else if (m->kind == MARK_EXIT) kind = THING_EXIT;
    else if (m->kind == MARK_FLOWER) kind = THING_FLOWER;
    else if (m->kind == MARK_PROP) kind = THING_PROP;
    else if (m->kind == MARK_SIGNAL) kind = THING_SIGNAL;
    else if (m->kind == MARK_SPAWNER) kind = THING_SPAWNER;
    else if (m->kind == MARK_CREATURE && m->p[0] == 2) kind = THING_GNAWER;
    if (!kind) continue;
    struct Thing* t = thing_new(kind, m->x, m->y, m->z);
    if (!t) return;
    t->mark = m;
    t->number = (short)m->p[0];
    t->yaw = (short)m->yaw;
    if (kind == THING_LAMP){
      t->model = MODEL_LAMP_POST;
      t->state = (short)(HERE->lamps >> t->number & 1);
      if (t->state) light_add(m->x >> FIX_SHIFT, (m->y >> FIX_SHIFT) + 2, m->z >> FIX_SHIFT, 16, HUE_WARM);
    } else if (kind == THING_FLOWER) t->model = MODEL_FLOWER;
    else if (kind == THING_PROP){
      t->model = (short)m->name;
      if (t->model == MODEL_LADDER) ladder = t;
    }
    else if (kind == THING_KEEPSAKE) t->model = keepsake_models[st.world];
    else if (kind == THING_EXIT) t->number = (short)m->name;
    else if (kind == THING_GNAWER) t->model = MODEL_GNAWER;
    else if (kind == THING_SUN) t->state = (short)(HERE->suns >> t->number & 1);
    else if (kind == THING_HEART) t->state = (short)(HERE->suns & 1);
  }
}

/* How far a thing is from the player's middle, 16.16, at most a few percent too much. */
static int away(struct Thing* t){
  return fx_near_hypot(fx_near_hypot(t->x - pl.x, t->z - pl.z), t->y - pl.y - FIX_ONE);
}

/* ---- the gnawer ----
 *
 * An armoured grub that lives in the earth. It goes for noise in a straight line and
 * digs through whatever is in the way but the rind. */
#define GNAWER_REST 0
#define GNAWER_DIG 1
#define GNAWER_LOOK 2
#define GNAWER_PACE 3500

/* Bite a tunnel around the head. */
static void gnaw(struct Thing* t){
  int bx = t->x >> FIX_SHIFT;
  int by = t->y >> FIX_SHIFT;
  int bz = t->z >> FIX_SHIFT;
  int hard = 0;
  int count = 0;
  edit_begin();
  for (int dy = 0; dy < 3; ++dy){
    for (int dz = -1; dz <= 1; ++dz){
      for (int dx = -1; dx <= 1; ++dx){
        int type = world_get(bx + dx, by + dy, bz + dz);
        if (type == BLOCK_AIR || g_blocks[type].dig == DIG_SHELL || g_blocks[type].dig == DIG_NONE || by + dy < 3) continue;
        if (dy == 2 && dx * dx + dz * dz == 2) continue;                /* a round tunnel */
        hard |= g_blocks[type].dig >= DIG_STONE;
        set_block(bx + dx, by + dy, bz + dz, BLOCK_AIR);
        count += 1;
        if (count % 3 == 0) spark(t->x + dx * FIX_HALF, t->y + dy * FIX_HALF, t->z + dz * FIX_HALF, dx * 900, 1200, dz * 900, 0x345, 30, 0);
      }
    }
  }
  edit_end();
  if (count) sound_at(hard ? SFX_GNAWER_BREAK : SFX_GNAWER_NEAR, t->x, t->y, t->z, 255);
}

/* Advance one gnawer: tunnel straight toward heard noise, pause to bite at the destination, or rest in place. */
static void gnawer_tick(struct Thing* t){
  if (t->state == GNAWER_DIG){
    int dx = t->a - t->x;
    int dy = t->b - t->y;
    int dz = t->c - t->z;
    int far = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 1);
    t->yaw = (short)fx_atan2(dz, dx);
    t->pose = (short)(POSE_GNAWER_CRAWL + (t->timer / 6) % POSES_GNAWER_CRAWL);
    if (far < FIX_ONE / 2 || t->timer > 1800){
      t->state = GNAWER_LOOK;
      t->timer = 0;
      return;
    }
    t->x += fx_mul(fx_div(dx, far), GNAWER_PACE);
    t->y += fx_mul(fx_div(dy, far), GNAWER_PACE);
    t->z += fx_mul(fx_div(dz, far), GNAWER_PACE);
    if (t->timer % 18 == 0) gnaw(t);
    /* The ground trembles before it is there. */
    if (away(t) < 11 << FIX_SHIFT) g_quake = fx_max(g_quake, 26 - (away(t) >> 15));
    if (t->timer % 50 == 0 && away(t) > 14 << FIX_SHIFT) sound_at(SFX_GNAWER_FAR, t->x, t->y, t->z, 255);
    if (away(t) < 104858 && pl.hurt == 0) player_hurt(FIX_ONE * 3, t->x, t->z, 9000);
  } else if (t->state == GNAWER_LOOK){
    t->pose = (short)(POSE_GNAWER_BITE + (t->timer / 10) % POSES_GNAWER_BITE);
    if (t->timer > 240) t->state = GNAWER_REST;
  } else {
    t->pose = POSE_GNAWER_CURL;
    /* Now and then it turns over in its sleep. */
    if (t->timer % 700 == 0 && away(t) < 40 << FIX_SHIFT) sound_at(SFX_GNAWER_FAR, t->x, t->y, t->z, 160);
  }
}

void noise(int x, int y, int z, int loud){
  if (sand_on){
    mob_noise(x, y, z, loud);
    return;
  }
  world_noise(x, y, z, loud);
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_GNAWER || loud < 100) continue;
    int dx = x - t->x;
    int dz = z - t->z;
    int far = fx_near_hypot(dx, dz);
    /* It hears knocking on stone 70 blocks away. While it digs it goes on to where it
     * wanted, unless the noise is close to that. */
    if (far > (loud * 80 >> 8) << FIX_SHIFT || far < 2 << FIX_SHIFT || fx_abs(y - t->y) > 24 << FIX_SHIFT) continue;
    if (t->state == GNAWER_DIG && fx_near_hypot(x - t->a, z - t->c) > 12 << FIX_SHIFT) continue;
    /* Four blocks beyond, for it does not know when to stop. */
    t->a = x + fx_mul(fx_div(dx, far), 4 << FIX_SHIFT);
    t->b = y - FIX_ONE;
    t->c = z + fx_mul(fx_div(dz, far), 4 << FIX_SHIFT);
    if (t->state != GNAWER_DIG){
      t->state = GNAWER_DIG;
      t->timer = 0;
    }
  }
}

/* ---- dimlings ---- */

#define DIM_DRIFT 0
#define DIM_TO_CAP 1
#define DIM_EAT 2
#define DIM_TO_PLAYER 3
#define DIM_SIT 4
#define DIM_BURST 5
#define DIM_FLEE 6
#define SITTERS_MAX 6
static int sitting;                  /* how many sit on the player */

/* The light that dimlings cannot bear: all but that of glowcaps. */
static int harsh(int x, int y, int z){
  int bx = x >> FIX_SHIFT;
  int by = y >> FIX_SHIFT;
  int bz = z >> FIX_SHIFT;
  if (bx < 0 || by < 0 || bz < 0 || bx >= WORLD_W || by >= WORLD_H || bz >= WORLD_W) return 0;
  int cell = CELL(bx, bz);
  int lite = g_lite[(cell << COLUMN_SHIFT) + by];
  int sun = g_lighting->sun[LITE_SUN(lite)] * g_day[cell] >> 8;
  int glow = LITE_HUE(lite) == HUE_TEAL ? 0 : g_lighting->glow[LITE_GLOW(lite) * 2];
  return fx_max(sun, glow);
}

/* Steer towards a point: a pull, and the wind of its own whims. */
static void drift_to(struct Thing* t, int x, int y, int z, int most){
  int dx = x - t->x;
  int dy = y - t->y;
  int dz = z - t->z;
  int far = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), 1);
  int whim = (g_ticks * 23 + t->d) & ANGLE_MASK;
  int want_x = fx_mul(fx_div(dx, far), most) + (fx_sin(whim) >> 6);
  int want_y = fx_mul(fx_div(dy, far), most) + (fx_cos(whim * 2) >> 6);
  int want_z = fx_mul(fx_div(dz, far), most) + (fx_cos(whim) >> 6);
  t->vx += (want_x - t->vx) >> 4;
  t->vy += (want_y - t->vy) >> 4;
  t->vz += (want_z - t->vz) >> 4;
}

/* Fly on by its speed; at a wall it slides along, upwards by choice. */
static void fly_on(struct Thing* t, int half){
  if (body_fits(t->x + t->vx, t->y, t->z, half, half * 2)) t->x += t->vx;
  else {
    t->vx = -t->vx >> 1;
    t->vy += 500;
  }
  if (body_fits(t->x, t->y, t->z + t->vz, half, half * 2)) t->z += t->vz;
  else {
    t->vz = -t->vz >> 1;
    t->vy += 500;
  }
  if (body_fits(t->x, t->y + t->vy, t->z, half, half * 2)) t->y += t->vy;
  else t->vy = -t->vy >> 1;
}

/* Pop a dimling exposed to bright light or struck by the pick, starting its burst animation and dark dust puff. */
static void dimling_burst(struct Thing* t){
  t->state = DIM_BURST;
  t->timer = 0;
  spark_burst(t->x, t->y + 20000, t->z, DARK_COLOUR, 10, 2600, 0);
  sound_at(SFX_DIMLING_POP, t->x, t->y, t->z, 200);
}

/* Advance one dimling: burst or flee from harsh light, seek glowcaps or cling to the player's lamp, and despawn if far away. */
static void dimling_tick(struct Thing* t){
  int look = (g_ticks + t->d) % 24 == 0;
  int far = away(t);
  if (t->state == DIM_BURST){
    t->pose = (short)(POSE_DIMLING_BURST + fx_min(t->timer / 4, POSES_DIMLING_BURST - 1));
    if (t->timer >= 16) t->kind = 0;
    return;
  }
  if (far > 90 << FIX_SHIFT){
    t->kind = 0;
    return;
  }
  int light = look ? harsh(t->x, t->y + 10000, t->z) : 0;
  if (light >= 150 && t->state != DIM_SIT){
    dimling_burst(t);
    return;
  }
  if (light >= 50 && t->state != DIM_SIT && t->state != DIM_FLEE){
    t->state = DIM_FLEE;
    t->timer = 0;
    /* Back the way it came. */
    t->a = t->x - t->vx * 200;
    t->b = t->y + FIX_ONE * 2;
    t->c = t->z - t->vz * 200;
  }
  if (t->state == DIM_SIT){
    /* It hangs on to the lamp: before the eye, low, at a place of its own. */
    int turn = (pl.yaw >> 4) + (t->a - 2) * 150 + (fx_sin(g_ticks * 40 + t->d) >> 11);
    t->x = pl.x + fx_mul(fx_cos(turn), 62000);
    t->z = pl.z + fx_mul(fx_sin(turn), 62000);
    t->y = pl.y + pl.eye - 46000 + (t->a & 1) * 9000 + (look_y >> 1);
    t->yaw = (short)((turn + 2048) & ANGLE_MASK);
    t->pose = (short)(POSE_DIMLING_EAT + (t->timer / 10) % POSES_DIMLING_EAT);
    player_hurt(380, 0, 0, 0);
    if (t->timer % 90 == 1) audio_effect(SFX_DIMLING_SUCK, 120);
    if (pl.lost || harsh(pl.x, pl.y + FIX_ONE, pl.z) >= 60) dimling_burst(t);
    return;
  }
  if (look && t->state != DIM_EAT && t->state != DIM_FLEE){
    int cap[3];
    int found = light_nearest(BLOCK_GLOWCAP, t->x >> FIX_SHIFT, t->y >> FIX_SHIFT, t->z >> FIX_SHIFT, 25, cap);
    if (far < 13 << FIX_SHIFT && pl.lamp > FIX_ONE * 2 && !pl.lost && (!found || far < (6 << FIX_SHIFT)) && harsh(pl.x, pl.y + FIX_ONE, pl.z) < 60){
      if (t->state != DIM_TO_PLAYER) sound_at(SFX_DIMLING_CHIRP, t->x, t->y, t->z, 170);
      t->state = DIM_TO_PLAYER;
    } else if (found){
      if (t->state != DIM_TO_CAP) sound_at(SFX_DIMLING_CHIRP, t->x, t->y, t->z, 140);
      t->state = DIM_TO_CAP;
      t->a = (cap[0] << FIX_SHIFT) + FIX_HALF;
      t->b = (cap[1] << FIX_SHIFT) + FIX_ONE;
      t->c = (cap[2] << FIX_SHIFT) + FIX_HALF;
    } else t->state = DIM_DRIFT;
  }
  t->pose = (short)(POSE_DIMLING_HOVER + (g_ticks / 9 + t->d) % POSES_DIMLING_HOVER);
  if (t->state == DIM_EAT){
    t->pose = (short)(POSE_DIMLING_EAT + (t->timer / 14) % POSES_DIMLING_EAT);
    if (t->timer % 70 == 1) sound_at(SFX_DIMLING_SUCK, t->x, t->y, t->z, 160);
    if (t->timer > 240){
      sim_eat(t->a >> FIX_SHIFT, (t->b >> FIX_SHIFT) - 1, t->c >> FIX_SHIFT);
      t->state = DIM_DRIFT;
    }
    if (world_get(t->a >> FIX_SHIFT, (t->b >> FIX_SHIFT) - 1, t->c >> FIX_SHIFT) != BLOCK_GLOWCAP) t->state = DIM_DRIFT;
    return;
  }
  if (t->state == DIM_TO_CAP){
    drift_to(t, t->a, t->b + 6000, t->c, 3000);
    if (fx_near_hypot(fx_near_hypot(t->x - t->a, t->z - t->c), t->y - t->b) < 45000){
      t->state = DIM_EAT;
      t->timer = 0;
      t->x = t->a;
      t->y = t->b;
      t->z = t->c;
      t->vx = 0;
      t->vy = 0;
      t->vz = 0;
    }
  } else if (t->state == DIM_TO_PLAYER){
    t->pose = (short)(POSE_DIMLING_DART + (g_ticks / 6) % POSES_DIMLING_DART);
    drift_to(t, pl.x, pl.y + 80000, pl.z, 3900);
    if (far < 70000 && sitting < SITTERS_MAX){
      t->state = DIM_SIT;
      t->timer = 0;
      t->a = sitting % 5;
      audio_effect(SFX_DIMLING_SUCK, 160);
    }
  } else if (t->state == DIM_FLEE){
    drift_to(t, t->a, t->b, t->c, 4600);
    if (t->timer > 80) t->state = DIM_DRIFT;
  } else drift_to(t, t->x + (fx_cos(g_ticks * 3 + t->d) << 2), t->y + fx_sin(g_ticks * 5 + t->d), t->z + (fx_sin(g_ticks * 3 + t->d * 3) << 2), 1300);
  if (fx_abs(t->vx) + fx_abs(t->vz) > 300) t->yaw = (short)fx_atan2(t->vz, t->vx);
  fly_on(t, 13000);
}

/* Something that breeds dimlings where it is dark. */
static void spawner_tick(struct Thing* t){
  if (g_ticks % 60 != t->number * 7 % 60 || pl.lost) return;
  int far = away(t);
  if (far > 46 << FIX_SHIFT || far < 9 << FIX_SHIFT || harsh(t->x, t->y + FIX_HALF, t->z) >= 40) return;
  int alive = 0;
  for (int i = 0; i < thing_count; ++i) if (things[i].kind == THING_DIMLING && things[i].mark == t->mark) alive += 1;
  int most = t->mark ? fx_max(t->mark->p[1], 1) : 2;
  if (alive >= most || fx_random(&g_seed, 100) > 22) return;
  /* C leaves argument order open. Draw x before z on both machines so
   * the same input stream puts the hatchling at the same position. */
  int x = t->x + fx_random(&g_seed, FIX_ONE) - FIX_HALF;
  int z = t->z + fx_random(&g_seed, FIX_ONE) - FIX_HALF;
  struct Thing* d = thing_new(THING_DIMLING, x, t->y + FIX_HALF, z);
  if (!d) return;
  d->model = MODEL_DIMLING;
  /* Keep the nest independent of b, which becomes the target height. */
  d->mark = t->mark;
  d->d = fx_random(&g_seed, 4096);
}

/* ---- what is found ---- */

/* What one has reached for comes to one's hand by itself. */
static void comes(struct Thing* t){
  if (!t->state) return;
  t->x += (pl.x - t->x) >> 3;
  t->y += (pl.y + FIX_HALF - t->y) >> 3;
  t->z += (pl.z - t->z) >> 3;
}

/* Pull a reached mote toward the player, emit rising gold sparks, and collect it on contact to refill the lamp and show the HUD bow. */
static void mote_tick(struct Thing* t){
  comes(t);
  if (g_ticks % 9 == 0){
    int a = g_ticks * 60 & ANGLE_MASK;
    spark(t->x + (fx_cos(a) >> 2), t->y + FIX_HALF, t->z + (fx_sin(a) >> 2), 0, 500, 0, GOLD, 36, 3);
  }
  if (away(t) > 95000) return;
  HERE->motes |= 1u << t->number;
  t->kind = 0;
  audio_moment(MOMENT_MOTE, st.world);
  spark_burst(t->x, t->y + FIX_HALF, t->z, GOLD, 26, 3400, 6);
  pl.lamp = lamp_full();
  hud_mote();
}

/* Spin and shimmer an uncollected world keepsake, pulling it in once reached and recording it on contact. */
static void keepsake_tick(struct Thing* t){
  comes(t);
  t->yaw = (short)(g_ticks * 10 & ANGLE_MASK);
  if (g_ticks % 26 == 0) spark(t->x + fx_random(&g_seed, 40000) - 20000, t->y + 20000, t->z + fx_random(&g_seed, 40000) - 20000, 0, 400, 0, PALE, 40, 2);
  if (away(t) > 100000) return;
  HERE->keepsake = 1;
  hud_keepsake(st.world);
  t->kind = 0;
  audio_moment(MOMENT_FOUND, st.world);
  spark_burst(t->x, t->y + FIX_HALF, t->z, PALE, 30, 3000, 6);
}

/* A sun that sleeps hums, and dust that shines falls from it down to where something is
 * missing. How near it is, 0..200, or how near another was. */
static int all_suns;                 /* no sun of this world sleeps any more */

/* Every two seconds a drop of light falls from it and splashes, with a sound, on what
 * stands below: one hears and sees that place, and then where the drop comes from. */
#define DROP_FALL 11800              /* 16.16 blocks a tick */
#define DROP_MOST 44                 /* blocks */
/* Show the drops that are on their way. Returns the height of the ground if one arrives there now, else 0. */
static int drops_fall(int x, int top, int z, int floor, int number, int late, int colour, int trail){
  int least = fx_max(floor, top - (DROP_MOST << FIX_SHIFT)) >> FIX_SHIFT;
  int y = top >> FIX_SHIFT;
  while (y > least && !(g_blocks[world_get(x >> FIX_SHIFT, y - 1, z >> FIX_SHIFT)].flags & BF_SOLID)) y -= 1;
  int way = top - (y << FIX_SHIFT);
  int down = 0;
  if (way < FIX_ONE * 4) return 0;
  /* Through the middle of its column, wherever in it the mark is. */
  x = (x & ~FIX_MASK) + FIX_HALF;
  z = (z & ~FIX_MASK) + FIX_HALF;
  /* On a long way the next one sets out before the last one is down. */
  for (int at = (g_ticks + number * 43 + late) % DROP_PACE * DROP_FALL; at - DROP_FALL < way; at += DROP_PACE * DROP_FALL){
    if (at < way){
      spark(x, top - at, z, 0, 0, 0, colour, 13, 7);
      spark(x, top - at, z, 0, 0, 0, 0xFFF, 4, 9);
      if (trail && g_ticks % 3 == 0) spark_trace(x, top - at, z, colour, trail);
    } else if (way < DROP_MOST << FIX_SHIFT){
      spark_burst(x, (y << FIX_SHIFT) + 9000, z, colour, 12, 2800, 6);
      down = y << FIX_SHIFT;
    }
  }
  return down;
}

int colour_drips(int x, int top, int z, int floor, int number, int colour, int trail){
  int down = drops_fall(x, top, z, floor, number, 0, colour, trail);
  if (down) sound_at(SFX_DROP_0 + ((number + g_ticks / DROP_PACE) & 3), x, down, z, 135);
  return down;
}

#define WISH_LIGHTS 9
void light_drips(int x, int top, int z, int floor, int number){
  int down = colour_drips(x, top, z, floor, number, crystal_colour[st.world], 0);
  if (!down) return;
  /* In the wood, and on the tower of the island, something could grow there: from where the
   * drop has gone in, light goes straight up again to where it came from. */
  if (st.world != WORLD_UNDERWOOD && st.world != WORLD_ISLAND) return;
  /* Its question sounds with every third one: whoever works there for long is not to tire of it. */
  if (g_ticks / DROP_PACE % 3 == 0) sound_at(SFX_DROP_RISE, x, down, z, 95);
  for (int i = 0; i < WISH_LIGHTS; ++i) spark_fly(x, down, z, x, top, z, crystal_colour[st.world], 44 + i * 5);
}

/* A drop fell so far beside the sun; what it does where it lands. */
static void note_drip(struct Thing* t, int pitch, int aside, int late, int loud){
  int x = t->x + aside;
  int down = drops_fall(x, t->y - FIX_ONE * 2, t->z, 0, t->number, late, hush_colour(t->number), 0);
  if (!down) return;
  sound_at(SFX_BELL_0 + pitch, x, down, t->z, loud);
  ring_small(x >> FIX_SHIFT, down >> FIX_SHIFT, t->z >> FIX_SHIFT);
}

void note_drips(struct Thing* t, int pitch, int aside){
  note_drip(t, pitch, 0, 0, 90);
  if (aside) note_drip(t, pitch, aside, DROP_PACE / 2, 60);
}

/* ---- asking a sun ----
 *
 * The question of everybody who stands before one that sleeps is: what does it want? Who
 * strikes it, or presses E beside it, gets an answer: lights fly from it to the place
 * where something is missing. Signals 81 to 83 mark those places. Without them it is the
 * empty ring in the Drift, and the contact in the Works. */
#define WANT_MARK 80
#define WANT_MARK_DRIFT 30
#define WANT_MARK_WORKS 40
#define ASK_AGAIN 50                 /* ticks between two answers */
static int asked;

/* Launch guiding sparks from a sleeping sun to its WANT_MARK (or Drift ring / Works contact) signal so the player sees what it waits for. */
static void sun_answers(struct Thing* t, int count){
  struct Mark* m = mark_find(MARK_SIGNAL, WANT_MARK + t->number);
  if (!m && (st.world == WORLD_DRIFT || st.world == WORLD_WORKS)) m = mark_find(MARK_SIGNAL, (st.world == WORLD_DRIFT ? WANT_MARK_DRIFT : WANT_MARK_WORKS) + t->number);
  if (!m) return;
  int x = (m->x & ~FIX_MASK) + FIX_HALF;
  int y = (m->y & ~FIX_MASK) + FIX_HALF;
  int z = (m->z & ~FIX_MASK) + FIX_HALF;
  int far = fx_near_hypot(fx_near_hypot(x - t->x, z - t->z), y - t->y) >> FIX_SHIFT;
  int colour = st.world == WORLD_HUSH ? hush_colour(t->number) : crystal_colour[st.world];
  for (int i = 0; i < count; ++i) spark_fly(t->x, t->y + FIX_HALF, t->z, x, y, z, i & 1 ? 0xFFF : colour, 50 + far * 3 + i * 11);
}

void sun_ask(int x, int y, int z, int reach){
  if (st.free || (unsigned)(g_ticks - asked) < ASK_AGAIN) return;
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_SUN || t->state || t->number == 0) continue;
    if (fx_near_hypot(fx_near_hypot(t->x - x, t->z - z), t->y - y) > reach) continue;
    asked = g_ticks;
    spark_burst(t->x, t->y, t->z, crystal_colour[st.world], 24, 4200, 6);
    sound_at(SFX_SUN_ASK, t->x, t->y, t->z, 210);
    sun_answers(t, 6);
    return;
  }
}

#define GUARDED (6 << FIX_SHIFT)     /* so far from its star the crystals of a sun reach at the most */
int sun_guards(int x, int y, int z){
  if (st.free) return 0;
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind == THING_SUN && t->number > 0 && !t->state && fx_near_hypot(fx_near_hypot(t->x - x, t->z - z), t->y - y) < GUARDED) return 1;
  }
  return 0;
}

/* Only the first departure and landing after a change are heard. Quiet
 * reminders still leave the same trace and can be followed from afar. */
static void guide(struct Thing* from, int height, struct Thing* to, int colour, int fresh){
  int y = from->y + height;
  if (fresh){
    spark_call(from->x,y,from->z,to->x,to->y+FIX_ONE,to->z,colour);
    sound_at(SFX_CALL_OUT,from->x,y,from->z,195);
  } else spark_reminder(from->x,y,from->z,to->x,to->y+FIX_ONE,to->z,colour);
}

/* Alternate the way home with the nearest exit to an unfinished world. */
static void heart_calls(int fresh){
  struct Thing* heart = thing_find(THING_HEART, 0);
  struct Thing* home = NULL;
  if (!heart) return;
  for (int pass = 0; pass < 2 && !home; ++pass){
    int want = pass ? !beyond : beyond;
    for (int i = 0; i < thing_count; ++i){
      struct Thing* t = &things[i];
      if (t->kind != THING_EXIT || (t->number != WORLD_ISLAND) != want) continue;
      if (want && (st.worlds[t->number].suns & 1)) continue;
      if (!home || away(t) < away(home)) home = t;
    }
  }
  beyond = !beyond;
  if (home) guide(heart,2*FIX_ONE,home,crystal_colour[st.world],fresh);
}

/* The lit suns take turns, one light every CALL_PACE. A new sun takes the
 * first turn immediately. A saved light resumes with silent reminders. */
static void suns_call(void){
  if (st.free || st.world == WORLD_ISLAND) return;
  int fresh = HERE->suns & ~called;
  if (!fresh && --call_wait > 0) return;
  called = HERE->suns;
  call_wait = CALL_PACE;
  if (called & 1){
    heart_calls(fresh & 1);
    call_wait = 2*CALL_PACE;
    return;
  }
  /* The cables in the Works trace their own path. */
  if (!called || st.world == WORLD_WORKS) return;
  struct Thing* next = NULL;
  int source = -1;
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_SUN || t->number <= 0) continue;
    if (!t->state){
      if (!next || t->number < next->number) next = t;
      continue;
    }
    /* Rotate in mark order, wrapping back to the first lit sun. */
    if (fresh){
      if ((fresh >> t->number) & 1) source = i;
    } else if (source < 0 || (i > last_call && source <= last_call)) source = i;
  }
  /* A heart that sits behind walls is no aim: the light goes down where one can go in. */
  if (!next && st.world == WORLD_STILL_SEA) next = thing_find(THING_SIGNAL,SEA_DIVE);
  if (!next && st.world == WORLD_EMBER) next = thing_find(THING_SIGNAL,SMITHY_DOOR);
  if (!next && st.world == WORLD_UNDERWOOD){
    struct Thing* heart = thing_find(THING_HEART,0);
    if (heart && fx_near_hypot(heart->x - pl.x,heart->z - pl.z) > TREE_ROUND) next = thing_find(THING_SIGNAL,TREE_DOOR);
  }
  if (!next) next = thing_find(THING_HEART,0);
  if (source < 0 || !next) return;
  /* Whoever is there already needs no guide, and may have other things over their head. */
  if (!fresh && away(next) < THERE) return;
  int colour = st.world == WORLD_HUSH && next->kind == THING_SUN ? hush_colour(next->number) : crystal_colour[st.world];
  guide(&things[source],0,next,colour,fresh);
  last_call = source;
}

/* Emit falling drops, sparks, and occasional guiding answers for a sleeping sun, returning the strongest proximity hum level so far. */
static int sun_sleeps(struct Thing* t, int near){
  int far = away(t) >> FIX_SHIFT;
  /* In the Hush nothing shines but what sounds (hush_tick). */
  if (far < 60 && st.world != WORLD_HUSH) light_drips(t->x, t->y - FIX_ONE * 2, t->z, 0, t->number);
  if (far < 70 && (g_ticks + t->number * 5) % 13 == 0){
    spark(t->x + fx_random(&g_seed, 60000) - 30000, t->y - FIX_ONE * 2, t->z + fx_random(&g_seed, 60000) - 30000, 0, -2700, 0, st.world == WORLD_HUSH ? hush_colour(t->number) : crystal_colour[st.world], 330, 3);
  }
  /* To whoever stays near it says it by itself now and then. */
  if (far < 14 && st.world != WORLD_DRIFT && g_ticks % 420 == t->number * 110) sun_answers(t, 2);
  return far > 34 ? near : fx_max(near, 200 - far * 200 / 34);
}

/* Whoever walks into it is elsewhere, also at the foot of a shaft's walls. */
#define EXIT_REACH 154000            /* 2.35 blocks; less than one must have gone away from it before */
/* A way home shows itself to whoever is near: lights rise in it, slowly, across its whole
 * width. */
#define HOME_SEEN (14 << FIX_SHIFT)
/* Emit rising sparks at nearby home exits, guard against immediate re-entry on arrival, and trigger world travel when walked into. */
static void exit_tick(struct Thing* t){
  int flat = fx_near_hypot(t->x - pl.x, t->z - pl.z);
  int high = fx_abs(t->y - pl.y);
  if (t->state != EXIT_SHUT && flat < HOME_SEEN && g_ticks % 7 == 0){
    /* Scattered, but not by chance: nothing else in the world is to go another way for it. */
    int k = g_ticks / 7;
    int a = k * 2503 & ANGLE_MASK;
    int out = 20000 + (k * 7919 & 32767);
    /* In the colour of the place that it leads to; the way home is white. */
    spark(t->x + fx_mul(fx_cos(a), out), t->y + (k * 40503 & 131071), t->z + fx_mul(fx_sin(a), out), 0, 520, 0, t->number == WORLD_ISLAND ? 0xEFE : crystal_colour[t->number], 70, 5);
  }
  if (t->timer == 1 && t->state == EXIT_OPEN && flat < 3 << FIX_SHIFT && high < 3 << FIX_SHIFT) t->state = EXIT_LEFT;
  if (t->state == EXIT_LEFT && (flat > 5 << (FIX_SHIFT - 1) || high > 4 << FIX_SHIFT)) t->state = EXIT_OPEN;
  if (t->state == EXIT_OPEN && flat < EXIT_REACH && high < 2 << FIX_SHIFT && !pl.lost) game_travel(t->number, MARK_EXIT, st.world);
}

/* ---- every tick ---- */

/* Is nothing solid between the eye and a point? What stands within half a block of the
 * point does not hide it. */
static int clear_to(int x, int y, int z){
  int ex = pl.x;
  int ey = pl.y + pl.eye;
  int ez = pl.z;
  int steps = fx_near_hypot(fx_near_hypot(x - ex, z - ez), y - ey) >> (FIX_SHIFT - 2);
  if (steps < 3) return 1;
  int dx = (x - ex) / steps;
  int dy = (y - ey) / steps;
  int dz = (z - ez) / steps;
  for (int i = 1; i < steps - 1; ++i){
    if (g_blocks[world_get((ex + dx * i) >> FIX_SHIFT, (ey + dy * i) >> FIX_SHIFT, (ez + dz * i) >> FIX_SHIFT)].flags & BF_SOLID) return 0;
  }
  return 1;
}

/* One can neither light a lamp through a trunk nor open the book through the wall of the
 * house. A lamp post is tall: its light or its middle is enough. */
static int in_view(struct Thing* t){
  if (t->kind == THING_LAMP) return clear_to(t->x, t->y + 172000, t->z) || clear_to(t->x, t->y + 80000, t->z);
  return clear_to(t->x, t->y + (t->kind == THING_SHARD ? FIX_ONE : t->kind == THING_SIGNAL ? 12000 : FIX_HALF), t->z);
}

#define USE_REACH 236000             /* 3.6 blocks */
#define HEART_WIDE (7 << FIX_SHIFT)  /* from its mark, which is before it, to any of its blocks */

int heart_of(int x, int y, int z){
  int type = world_get(x, y, z);
  if (type != BLOCK_STAR_OUT && !(type >= BLOCK_CRYSTAL_GREEN && type <= BLOCK_CRYSTAL_BLACK)) return 0;
  struct Thing* t = thing_find(THING_HEART, 0);
  if (!t || t->state) return 0;
  return fx_near_hypot(fx_near_hypot((x << FIX_SHIFT) + FIX_HALF - t->x, (z << FIX_SHIFT) + FIX_HALF - t->z), (y << FIX_SHIFT) + FIX_HALF - t->y) < HEART_WIDE;
}

void things_tick(void){
  thing_near = NULL;
  int nearest = 0x7FFFFFFF;
  int c = fx_cos(pl.yaw >> 4);
  int s = fx_sin(pl.yaw >> 4);
  int sleeper = 0;
  int left = 0;
  sitting = 0;
  for (int i = 0; i < thing_count; ++i) left += things[i].kind == THING_SUN && !things[i].state;
  all_suns = left == 0;
  suns_call();
  for (int i = 0; i < thing_count; ++i) if (things[i].kind == THING_DIMLING && things[i].state == DIM_SIT) sitting += 1;
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (!t->kind) continue;
    t->timer += 1;
    if (t->kind == THING_SUN && !t->state) sleeper = sun_sleeps(t, sleeper);
    if (t->kind == THING_DIMLING) dimling_tick(t);
    else if (t->kind == THING_SPAWNER) spawner_tick(t);
    else if (t->kind == THING_MOTE) mote_tick(t);
    else if (t->kind == THING_KEEPSAKE) keepsake_tick(t);
    else if (t->kind == THING_GNAWER) gnawer_tick(t);
    else if (t->kind == THING_LAMP){
      t->pose = (short)(t->state ? POSE_LAMP_POST_BURNING + (g_ticks / 8) % POSES_LAMP_POST_BURNING : POSE_LAMP_POST_DARK);
      /* Now and then it points on, for whoever comes back to it. */
      if (t->state && g_ticks % 320 == t->number * 53 % 320 && away(t) < 22 << FIX_SHIFT) realm_point(t, 2);
    }
    else if (t->kind == THING_EXIT) exit_tick(t);
    /* What can be used is what one stands before and looks at: of two things that are
     * both in reach the one straight ahead, though the other may be a little nearer. */
    int small = t->kind == THING_MOTE || t->kind == THING_KEEPSAKE;
    if (small || t->kind == THING_LAMP || t->kind == THING_SHARD || t->kind == THING_HEART || (t->kind == THING_SIGNAL && t->d)){
      int far = away(t);
      int toward = fx_mul(t->x - pl.x, c) + fx_mul(t->z - pl.z, s);
      int aside = fx_abs(fx_mul(t->z - pl.z, c) - fx_mul(t->x - pl.x, s));
      /* What is straight ahead one can reach for from farther away, but for a lamp that burns
       * already. So it is with a heart, which is large; and what that does is not to be
       * missed: it has to be in the middle of the picture. */
      int straight = t->kind == THING_HEART ? toward > aside : (t->kind != THING_LAMP || !t->state) && toward > 0 && aside < FIX_ONE;
      int reach = straight ? USE_REACH + (2 << FIX_SHIFT) : USE_REACH;
      /* In a room full of things only the one before one's eyes is meant, however near another is. */
      int ahead = t->kind == THING_HEART ? straight : t->kind == THING_SIGNAL || (t->kind == THING_LAMP && t->state) ? toward > aside || far < FIX_HALF : toward > 0 || far < FIX_ONE + 20000;
      if (far < reach && far + aside < nearest && ahead && (t->kind == THING_HEART || in_view(t))){
        nearest = far + aside;
        thing_near = t;
      }
    }
  }
  if (g_ticks % 6 == 0) audio_hum(HUM_SUN, rings_only() ? 0 : sleeper);
}

/* Dispatch an E-key interaction on thing t: light a lamp, start a shard scene, trigger a heart, pull in a collectible, or call world_use. */
void thing_use(struct Thing* t){
  if (t->kind == THING_LAMP) realm_lamp(t);
  else if (t->kind == THING_SHARD) scene_begin(t);
  else if (t->kind == THING_HEART) realm_heart();
  else if (t->kind == THING_MOTE || t->kind == THING_KEEPSAKE) t->state = 1;
  else world_use(t);
}

int things_struck(void){
  int hit = st.world == WORLD_HUSH ? hush_struck() : 0;
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (t->kind != THING_DIMLING || t->state == DIM_BURST) continue;
    if (t->state == DIM_SIT){
      /* One at a time. */
      if (hit) continue;
      dimling_burst(t);
      hit = 1;
      continue;
    }
    int dx = t->x - pl.x;
    int dy = t->y + 16000 - pl.y - pl.eye;
    int dz = t->z - pl.z;
    int ahead = fx_mul(dx, look_x) + fx_mul(dy, look_y) + fx_mul(dz, look_z);
    if (ahead < 0 || ahead > FIX_ONE * 3) continue;
    int off = fx_near_hypot(fx_near_hypot(dx - fx_mul(look_x, ahead), dz - fx_mul(look_z, ahead)), dy - fx_mul(look_y, ahead));
    if (off > 52000) continue;
    dimling_burst(t);
    hit = 1;
  }
  return hit;
}

/* ---- drawing ---- */

/* A halo of light at a place. */
static void halo(struct Frame* f, int x, int y, int z, int size, int colour, int glow, int over){
  if (f->spots >= SPOTS_MAX) return;
  struct Spot* s = &f->spot[f->spots];
  f->spots += 1;
  s->x = x;
  s->y = y;
  s->z = z;
  s->size = (short)size;
  s->colour = (short)colour;
  s->glow = (short)glow;
  s->over = (short)over;
}

/* The light of a sun or a heart that sleeps: two soft beats every three seconds, seen
 * from everywhere that nothing stands before it. It lies in front of its crystals. */
#define OWN_ROCK (4 << FIX_SHIFT)    /* so far its crystals, and what it stands on, may reach */
static void breath(struct Frame* f, struct Thing* t){
  int now = (g_ticks + t->number * 67) % 190;
  int beat = fx_max(256 - fx_abs(now - 16) * 16, 170 - fx_abs(now - 46) * 8);
  int dx = f->cam.x - t->x;
  int dy = f->cam.y - t->y;
  int dz = f->cam.z - t->z;
  int far = fx_max(fx_near_hypot(fx_near_hypot(dx, dz), dy), FIX_ONE);
  int out = fx_min(far >> 1, 13 << (FIX_SHIFT - 1));
  /* But not in front of a wall that stands before them. */
  for (int d = OWN_ROCK; d < out; d += FIX_HALF){
    int x = (t->x + fx_mul(fx_div(dx, far), d)) >> FIX_SHIFT;
    int y = (t->y + fx_mul(fx_div(dy, far), d)) >> FIX_SHIFT;
    int z = (t->z + fx_mul(fx_div(dz, far), d)) >> FIX_SHIFT;
    if (g_blocks[world_get(x, y, z)].flags & BF_OPAQUE) out = d - FIX_HALF;
  }
  beat = fx_max(beat, 0);
  /* Close by it would fill the picture. */
  int wide = fx_min(80 + (beat >> 2) + (far >> (FIX_SHIFT + 1)), 16 + (far >> (FIX_SHIFT - 3)));
  halo(f, t->x + fx_mul(fx_div(dx, far), out), t->y + fx_mul(fx_div(dy, far), out), t->z + fx_mul(fx_div(dz, far), out),
       wide, crystal_colour[st.world], 2 + (beat >> 6), 0);
}

/* What the key would touch now has four small lights going round it: in a room full of
 * things, or beside a boat, one sees which of them is meant. */
static void marked(struct Frame* f, struct Thing* t){
  int y = t->y + (t->kind == THING_LAMP ? 172000 : t->kind == THING_SHARD ? FIX_ONE : t->kind == THING_SIGNAL ? 14000 : FIX_HALF);
  int wide = t->kind == THING_LAMP ? 34000 : 25000;
  for (int k = 0; k < 4; ++k){
    int a = k * 1024 + g_ticks * 14 & ANGLE_MASK;
    halo(f, t->x + fx_mul(fx_cos(a), wide), y + (fx_sin(g_ticks * 22 + k * 2048 & ANGLE_MASK) >> 3), t->z + fx_mul(fx_sin(a), wide), 3, 0xFFF, 6, 0);
  }
}

void things_draw(struct Frame* f){
  int pulse = fx_sin(g_ticks * 26) >> 13;                              /* -8..8 */
  if (thing_near && thing_near->kind != THING_HEART && !book_open()) marked(f, thing_near);
  for (int i = 0; i < thing_count; ++i){
    struct Thing* t = &things[i];
    if (!t->kind) continue;
    if (t->kind == THING_SUN){
      if (t->state) halo(f, t->x, t->y, t->z, 150 + pulse, crystal_colour[st.world], 5, 0);
      else if (rings_only()) halo(f, t->x, t->y, t->z, 24 + pulse, crystal_colour[st.world], 3, 0);
      else breath(f, t);
    } else if (t->kind == THING_HEART && !t->state && all_suns && !rings_only()) breath(f, t);
     else if (t->kind == THING_LAMP && t->state) halo(f, t->x, t->y + 176000, t->z, 40 + (pulse >> 1), 0x59E, 5, 0);
    /* Where nothing shines a dark one would not be seen at all: its wick still glows. */
    else if (t->kind == THING_LAMP && rings_only()) halo(f, t->x, t->y + 176000, t->z, 9 + (pulse >> 2), 0x47C, 3, 0);
    else if (t->kind == THING_MOTE){
      halo(f, t->x, t->y + FIX_HALF, t->z, 26 + pulse, GOLD, 5, 0);
      halo(f, t->x, t->y + FIX_HALF, t->z, 5, PALE, 8, 0);
    } else if (t->kind == THING_SHARD){
      int bob = fx_sin(g_ticks * 18) >> 4;
      int hue = HERE->shards >> t->number & 1;
      halo(f, t->x, t->y + FIX_ONE + bob, t->z, 30 + pulse, crystal_colour[st.world], hue ? 2 : 5, 0);
      halo(f, t->x, t->y + FIX_ONE + bob, t->z, 7, PALE, hue ? 3 : 8, 0);
      if (g_ticks % 12 == 0) spark(t->x + fx_random(&g_seed, 50000) - 25000, t->y + FIX_ONE + fx_random(&g_seed, 50000) - 25000, t->z + fx_random(&g_seed, 50000) - 25000, 0, 260, 0, crystal_colour[st.world], 50, 2);
    } else if (t->kind == THING_FLOWER && away(t) < 14 << FIX_SHIFT) halo(f, t->x, t->y + 40000, t->z, 8, PALE, 2, 0);
    if (t->model < 0 || f->models == DRAWN_MODELS || away(t) > 80 << FIX_SHIFT) continue;
    struct ModelDraw* m = &f->model[f->models];
    f->models += 1;
    m->model = t->model;
    m->pose = t->pose;
    m->x = t->x;
    m->y = t->y;
    m->z = t->z;
    m->yaw = t->yaw;
    m->hue = HUE_OWN;
    m->bright = (unsigned char)(t->kind == THING_GNAWER ? 60 : 0);
    if (t->kind == THING_GNAWER && t->state == GNAWER_DIG){
      halo(f, t->x + fx_cos(t->yaw), t->y + 50000, t->z + fx_sin(t->yaw), 22, 0x36F, 5, 0);
    }
  }
}
