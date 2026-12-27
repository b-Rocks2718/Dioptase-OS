/* What signs do: at a place, to the player, set down on a face; the great words; fire,
 * steam and lights that stay for a while; and the way that HELLO shows. */
#include "game.h"
#include "body.h"
#include "life.h"
#include "ending.h"

struct Rune runes[RUNES_MAX];
struct Patch patches[PATCHES_MAX];
struct Beast* g_spared;
int g_stop;

#define REACH 137626                 /* 2.1 m: how far a sign works round where it lands */

/* The way that HELLO shows; see trail_begin. */
static int trail[144];               /* x, y, z of each place */
static int trail_count;
static int trail_age;                /* ticks since somebody called, 0 not */
static void trail_tick(void);

/* ---- Patches ---- */

struct Patch* patch_new(int kind, int x, int y, int z, int zone, int reach, int ticks, int by){
  int k = 0;
  for (int i = 0; i < PATCHES_MAX; ++i){
    if (!patches[i].kind){
      k = i;
      break;
    }
    if (patches[i].left < patches[k].left) k = i;
  }
  struct Patch* p = &patches[k];
  p->kind = (short)kind;
  p->zone = (short)zone;
  p->x = x;
  p->y = y;
  p->z = z;
  p->reach = reach;
  p->left = ticks;
  p->whole = ticks;
  p->by = by;
  return p;
}

/* How far a creature's middle is from a place. */
static int beast_from(struct Beast* b, int x, int y, int z){
  return fx_near_hypot(fx_near_hypot(b->m.x - x, b->m.y - y), b->m.z + FROM_UNITS(b->m.height) / 2 - z) - FROM_UNITS(b->m.radius);
}

/* Age active ground patches, dealing periodic fire/steam harm, emitting sparks, and granting shadow cover. */
static void patches_tick(void){
  for (int i = 0; i < PATCHES_MAX; ++i){
    struct Patch* p = &patches[i];
    if (!p->kind) continue;
    if (--p->left <= 0){
      p->kind = 0;
      continue;
    }
    if (p->kind == PATCH_FIRE || p->kind == PATCH_STEAM){
      if (g_ticks % 30 == i % 30){
        for (int k = 0; k < BEASTS_MAX; ++k){
          struct Beast* b = &beasts[k];
          if (!b->kind || b->mood >= MOOD_CALM || beast_from(b, p->x, p->y, p->z) > p->reach) continue;
          if (p->by == BY_PLAYER) beast_hurt(b, 1, p->x, p->y, p->z);
          if (p->kind == PATCH_FIRE) b->burning = 90;
        }
        if (p->by == BY_BEAST && fx_near_hypot(pl.m.x - p->x, pl.m.y - p->y) < p->reach && fx_abs(pl.m.z - p->z) < M(1) && !pl.burning) player_hurt(2, p->x, p->y, 1500);
      }
      if (p->kind == PATCH_FIRE) hum_at(HUM_FIRE, p->x, p->y, p->z, 150);
      if (p->kind == PATCH_FIRE && g_ticks % 4 == i % 4){
        int a = g_ticks * 13007 + i * 9000;
        int r = (g_ticks * 7919 & 0xFFFF) * (p->reach >> 8) >> 8;
        spark_new(p->x + BYDIR(r, fx_cos(a)), p->y + BYDIR(r, fx_sin(a)), p->z, 0, 0, 1500, 26, 22, g_ticks & 4 ? 0x16F : 0x3BF, SPARK_FLOAT);
      } else if (p->kind == PATCH_STEAM && g_ticks % 3 == 0){
        int a = g_ticks * 11003 + i * 9000;
        int r = (g_ticks * 7919 & 0xFFFF) * (p->reach >> 8) >> 8;
        spark_new(p->x + BYDIR(r, fx_cos(a)), p->y + BYDIR(r, fx_sin(a)), p->z, 0, 0, 900, 50, 150, 0x222, SPARK_FLOAT);
      }
    } else if (p->kind == PATCH_SHADOW && fx_near_hypot(pl.m.x - p->x, pl.m.y - p->y) < p->reach) pl.unseen = fx_max(pl.unseen, 2);
  }
}

