/* What flies through the sandbox (s_mob.h): arrows, thrown spores, a spindle's light, a
 * clodder's head; and blocks that have come loose and tumble.
 *
 * An arrow is drawn as a row of small lights along the way it goes, so that one sees its arc;
 * what sticks in a wall or in the ground can be taken up again. */
#include "s_mob.h"

struct Shot {
  short kind;                        /* 0: a free place */
  short mine;                        /* 1: the player's */
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  int time;
  short stuck;                       /* 1: it sticks in something */
  short harm;
  short what;
  short turn;
};
#define SHOTS 40
static struct Shot shots[SHOTS];

struct Lump {
  short type;                        /* the block; 0: a free place */
  short time;
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  int yaw;
};
#define LUMPS 24
static struct Lump lumps[LUMPS];

#define ARROW_GRAVITY 130
#define BLOCK_GRAVITY 240
#define ARROW_STAYS 3600             /* ticks it sticks there */
#define TAKES_AT 90000               /* so near one picks it up */
#define LUMP_TIME 70

/* ---- lights that arrows have left ---- */

#define ARROW_LIGHTS 24              /* the oldest goes out for a new one */
#define ARROW_REACH 11
static struct Where arrow_lights[ARROW_LIGHTS];
static int arrow_light;

static void light_out(struct Where* w){
  int x;
  int y;
  int z;
  if (w->y && where_at(w, &x, &y, &z)) light_remove(x, y, z);
  w->y = 0;
}

static void light_left(int x, int y, int z){
  if (g_blocks[world_get(x, y, z)].flags & BF_SOLID) return;
  for (int i = 0; i < ARROW_LIGHTS; ++i){
    struct Where* w = &arrow_lights[i];
    if (w->y == y && w->X == win_x + x && w->Z == win_z + z && w->realm == win_realm) return;
  }
  light_out(&arrow_lights[arrow_light]);
  where_is(&arrow_lights[arrow_light], x, y, z);
  arrow_light = (arrow_light + 1) % ARROW_LIGHTS;
  light_add(x, y, z, ARROW_REACH, HUE_WHITE);
}

/* ---- making them ---- */

void shot_new(int kind, int x, int y, int z, int vx, int vy, int vz, int harm, int mine, int what){
  int at = 0;
  for (int i = 0; i < SHOTS; ++i){
    if (!shots[i].kind){
      at = i;
      break;
    }
    if (shots[i].stuck && shots[i].time > shots[at].time) at = i;
  }
  struct Shot* s = &shots[at];
  s->kind = (short)kind;
  s->mine = (short)mine;
  s->x = x;
  s->y = y;
  s->z = z;
  s->vx = vx;
  s->vy = vy;
  s->vz = vz;
  s->time = 0;
  s->stuck = 0;
  s->harm = (short)harm;
  s->what = (short)what;
  s->turn = (short)mob_random(ANGLE_COUNT);
}

void shot_aim(int x, int y, int z, int to_x, int to_y, int to_z, int ticks, int* v){
  v[0] = (to_x - x) / ticks;
  v[1] = (to_y - y) / ticks + BLOCK_GRAVITY * ticks / 2;
  v[2] = (to_z - z) / ticks;
}

void lump_new(int type, int x, int y, int z, int vx, int vy, int vz){
  int at = 0;
  for (int i = 0; i < LUMPS; ++i){
    if (!lumps[i].type){
      at = i;
      break;
    }
    if (lumps[i].time > lumps[at].time) at = i;
  }
  struct Lump* l = &lumps[at];
  l->type = (short)type;
  l->time = 0;
  l->x = x;
  l->y = y;
  l->z = z;
  l->vx = vx;
  l->vy = vy;
  l->vz = vz;
  l->yaw = mob_random(ANGLE_COUNT);
}