/* A cloud that boils up from the ground, thins out over a man's height and starts anew. */
static void steam_draw(struct Frame* f, struct Patch* p, int k){
  for (int q = 0; q < 34; ++q){
    int up = (g_ticks + q * 47) % 150;
    int a = q * 25033 + g_ticks * (q & 1 ? 60 : -45);
    int r = p->reach / 12 * (q * 5 % 11 + 1);
    int x = p->x + BYDIR(r, fx_cos(a));
    int y = p->y + BYDIR(r, fx_sin(a));
    int thick = fx_min(fx_min(up / 3, (150 - up) / 10), 7) * k / 30;
    int far = fx_near_hypot(x - f->scene.cam.x, y - f->scene.cam.y);
    /* A puff right before the eye would cover the whole picture, and cost as much as all of it. */
    if (far > CM(90)) glow_add(f, x, y, p->z + CM(2) * up, fx_min(150 + up * 2, far >> 11), dimmed_colour(0xEDC, thick), GLOW_ROUND, 0);
  }
}

/* Add dynamic glims and bobbing glows to the frame for active fire and light patches. */
static void patches_draw(struct Frame* f){
  for (int i = 0; i < PATCHES_MAX; ++i){
    struct Patch* p = &patches[i];
    int k = fx_min(p->left, 30);
    if (!p->kind) continue;
    if (p->kind == PATCH_FIRE){
      glim_add(f, p->x, p->y, p->z + 40000, p->reach * 3, (300 + (g_ticks * 37 & 63)) * k / 30, 130 * k / 30, 25 * k / 30, p->zone);
      flames_draw(f, p->x, p->y, p->z, p->reach * 3 / 5, CM(105) * k / 30, fx_clamp(p->reach / CM(20), 4, 8), i);
    } else if (p->kind == PATCH_STEAM) steam_draw(f, p, k);
    else if (p->kind == PATCH_LIGHT){
      int bob = fx_sin(g_ticks * 400 + i * 7000) >> 2;
      glow_add(f, p->x, p->y, p->z + bob, 70, dimmed_colour(0x8CF, k / 2), GLOW_ROUND, 0);
      glow_add(f, p->x, p->y, p->z + bob, 18, 0xDFF, GLOW_ROUND, 0);
      glim_add(f, p->x, p->y, p->z + bob, p->reach, 290 * k / 30, 246 * k / 30, 172 * k / 30, p->zone);
    }
  }
}

/* ---- At a place ---- */

void act_at(int sign, int x, int y, int z, int* n, int zone, int by){
  int did = things_sign(sign, x, y, z, n, zone, by);
  did |= realm_sign(sign, x, y, z);
  if (by == BY_PLAYER) life_sign(sign, x, y, z);
  /* Loose bodies. */
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* b = &loose[i];
    if (!b->kind || b->held) continue;
    int far = fx_near_hypot(fx_near_hypot(b->x - x, b->y - y), b->z + FROM_UNITS(g_loose[b->kind].height) / 2 - z) - FROM_UNITS(g_loose[b->kind].radius);
    if (far < REACH / 2) did |= loose_sign(b, sign, by == BY_PLAYER ? pl.m.x : x, by == BY_PLAYER ? pl.m.y : y, z, by);
  }
  /* Creatures round it. */
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b == g_spared || b->mood == MOOD_DEAD) continue;
    int reach = sign == SIGN_LIGHT || sign == SIGN_DARK || sign == SIGN_WAKE ? REACH * 2 : REACH;
    if (beast_from(b, x, y, z) < reach) did |= beast_sign(b, sign, by, x, y, z);
  }
  /* The player, if it lands near them. */
  int near = fx_near_hypot(fx_near_hypot(pl.m.x - x, pl.m.y - y), player_z(60000) - z);
  if (sign == SIGN_PUSH && near < CM(260) && !pl.heavy){
    /* Thrown away from it: down at one's own feet it is a leap. */
    int dx = pl.m.x - x;
    int dy = pl.m.y - y;
    int dz = (player_z(70000) - z) * player_up();
    int far = fx_max(fx_hypot3(dx, dy, dz), 6000);
    pl.m.vx += fx_mul(fx_div(dx, far), 9000);
    pl.m.vy += fx_mul(fx_div(dy, far), 9000);
    pl.m.vz = fx_max(pl.m.vz, 0) + fx_max(fx_mul(fx_div(dz, far), 11500), 2500);
    pl.m.ground = 0;
    pl.fell = 0;
  } else if (sign == SIGN_PULL && by == BY_PLAYER){
    /* A ring holds: it draws the player. */
    for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
      if (g_region.things[i].kind != THING_RING) continue;
      if (fx_near_hypot(fx_near_hypot(items[i].x - x, items[i].y - y), items[i].z - z) > CM(170)) continue;
      pl.drawn = 90;
      pl.drawn_to[0] = items[i].x;
      pl.drawn_to[1] = items[i].y;
      pl.drawn_to[2] = items[i].z - CM(150);
      did = 1;
      break;
    }
  } else if (sign == SIGN_LIGHT){
    /* A good step before what it has struck: nearer, it would only make that white. */
    patch_new(PATCH_LIGHT, x + BYDIR(38000, n[0]), y + BYDIR(38000, n[1]), z + BYDIR(38000, n[2]), zone, M(11), 3600, by);
    sound_at(SFX_LIGHT_ON, x, y, z, 160);
  } else if (sign == SIGN_DARK){
    for (int i = 0; i < PATCHES_MAX; ++i)
      if (patches[i].kind == PATCH_LIGHT && fx_near_hypot(patches[i].x - x, patches[i].y - y) < M(4)) patches[i].left = fx_min(patches[i].left, 20);
    sound_at(SFX_DARK_OUT, x, y, z, 160);
  } else if (sign == SIGN_FIRE){
    if (n[2] > 8000 || by == BY_BEAST) patch_new(PATCH_FIRE, x, y, z, zone, CM(120), 200, by);
    sound_at(SFX_FIRE_CATCH, x, y, z, 200);
  } else if (sign == SIGN_COLD){
    /* On water it makes a floe. */
    int water = 0;
    region_zone(x, y, z - 3000, zone, &water);
    if (water){
      loose_new(LOOSE_FLOE, x, y, z - 9000, 0, -1);
      for (int i = 0; i < LOOSE_MAX; ++i) if (loose[i].kind == LOOSE_FLOE && !loose[i].life) loose[i].life = 1500;
    }
    dust_burst(x, y, z, 0xFEC, 18, 2600);
    sound_at(SFX_COLD_FREEZE, x, y, z, 190);
  } else if (sign == SIGN_PUSH) sound_at(SFX_PUSH_HIT, x, y, z, 210);
  else if (sign == SIGN_PULL) sound_at(SFX_PULL_DRAG, x, y, z, 170);
  else if (sign == SIGN_FALL) sound_at(SFX_FALL_SHOCK, x, y, z, 170);
  else if (sign == SIGN_WAKE) sound_at(SFX_WAKE_RING, x, y, z, 170);
  else if (sign == SIGN_SLEEP) sound_at(SFX_SLEEP_HUSH, x, y, z, 170);
  else if (sign == SIGN_RISE) sound_at(SFX_RISE_PILLAR, x, y, z, 130);
  g_spared = NULL;
}

/* ---- To oneself ---- */

#define PAST 64
/* Where the player was in the last seconds, for BEFORE. */
struct Moment {
  int x;
  int y;
  int z;
  int yaw;
  int flames;
  int over;
};
static struct Moment past[PAST];
static int past_at;

/* Record a player snapshot every four ticks (15 Hz) into the 4-second BEFORE ring buffer. */
static void past_tick(void){
  if (g_ticks % 4 || pl.dead || pl.climb) return;
  struct Moment* m = &past[past_at];
  m->x = pl.m.x;
  m->y = pl.m.y;
  m->z = pl.m.z;
  m->yaw = pl.yaw;
  m->flames = pl.flames;
  m->over = pl.over;
  past_at = (past_at + 1) % PAST;
}

/* Back to a place, in a rush of light. */
static void go_back(int x, int y, int z, int yaw, int over){
  spark_burst(pl.m.x, pl.m.y, player_z(60000), 0xDD2, 30, 4000, 5);
  player_over(over);
  pl.m.x = pl.px = x;
  pl.m.y = pl.py = y;
  pl.m.z = z;
  player_fit();
  pl.pz = pl.m.z;
  pl.m.vx = 0;
  pl.m.vy = 0;
  pl.m.vz = 0;
  pl.yaw = yaw;
  pl.safe = fx_max(pl.safe, 20);
  ring_burst(x, y, player_z(60000), 0xDD2, 500);
  audio_effect(SFX_BEFORE_MEND, 200);
}