void shots_clear(void){
  for (int i = 0; i < SHOTS; ++i) shots[i].kind = 0;
  for (int i = 0; i < LUMPS; ++i) lumps[i].type = 0;
  for (int i = 0; i < ARROW_LIGHTS; ++i) arrow_lights[i].y = 0;
}

void shots_shift(int dx, int dz){
  for (int i = 0; i < SHOTS; ++i){
    shots[i].x -= dx;
    shots[i].z -= dz;
  }
  for (int i = 0; i < LUMPS; ++i){
    lumps[i].x -= dx;
    lumps[i].z -= dz;
  }
}

/* ---- flying ---- */

static int solid(int x, int y, int z){ return g_blocks[world_get(x >> FIX_SHIFT, y >> FIX_SHIFT, z >> FIX_SHIFT)].flags & BF_SOLID; }

/* A creature at a place, or NULL. */
static struct Mob* mob_at(int x, int y, int z, int more){
  for (int i = 0; i < MOBS; ++i){
    struct Mob* m = &mobs[i];
    if (!m->kind || m->state == MS_DIES || mob_hidden(m)) continue;
    struct MobKind* k = &mob_kinds[m->kind];
    if (fx_abs(m->x - x) < k->half + more && fx_abs(m->z - z) < k->half + more && y > m->y - more && y < m->y + k->height + more) return m;
  }
  return NULL;
}

static short shot_colours[11] = {0xFFF, 0xBDF, 0x5AF, 0xFD9, 0xAFF, 0x9C6, 0xFEA, 0xFFF, 0xFFF, 0xFAD, 0x5CF};

/* It has come to a wall or to somebody. */
static void lands(struct Shot* s, struct Mob* m){
  int yaw = fx_atan2(s->vz, s->vx) & ANGLE_MASK;
  if (s->kind == SHOT_WEB){
    web_lands(s->x, s->y, s->z);
    s->kind = 0;
    return;
  }
  if (s->kind == SHOT_BLOCK){
    int bx = (s->x - FIX_HALF) >> FIX_SHIFT;
    int by = s->y >> FIX_SHIFT;
    int bz = (s->z - FIX_HALF) >> FIX_SHIFT;
    dust(bx, by, bz, s->what, 18);
    sound_at(SFX_BREAK_SOFT + hand_voice(s->what), s->x, s->y, s->z, 230);
    if (m) mob_hurt(m, s->harm, yaw, 7000, HOW_BLAST);
    s->kind = 0;
    return;
  }
  if (s->kind == SHOT_SLAG){
    slag_lands(s->x, s->y, s->z);
    if (m) mob_hurt(m, s->harm, yaw, 5000, HOW_FIRE);
    s->kind = 0;
    return;
  }
  if (s->kind == SHOT_SHARD){
    if (fx_near_hypot(s->x - pl.x, s->z - pl.z) > 90000) spark_burst(s->x, s->y, s->z, 0xF9D, 7, 3600, 5);
    sound_at(SFX_DIG_CRYSTAL, s->x, s->y, s->z, 110);
    if (m) mob_hurt(m, s->harm, yaw, 5000, HOW_BLAST);
    s->kind = 0;
    return;
  }
  if (s->kind == SHOT_BOLT || s->kind == SHOT_SPORE){
    if (fx_near_hypot(s->x - pl.x, s->z - pl.z) > 90000) spark_burst(s->x, s->y, s->z, shot_colours[s->kind], 14, 4600, s->kind == SHOT_BOLT ? 6 : 0);
    sound_at(SFX_DIMLING_POP, s->x, s->y, s->z, 180);
    if (m) mob_hurt(m, s->harm, yaw, 4000, s->kind == SHOT_BOLT ? HOW_SPARK : HOW_BLAST);
    s->kind = 0;
    return;
  }
  if (m){
    int how = s->kind == SHOT_EMBER ? HOW_FIRE : s->kind == SHOT_FROST ? HOW_FROST : HOW_ARROW;
    int hurt = mob_hurt(m, s->harm, yaw, 3400, how);
    if (hurt && how == HOW_FROST) m->slow = 240;
    if (hurt && how == HOW_FIRE) mob_burn(m);
    if (!hurt){
      /* It glances off and falls down. */
      s->vx = -s->vx / 5;
      s->vz = -s->vz / 5;
      s->vy = 1500;
      return;
    }
    if (mob_random(2) || s->kind != SHOT_ARROW) s->kind = 0;
    else {
      s->vx = -s->vx / 8;
      s->vz = -s->vz / 8;
      s->vy = 1200;
    }
    return;
  }
  sound_at(SFX_ARROW_HIT, s->x, s->y, s->z, 200);
  if (s->kind == SHOT_EMBER || s->kind == SHOT_FROST) spark_burst(s->x, s->y, s->z, shot_colours[s->kind], 14, 3000, 6);
  if (s->kind == SHOT_LUMEN){
    /* Its shaft breaks; the light stays there. */
    light_left(s->x >> FIX_SHIFT, s->y >> FIX_SHIFT, s->z >> FIX_SHIFT);
    spark_burst(s->x, s->y, s->z, 0xFFB, 16, 3400, 6);
    s->kind = 0;
    return;
  }
  s->stuck = 1;
  s->time = 0;
}