void act_self(int sign){
  struct SignKind* k = &g_sign[sign];
  flare(pl.m.x, pl.m.y, player_z(70000), M(6), k->r, k->g, k->b, 30, pl.zone);
  life_sign(sign, pl.m.x, pl.m.y, player_z(60000));
  if (realm_self(sign)) return;
  if (sign == SIGN_LIGHT) pl.glow = 2400;
  else if (sign == SIGN_DARK){
    pl.unseen = 540;
    pl.glow = 0;
  } else if (sign == SIGN_PUSH){
    int dir[3];
    player_look(dir);
    pl.m.vx = BYDIR(11000, dir[0]);
    pl.m.vy = BYDIR(11000, dir[1]);
    pl.m.vz = fx_max(6200 + BYDIR(6500, dir[2]) * player_up(), 2500);
    pl.m.ground = 0;
    pl.fell = 0;
    pl.air = 20;
    audio_effect(SFX_PUSH_HIT, 200);
  } else if (sign == SIGN_PULL){
    for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i)
      if (g_region.things[i].kind == THING_CRYSTAL && items[i].state != 1 && fx_near_hypot(items[i].x - pl.m.x, items[i].y - pl.m.y) < M(14) && fx_abs(items[i].z - pl.m.z) < M(6)) items[i].p[0] = 1;
    for (int i = 0; i < LOOSE_MAX; ++i)
      if (loose[i].kind && fx_near_hypot(loose[i].x - pl.m.x, loose[i].y - pl.m.y) < M(8) && fx_abs(loose[i].z - pl.m.z) < M(3)) loose_sign(&loose[i], SIGN_PULL, pl.m.x, pl.m.y, pl.m.z, BY_PLAYER);
  } else if (sign == SIGN_OPEN) pl.sees = 1200;
  else if (sign == SIGN_CLOSE){
    if (pl.flames < flames_most()) pl.mend = 50;
  } else if (sign == SIGN_FIRE) pl.burning = 720;
  else if (sign == SIGN_COLD) pl.ice = 1200;
  else if (sign == SIGN_RISE){
    pl.feather = 330;
    pl.heavy = 0;
    if (pl.m.vz < 4200) pl.m.vz = 4200;
    pl.m.ground = 0;
    pl.fell = 0;
  } else if (sign == SIGN_FALL){
    pl.heavy = 720;
    pl.feather = 0;
    if (!pl.m.ground) pl.m.vz = -20000;
  } else if (sign == SIGN_WAKE){
    pl.swift = 720;
    pl.asleep = 0;
  } else if (sign == SIGN_SLEEP) player_sleeps();
  else if (sign == SIGN_AFTER){
    pl.skip = 48;
    audio_effect(SFX_AFTER_GROW, 160);
  } else if (sign == SIGN_BEFORE){
    /* To the sign that was set down for this, or to four seconds ago. */
    for (int i = 0; i < RUNES_MAX; ++i){
      struct Rune* r = &runes[i];
      if (r->sign != SIGN_BEFORE || r->by != BY_PLAYER || !r->left || r->n[2] < 8000) continue;
      go_back(r->x, r->y, r->z + 1000, pl.yaw, 0);
      r->left = 1;
      return;
    }
    struct Moment* m = &past[(past_at + PAST - 60) % PAST];
    if (m->flames){
      int flames = fx_max(m->flames, pl.flames);
      go_back(m->x, m->y, m->z, m->yaw, m->over);
      pl.flames = fx_min(flames, flames_most());
      for (int i = 0; i < PAST; ++i) past[i].flames = 0;
    }
  } else if (sign == SIGN_HELLO){
    trail_begin();
    for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind && beast_from(&beasts[i], pl.m.x, pl.m.y, pl.m.z) < M(14)) beast_sign(&beasts[i], sign, BY_PLAYER, pl.m.x, pl.m.y, pl.m.z);
    realm_sign(sign, pl.m.x, pl.m.y, pl.m.z);
  } else if (sign == SIGN_GOODBYE){
    for (int i = 0; i < BEASTS_MAX; ++i) if (beasts[i].kind && beast_from(&beasts[i], pl.m.x, pl.m.y, pl.m.z) < M(10)) beast_sign(&beasts[i], sign, BY_PLAYER, pl.m.x, pl.m.y, pl.m.z);
    realm_sign(sign, pl.m.x, pl.m.y, pl.m.z);
  }
}