static void shot_tick(struct Shot* s){
  s->time += 1;
  if (s->stuck){
    if (s->time > ARROW_STAYS || !solid(s->x + s->vx, s->y + s->vy, s->z + s->vz)) s->kind = 0;
    else if (s->mine && s->time > 20 && fx_near_hypot(fx_near_hypot(s->x - pl.x, s->z - pl.z), s->y - pl.y - FIX_ONE) < TAKES_AT &&
             !pack_add(ITEM_ARROW + s->kind - SHOT_ARROW, 1)){
      audio_effect(SFX_DROP_0, 90);
      s->kind = 0;
    }
    return;
  }
  if (s->time > (s->kind == SHOT_SHARD ? 52 : 400)){
    s->kind = 0;
    return;
  }
  if (s->kind == SHOT_BLOCK || s->kind == SHOT_WEB || s->kind == SHOT_SLAG) s->vy -= BLOCK_GRAVITY;
  else if (s->kind != SHOT_BOLT && s->kind != SHOT_SHARD) s->vy -= ARROW_GRAVITY;
  /* In steps of a third of a block, so that nothing is jumped over. */
  int pace = fx_near_hypot(fx_near_hypot(s->vx, s->vz), s->vy);
  int steps = pace / 22000 + 1;
  for (int i = 0; i < steps && s->kind && !s->stuck; ++i){
    s->x += s->vx / steps;
    s->y += s->vy / steps;
    s->z += s->vz / steps;
    int more = s->kind == SHOT_BLOCK ? 26000 : s->kind == SHOT_BOLT || s->kind == SHOT_SLAG ? 14000 : 7000;
    if (s->mine){
      struct Mob* m = mob_at(s->x, s->y, s->z, more);
      if (m){
        lands(s, m);
        return;
      }
    } else if (s->kind != SHOT_WEB && !pl.lost && fx_abs(s->x - pl.x) < BODY_HALF + more && fx_abs(s->z - pl.z) < BODY_HALF + more && s->y > pl.y - more && s->y < pl.y + BODY_HEIGHT + more){
      if (fight_dodges()) fight_slipped();
      else {
        sand_hurt(s->harm, s->x - s->vx * 8, s->z - s->vz * 8, 6000);
        g_quake = fx_max(g_quake, 6 + s->harm * 3);
        lands(s, NULL);
        s->kind = 0;
        return;
      }
    }
    if (solid(s->x, s->y, s->z)){
      if (s->kind <= SHOT_LUMEN){
        /* It stops with its shaft outside. */
        s->x -= s->vx / steps;
        s->y -= s->vy / steps;
        s->z -= s->vz / steps;
        s->vx /= steps;
        s->vy /= steps;
        s->vz /= steps;
      }
      lands(s, NULL);
      return;
    }
  }
  if (s->kind == SHOT_SLAG) spark(s->x, s->y, s->z, 0, 0, 0, g_ticks & 1 ? 0x37F : 0x5BF, 18, 4);
  if (s->kind == SHOT_BOLT && g_ticks % 5 == 0) spark(s->x, s->y, s->z, 0, 0, 0, 0xB74, 20, 3);
  if (s->kind <= SHOT_LUMEN && s->mine) spark(s->x, s->y, s->z, 0, 0, 0, shot_colours[s->kind], 9, 2);
  if (s->kind == SHOT_EMBER && (g_ticks & 1)) spark(s->x, s->y, s->z, 0, 400, 0, 0x4AF, 16, 6);
}

int shot_strike(int yaw, int half, int reach){
  int n = 0;
  for (int i = 0; i < SHOTS; ++i){
    struct Shot* s = &shots[i];
    if (!s->kind || s->mine || s->stuck) continue;
    int dx = s->x - pl.x;
    int dz = s->z - pl.z;
    if (fx_near_hypot(dx, dz) > reach + 40000 || fx_abs(s->y - pl.y - FIX_ONE) > 2 * FIX_ONE) continue;
    int off = ((fx_atan2(dz >> 4, dx >> 4) - yaw + 2048) & ANGLE_MASK) - 2048;
    if (fx_abs(off) > half + 300 && fx_near_hypot(dx, dz) > FIX_ONE) continue;
    /* Back along the look, and faster than it came. */
    int pace = fx_max(fx_near_hypot(fx_near_hypot(s->vx, s->vz), s->vy) * 9 / 4, 14000);
    s->vx = fx_mul(look_x, pace);
    s->vy = fx_mul(look_y, pace) + (s->kind == SHOT_BLOCK ? 3000 : 0);
    s->vz = fx_mul(look_z, pace);
    s->x = pl.x + look_x;
    s->y = pl.y + pl.eye + look_y - 9000;
    s->z = pl.z + look_z;
    s->mine = 1;
    s->time = 0;
    s->harm = (short)(s->harm * 2);
    spark_burst(s->x + look_x, s->y + look_y, s->z + look_z, 0xFFF, 10, 6000, 5);
    audio_effect(SFX_COUNTER, 210);
    fight_stop(4);
    n += 1;
  }
  return n;
}

static void lump_tick(struct Lump* l){
  l->time += 1;
  l->vy -= BLOCK_GRAVITY;
  l->yaw += (l->vx + l->vz) >> 6;
  if (solid(l->x + l->vx, l->y + FIX_HALF, l->z)) l->vx = -l->vx / 2;
  if (solid(l->x, l->y + FIX_HALF, l->z + l->vz)) l->vz = -l->vz / 2;
  l->x += l->vx;
  l->z += l->vz;
  int down = solid(l->x, l->y + l->vy, l->z);
  if (!down) l->y += l->vy;
  if ((down && l->vy < 0 && l->vy > -2600) || l->time > LUMP_TIME){
    dust((l->x - FIX_HALF) >> FIX_SHIFT, l->y >> FIX_SHIFT, (l->z - FIX_HALF) >> FIX_SHIFT, l->type, 10);
    sound_at(SFX_BREAK_SOFT + hand_voice(l->type), l->x, l->y, l->z, 90);
    l->type = 0;
    return;
  }
  if (down){
    l->vy = -l->vy / 3;
    l->vx = l->vx * 2 / 3;
    l->vz = l->vz * 2 / 3;
  }
}

void shots_tick(void){
  for (int i = 0; i < SHOTS; ++i) if (shots[i].kind) shot_tick(&shots[i]);
  for (int i = 0; i < LUMPS; ++i) if (lumps[i].type) lump_tick(&lumps[i]);
}