/* ---- Set down ---- */

#define SET_REACH 196608             /* 3 m */
#define RUNES_OWN 3

/* Wipe all placed runes, active patches, BEFORE history, and the GREAT_STOP freeze on region change. */
void runes_clear(void){
  for (int i = 0; i < RUNES_MAX; ++i) runes[i].left = 0;
  for (int i = 0; i < PATCHES_MAX; ++i) patches[i].kind = 0;
  for (int i = 0; i < PAST; ++i) past[i].flames = 0;
  g_stop = 0;
  greats_clear();
}

int act_set(int sign, int sign2){
  int eye[3];
  int dir[3];
  int to[3];
  struct Sweep s;
  player_eye(eye);
  player_look(dir);
  for (int k = 0; k < 3; ++k) to[k] = eye[k] + BYDIR(SET_REACH, dir[k]);
  clip_ray(&s, eye, to, CLIP_BODY | CLIP_WORLD);
  if (!s.hit){
    /* Into the air: on the ground under where one points. */
    int down[3];
    for (int k = 0; k < 3; ++k) eye[k] = eye[k] + BYDIR(M(2), dir[k]);
    down[0] = eye[0];
    down[1] = eye[1];
    down[2] = eye[2] - M(4) * player_up();
    clip_ray(&s, eye, down, CLIP_BODY | CLIP_WORLD);
    if (!s.hit) return 0;
  }
  if (sign == SIGN_RISE && s.hit == HIT_PIECE && thing_lifts(s.what)){
    /* What can rise by itself does: no stone grows on the floor of a lift. */
    act_at(sign, s.x, s.y, s.z, s.n, pl.zone, BY_PLAYER);
    if (sign2 != SIGN_NONE) act_at(sign2, s.x, s.y, s.z, s.n, pl.zone, BY_PLAYER);
    return 1;
  }
  if (sign == SIGN_RISE){
    /* Stone grows out of it: a pillar, a ledge. */
    struct Loose* b = loose_new(s.n[2] > 8000 ? LOOSE_PILLAR : LOOSE_LEDGE, s.x - (s.n[2] > 8000 ? 0 : BYDIR(20000, -s.n[0])), s.y - (s.n[2] > 8000 ? 0 : BYDIR(20000, -s.n[1])), s.z, fx_atan2(s.n[1], s.n[0]), -1);
    if (b){
      b->life = 1500;
      if (b->kind == LOOSE_PILLAR){
        b->rise = FROM_UNITS(g_loose[LOOSE_PILLAR].height);
        b->z -= b->rise;
      }
      audio_effect(SFX_RISE_PILLAR, 220);
      dust_burst(s.x, s.y, s.z, 0x677, 24, 2600);
    }
    if (sign2 != SIGN_NONE) act_at(sign2, s.x, s.y, s.z, s.n, pl.zone, BY_PLAYER);
    return 1;
  }
  /* At most three of one's own: the oldest goes. */
  int own = 0;
  int oldest = -1;
  int place = -1;
  for (int i = 0; i < RUNES_MAX; ++i){
    if (!runes[i].left){
      if (place < 0) place = i;
    } else if (runes[i].by == BY_PLAYER){
      own += 1;
      if (oldest < 0 || runes[i].left < runes[oldest].left) oldest = i;
    }
  }
  if (own >= RUNES_OWN) place = oldest;
  if (place < 0) return 0;
  struct Rune* r = &runes[place];
  r->sign = (short)sign;
  r->sign2 = (short)sign2;
  r->x = s.x + BYDIR(1200, s.n[0]);
  r->y = s.y + BYDIR(1200, s.n[1]);
  r->z = s.z + BYDIR(1200, s.n[2]);
  for (int k = 0; k < 3; ++k) r->n[k] = s.n[k];
  if (s.n[2] > 8000 || s.n[2] < -8000){
    r->right[0] = fx_sin(pl.yaw);
    r->right[1] = -fx_cos(pl.yaw);
    r->right[2] = 0;
    r->up[0] = fx_cos(pl.yaw);
    r->up[1] = fx_sin(pl.yaw);
    r->up[2] = 0;
  } else {
    int yaw = fx_atan2(s.n[1], s.n[0]);
    r->right[0] = -fx_sin(yaw);
    r->right[1] = fx_cos(yaw);
    r->right[2] = 0;
    r->up[0] = 0;
    r->up[1] = 0;
    r->up[2] = 16384;
  }
  r->zone = (short)pl.zone;
  r->wait = 45;
  r->by = BY_PLAYER;
  r->left = sign == SIGN_LIGHT ? 7200 : sign == SIGN_CLOSE ? 660 : sign == SIGN_BEFORE ? 7200 : 2400;
  /* It also does at once what it does where it lands, unless it is a trap. */
  if (sign == SIGN_AFTER || sign == SIGN_OPEN || sign == SIGN_BEFORE) act_at(sign, r->x, r->y, r->z, r->n, r->zone, BY_PLAYER);
  if (sign == SIGN_FIRE) patch_new(PATCH_FIRE, r->x, r->y, r->z, r->zone, CM(170), 600, BY_PLAYER);
  if (sign == SIGN_DARK) patch_new(PATCH_SHADOW, r->x, r->y, r->z, r->zone, CM(260), 2400, BY_PLAYER);
  return 1;
}

int runes_bar(int x0, int y0, int x1, int y1, int z){
  for (int i = 0; i < RUNES_MAX; ++i){
    struct Rune* r = &runes[i];
    if (!r->left || r->sign != SIGN_CLOSE || r->n[2] < 8000 || fx_abs(z - r->z) > M(3)) continue;
    /* The wall stands across the way one looked. */
    int d0 = BYDIR(x0 - r->x, r->up[0]) + BYDIR(y0 - r->y, r->up[1]);
    int d1 = BYDIR(x1 - r->x, r->up[0]) + BYDIR(y1 - r->y, r->up[1]);
    int side = BYDIR(x1 - r->x, r->right[0]) + BYDIR(y1 - r->y, r->right[1]);
    if ((d0 ^ d1) < 0 && fx_abs(side) < CM(170)) return 1;
  }
  return 0;
}

/* Something has come upon a sign. b: a creature, or NULL for the player. */
static void rune_works(struct Rune* r, struct Beast* b){
  int sign = r->sign;
  if (sign == SIGN_PUSH){
    if (b){
      b->m.vx += BYDIR(16000, r->n[0]);
      b->m.vy += BYDIR(16000, r->n[1]);
      b->m.vz = BYDIR(15000, r->n[2]);
      b->m.ground = 0;
      b->stunned = 70;
    } else {
      pl.m.vx += BYDIR(15000, r->n[0]);
      pl.m.vy += BYDIR(15000, r->n[1]);
      pl.m.vz = fx_max(BYDIR(14900, r->n[2]) * player_up(), 4000);
      pl.m.ground = 0;
      pl.fell = 0;
      pl.air = 20;
    }
    sound_at(SFX_PUSH_HIT, r->x, r->y, r->z, 230);
    ring_burst(r->x, r->y, r->z, g_sign[sign].colour, 300);
    r->wait = 30;
  } else if (b){
    beast_sign(b, sign, r->by, r->x, r->y, r->z);
    if (r->sign2 != SIGN_NONE) beast_sign(b, r->sign2, r->by, r->x, r->y, r->z);
    ring_burst(r->x, r->y, r->z, g_sign[sign].colour, 300);
    r->wait = 90;
    if (sign == SIGN_COLD || sign == SIGN_SLEEP) r->left = fx_min(r->left, 300);
  }
}