int shot_coming(int* at){
  int best = -1;
  int least = 20 << FIX_SHIFT;
  for (int i = 0; i < SHOTS; ++i){
    struct Shot* s = &shots[i];
    int far = fx_near_hypot(s->x - pl.x, s->z - pl.z);
    if (!s->kind || s->mine || s->stuck || s->kind == SHOT_WEB || far >= least) continue;
    least = far;
    best = i;
    at[0] = s->x;
    at[1] = s->y;
    at[2] = s->z;
    at[3] = s->vx;
    at[4] = s->vy;
    at[5] = s->vz;
  }
  return best;
}

/* ---- the picture ---- */

void shots_draw(struct Frame* f){
  for (int i = 0; i < ARROW_LIGHTS; ++i){
    int x;
    int y;
    int z;
    if (!arrow_lights[i].y || !where_at(&arrow_lights[i], &x, &y, &z)) continue;
    int breath = fx_sin((g_ticks * 40 + i * 700) & ANGLE_MASK) >> 14;
    mob_spot(f, (x << FIX_SHIFT) + FIX_HALF, (y << FIX_SHIFT) + 16000, (z << FIX_SHIFT) + FIX_HALF, 5 + breath, 0xFFB, 7);
  }
  for (int i = 0; i < SHOTS; ++i){
    struct Shot* s = &shots[i];
    if (!s->kind || (s->mine && s->time < 3 && !s->stuck)) continue;     /* not right before the eye */
    int colour = shot_colours[s->kind];
    if (s->kind == SHOT_BLOCK) mob_cube(f, s->what, s->x, s->y - FIX_HALF, s->z, (s->turn + s->time * 60) & ANGLE_MASK, 0);
    else if (s->kind == SHOT_BOLT){
      mob_spot(f, s->x, s->y, s->z, 8, 0x631, 4);
      mob_spot(f, s->x, s->y, s->z, 4, colour, 8);
    } else if (s->kind == SHOT_SLAG){
      mob_spot(f, s->x, s->y, s->z, 9, 0x26D, 5);
      mob_spot(f, s->x, s->y, s->z, 6, 0x6DF, 0);
    } else if (s->kind == SHOT_SHARD) for (int j = 0; j < 4; ++j) mob_spot(f, s->x - s->vx * j * 3 / 4, s->y, s->z - s->vz * j * 3 / 4, j ? 3 : 4, j ? 0xE6B : 0xFFF, j ? 5 - j : 0);
    else if (s->kind == SHOT_SPORE) mob_spot(f, s->x, s->y, s->z, 4, colour, 0);
    else if (s->kind == SHOT_WEB) for (int j = 0; j < 7; ++j){
      int a = (j * 585 + s->time * 90) & ANGLE_MASK;
      int wide = j == 6 ? 0 : 9000 + s->time * 500;
      mob_spot(f, s->x + fx_mul(fx_cos(a), wide), s->y + (j & 1 ? 3000 : -3000), s->z + fx_mul(fx_sin(a), wide), 2, colour, 0);
    }
    else {
      int pace = fx_max(fx_near_hypot(fx_near_hypot(s->vx, s->vz), s->vy), 64);
      int step = 6200;                                                 /* the shaft: eight pieces, 0.75 blocks */
      int dx = fx_mul(fx_div(s->vx, pace), step);
      int dy = fx_mul(fx_div(s->vy, pace), step);
      int dz = fx_mul(fx_div(s->vz, pace), step);
      for (int k = 0; k < 8; ++k) mob_spot(f, s->x - dx * k, s->y - dy * k, s->z - dz * k, k > 5 || k == 0 ? 2 : 1, k == 0 ? colour : k > 5 ? 0xCCE : 0x48A, k == 0 && s->kind != SHOT_ARROW ? 7 : 0);
    }
  }
  for (int i = 0; i < LUMPS; ++i) if (lumps[i].type) mob_cube(f, lumps[i].type, lumps[i].x, lumps[i].y, lumps[i].z, lumps[i].yaw & ANGLE_MASK, 0);
}