/* Step BEFORE history, the HELLO trail, patches, and active runes that react to players, beasts, or loose bodies. */
void runes_tick(void){
  past_tick();
  trail_tick();
  greats_tick();
  patches_tick();
  for (int i = 0; i < RUNES_MAX; ++i){
    struct Rune* r = &runes[i];
    if (!r->left) continue;
    r->left -= 1;
    if (r->wait){
      r->wait -= 1;
      continue;
    }
    if (r->sign == SIGN_LIGHT || r->sign == SIGN_BEFORE || r->sign == SIGN_CLOSE || r->sign == SIGN_DARK) continue;
    int reach = r->sign == SIGN_FALL || r->sign == SIGN_AFTER ? CM(260) : CM(95);
    if (r->sign == SIGN_PUSH && fx_near_hypot(pl.m.x - r->x, pl.m.y - r->y) < CM(70) && fx_abs(pl.m.z - r->z) < CM(60) && !pl.dead) rune_works(r, NULL);
    for (int k = 0; k < BEASTS_MAX; ++k){
      struct Beast* b = &beasts[k];
      if (!b->kind || b->mood >= MOOD_CALM || b->burst) continue;
      int far = fx_near_hypot(b->m.x - r->x, b->m.y - r->y);
      if (r->sign == SIGN_PULL && far < M(5) && far > CM(80) && fx_abs(b->m.z - r->z) < M(2) && g_beast[b->kind].heavy < 2){
        b->m.vx += fx_div(r->x - b->m.x, far) >> 5;
        b->m.vy += fx_div(r->y - b->m.y, far) >> 5;
        b->slowed = 20;
      } else if (r->sign == SIGN_WAKE && far < M(16) && b->mood < MOOD_WIND){
        /* It rings, and they go there. */
        b->seen_x = r->x;
        b->seen_y = r->y;
        b->seen_z = r->z;
        b->seen_ago = 0;
        if (b->mood == MOOD_REST) beast_mood(b, MOOD_LOOK);
      } else if (far < reach + FROM_UNITS(b->m.radius) && b->m.z < r->z + CM(150) && b->m.z + FROM_UNITS(b->m.height) > r->z - CM(20) && r->sign != SIGN_WAKE){
        rune_works(r, b);
        if (r->wait) break;
      }
    }
    for (int k = 0; k < LOOSE_MAX && r->sign == SIGN_PUSH && !r->wait; ++k){
      struct Loose* b = &loose[k];
      if (!b->kind || b->life || fx_near_hypot(b->x - r->x, b->y - r->y) > CM(90) || fx_abs(b->z - r->z) > CM(50)) continue;
      loose_push(b, BYDIR(20000, r->n[0]), BYDIR(20000, r->n[1]), BYDIR(17000, r->n[2]), r->by);
      r->wait = 40;
    }
    if (r->sign == SIGN_WAKE && g_ticks % 50 == 0) sound_at(SFX_WAKE_RING, r->x, r->y, r->z, 130);
  }
}

/* ---- Great words ---- */

void act_great(int great, int x, int y, int z, int zone){
  int reach = great == GREAT_FLASH ? M(16) : great == GREAT_QUAKE ? M(10) : great == GREAT_DREAM ? M(9) : great == GREAT_BITE ? M(3) : CM(380);
  audio_moment(MOMENT_GREAT_WORD, great);
  audio_effect(SFX_GREAT_FLASH + great, 255);
  flare(x, y, z, M(15), 480, 480, 480, 50, zone);
  ring_burst(x, y, z, 0xFFF, 800);
  spark_burst(x, y, z, 0xDFF, 50, 8000, 6);
  things_great(great, x, y, z);
  great_begin(great, x, y, z);
  if (great == GREAT_STOP){
    g_stop = 330;
    return;
  }
  if (great == GREAT_STEAM) patch_new(PATCH_STEAM, x, y, z, zone, M(4), 420, BY_PLAYER);
  if (great == GREAT_QUAKE) g_quake = 50;
  if (great == GREAT_FLASH) pl.glow = fx_max(pl.glow, 200);
  struct Beast* nearest = NULL;
  int far = 0x7FFFFFFF;
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* b = &beasts[i];
    if (!b->kind || b->mood >= MOOD_CALM) continue;
    int d = beast_from(b, x, y, z);
    if (d > reach) continue;
    if (great == GREAT_BITE){
      if (d < far){
        far = d;
        nearest = b;
      }
    } else beast_great(b, great, x, y, z);
  }
  if (nearest) beast_great(nearest, great, x, y, z);
}

/* ---- HELLO ---- */

#define TRAIL 48

void trail_begin(void){
  int to[3];
  if (ending_morning() || st.region == REGION_SMALL) return;
  trail_count = 0;
  trail_age = 1;
  if (!realm_goal(&to[0], &to[1], &to[2])) return;
  int from = way_node(pl.m.x, pl.m.y, pl.m.z);
  int goal = way_node(to[0], to[1], to[2]);
  int steps = from >= 0 && goal >= 0 ? way_find(from, goal) : -1;
  if (steps > 0){
    for (int k = 1; k <= steps && trail_count < TRAIL; ++k){
      int* p = &trail[trail_count * 3];
      if (!way_step(k, &p[0], &p[1], &p[2])) break;
      trail_count += 1;
    }
  } else {
    /* No way is known: straight there, through the walls. */
    for (int k = 1; k < 20; ++k){
      int* p = &trail[trail_count * 3];
      p[0] = pl.m.x + (to[0] - pl.m.x) / 40 * k;
      p[1] = pl.m.y + (to[1] - pl.m.y) / 40 * k;
      p[2] = pl.m.z + (to[2] - pl.m.z) / 40 * k;
      trail_count += 1;
    }
  }
}

/* Ticks until the last of it has gone out. */
static int trail_whole(void){ return 20 + trail_count * 9 + 170; }

/* Advance the HELLO path ripple timer, firing the distant answer call at tick 70 and clearing once faded. */
static void trail_tick(void){
  if (!trail_age) return;
  if (++trail_age == 70) audio_call(CALL_HELLO_ANSWER, 200);
  if (trail_age > trail_whole()) trail_age = 0;
}

void trail_draw(struct Frame* f){
  if (!trail_age) return;
  /* It sets out at the player's feet, five metres a second, and behind it the stone goes on
   * shining until it has long been gone. */
  int at = (trail_age - 20) / 9;
  int fade = fx_min(trail_whole() - trail_age, 90);
  for (int k = 0; k < trail_count && k <= at; ++k){
    int* p = &trail[k * 3];
    int behind = at - k;
    int bright = fx_max(16 - behind, 9 + (fx_sin(trail_age * 900 - k * 5000) >> 13)) * fade / 90;
    glow_add(f, p[0], p[1], p[2] + 7000, behind < 3 ? 48 : 25, dimmed_colour(0x7E6, bright), GLOW_ROUND, 0);
    if (k == at || (at >= trail_count && k == trail_count - 1)) glim_add(f, p[0], p[1], p[2] + 40000, M(6), 90, 330, 190, pl.zone);
  }
}

/* Submit active patches, the HELLO trail, and placed runes (with glims and CLOSE light-bar walls) to the frame. */
void runes_draw(struct Frame* f){
  patches_draw(f);
  greats_draw(f);
  trail_draw(f);
  for (int i = 0; i < RUNES_MAX; ++i){
    struct Rune* r = &runes[i];
    int at[3];
    if (!r->left) continue;
    int k = r->left < 60 ? r->left * 16 / 60 : r->wait ? 7 : 12 + ((g_ticks >> 3) & 3);
    at[0] = r->x;
    at[1] = r->y;
    at[2] = r->z;
    struct SignKind* s = &g_sign[r->sign];
    sign_draw(f, r->sign, at, r->right, r->up, CM(42), 5 * 256, dimmed_colour(s->colour, k), 0);
    if (r->sign2 != SIGN_NONE) sign_draw(f, r->sign2, at, r->right, r->up, CM(60), 5 * 256, dimmed_colour(g_sign[r->sign2].colour, k), 0);
    /* A lasting light hangs a little way off, or the wall behind it would be one white patch. */
    int off = r->sign == SIGN_LIGHT ? CM(70) : 20000;
    int part = r->sign == SIGN_LIGHT ? k * 3 / 4 : k;
    glim_add(f, r->x + BYDIR(off, r->n[0]), r->y + BYDIR(off, r->n[1]), r->z + BYDIR(off, r->n[2]), r->sign == SIGN_LIGHT ? M(9) : M(3), s->r * part >> 4, s->g * part >> 4, s->b * part >> 4, r->zone);
    if (r->sign == SIGN_CLOSE && r->n[2] > 8000){
      /* A wall of light: bars across the way. */
      for (int q = -4; q <= 4 && f->strokes < STROKES_MAX; ++q){
        struct Stroke* w = &f->stroke[f->strokes++];
        w->x0 = r->x + BYDIR(CM(38) * q, r->right[0]);
        w->y0 = r->y + BYDIR(CM(38) * q, r->right[1]);
        w->z0 = r->z;
        w->x1 = w->x0;
        w->y1 = w->y0;
        w->z1 = r->z + CM(230);
        w->size = 5;
        w->colour = (short)dimmed_colour(s->colour, k * 3 / 4);
        w->over = 0;
      }
    }
  }
}
