/* Creatures of the Sea: shoals of air-swimming stone fish, and the great
 * fish that glides between the waves and guards the deep basin. */
#include "minds.h"
#include "nightmare.h"

/* Saved slots shared with r_sea.c via region_own(). */
#define SEA_TIDE 0
#define SEA_TIDE_U 1
#define SEA_LIGHTHOUSE 6
#define SEA_BOSS 9
#define SEA_BELLY 10
#define SEA_RET_X 11
#define SEA_RET_Y 12
#define SEA_RET_Z 13
#define SEA_COUGH 14

/* ---- Fish ----
 * Shoals of five to seven that wheel through the air as one body, dart one
 * after another after grinding their teeth, follow anything moving in a line,
 * drop happily into water when led there, float belly up on SLEEP, and fall
 * and shatter on COLD. */
#define FISH_FOLLOW 16               /* swimming along a moving light or sign */
#define FISH_PLUNGE 17               /* diving down into water to become calm */
#define FISH_WIND 46                 /* ticks of announced teeth-grinding before a dart */
#define FISH_DART_TICKS 26

/* Return 1 if (x, y, z) lies over real water in the Sea, writing its surface height to *wz. */
static int fish_water_below(struct Beast* b, int x, int y, int z, int* wz){
  int water = 0;
  for (int drop = 0; drop <= M(6); drop += M(1)){
    int zone = region_zone(x, y, z - drop, b->zone, &water);
    if (zone >= 0 && water){
      *wz = z - drop;
      return 1;
    }
  }
  if (st.region != REGION_SEA) return 0;
  int tu = region_own()[SEA_TIDE_U];
  /* Open sea water outside the beach and wooden pier deck. */
  if (x > M(-28) && x < M(28) && y > M(-11) && y < M(39)){
    int on_pier = x > CM(270) && x < CM(630) && y < CM(920);
    if (!on_pier){
      *wz = M(-1) - CM(50) + FROM_UNITS(tu);
      return 1;
    }
  }
  /* Deep basin water when the tide is mid or high. */
  if (tu > -512 && x > M(-6) && x < M(10) && y > M(45) && y < M(65)){
    *wz = M(-3) + FROM_UNITS(tu);
    return 1;
  }
  /* Wreck cove pool when mid or high. */
  if (tu > -512 && x > M(-48) && x < M(-31) && y > M(6) && y < M(22)){
    *wz = M(-3) + FROM_UNITS(tu);
    return 1;
  }
  return 0;
}

/* Return 1 if something moving in a line (a flying sign, a lit player, a fresh light, or a
 * thrown body) is near this fish, writing the lure point to (tx, ty, tz). */
static int fish_line_lure(struct Beast* b, int* tx, int* ty, int* tz){
  int best = M(18);
  int found = 0;
  for (int i = 0; i < SHOTS_MAX; ++i){
    struct Shot* s = &shots[i];
    if (s->kind != SHOT_SIGN || s->age < 6) continue;
    int far = fx_near_hypot(s->x - b->m.x, s->y - b->m.y);
    if (far < best && far > CM(220) && fx_abs(s->z - b->m.z) < M(10)){
      best = far;
      *tx = s->x + s->vx * 6;
      *ty = s->y + s->vy * 6;
      *tz = s->z + s->vz * 4;
      found = 1;
    }
  }
  if (found) return 1;
  /* A glowing player moving along a pier or shore leads the shoal. */
  if (pl.glow && !pl.dead){
    int far = beast_far(b);
    if (far < M(15) && fx_abs(pl.m.z - b->m.z) < M(7)){
      *tx = pl.m.x + pl.m.vx * 10;
      *ty = pl.m.y + pl.m.vy * 10;
      *tz = pl.m.z + CM(140);
      return 1;
    }
  }
  /* Freshly cast light patches also draw the shoal in a straight line. */
  for (int i = 0; i < PATCHES_MAX; ++i){
    struct Patch* p = &patches[i];
    if (p->kind != PATCH_LIGHT || p->whole - p->left > 360) continue;
    int far = fx_near_hypot(p->x - b->m.x, p->y - b->m.y);
    if (far < M(15) && fx_abs(p->z - b->m.z) < M(7)){
      *tx = p->x;
      *ty = p->y;
      *tz = p->z;
      return 1;
    }
  }
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* l = &loose[i];
    if (!l->kind || l->held || !l->thrown) continue;
    if (fx_near_hypot(l->vx, l->vy) < 1800) continue;
    int far = fx_near_hypot(l->x - b->m.x, l->y - b->m.y);
    if (far < M(14) && fx_abs(l->z - b->m.z) < M(6)){
      *tx = l->x + l->vx * 4;
      *ty = l->y + l->vy * 4;
      *tz = l->z + CM(80);
      return 1;
    }
  }
  return 0;
}

/* Return 1 if another fish from the same shoal is already winding up or darting. */
static int shoal_darting(struct Beast* b){
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* o = &beasts[i];
    if (o == b || o->kind != BEAST_FISH || o->thing != b->thing) continue;
    if (o->mood == MOOD_WIND || o->mood == MOOD_BLOW) return 1;
  }
  return 0;
}

/* Alert every resting fish in the same shoal so the school turns as one body. */
static void shoal_alert(struct Beast* b){
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* o = &beasts[i];
    if (o == b || o->kind != BEAST_FISH || o->thing != b->thing) continue;
    if (o->mood == MOOD_REST){
      o->seen_x = b->seen_x;
      o->seen_y = b->seen_y;
      o->seen_z = b->seen_z;
      o->seen_ago = 0;
      beast_mood(o, MOOD_HUNT);
    }
  }
}

/* Return 1 if b is the lowest-indexed active member of its shoal (used for sound throttling). */
static int shoal_leader(struct Beast* b){
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* o = &beasts[i];
    if (o->kind != BEAST_FISH || o->thing != b->thing || o->mood == MOOD_CALM || o->mood == MOOD_DEAD) continue;
    return o == b;
  }
  return 1;
}

/* Compute a cohesive formation offset for this fish inside its shoal. */
static void shoal_slot(struct Beast* b, int* ox, int* oy, int* oz){
  int idx = beast_number(b);
  int phase = (g_ticks * 260 + b->thing * 7331) & ANGLE_MASK;
  int angle = (phase + idx * 10922) & ANGLE_MASK;
  int r = CM(120 + (idx % 3) * 45);
  *ox = BYDIR(r, fx_cos(angle));
  *oy = BYDIR(r, fx_sin(angle));
  *oz = BYDIR(CM(55), fx_sin((phase * 2 + idx * 14000) & ANGLE_MASK));
}

/* Step an air-swimming shoal fish: circling in formation, following lures into water, or darting one by one. */
void fish_think(struct Beast* b){
  int speed = g_beast[b->kind].speed;
  if (b->mood == MOOD_DEAD){
    if (b->p[6] == 1 && !b->burst){
      b->burst = 1;
      dust_burst(b->m.x, b->m.y, b->m.z + CM(40), 0xFEB, 26, 4600);
      sound_at(SFX_ICE_SHATTER, b->m.x, b->m.y, b->m.z, 230);
    }
    b->lean = 32768;
    b->tip = 0;
    mind_dead(b, FISH_DEAD, 1);
    return;
  }
  if (b->mood == MOOD_ALLY){
    b->lean = 0;
    mind_ally(b, FISH_SWIM, FISH_BITE, 2);
    return;
  }
  if (b->mood == MOOD_CALM){
    /* Happy in the water: swim in gentle circles right at the surface. */
    b->lean = 0;
    b->tip = 0;
    int a = (g_ticks * 320 + beast_number(b) * 11000) & ANGLE_MASK;
    int tx = b->p[0] + BYDIR(CM(180), fx_cos(a));
    int ty = b->p[1] + BYDIR(CM(180), fx_sin(a));
    int tz = b->p[2] + CM(15);
    beast_go(b, tx, ty, tz, speed / 3);
    if (fx_near_hypot(b->m.vx, b->m.vy) > 200) beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 900);
    beast_anim(b, FISH_SWIM, 10);
    if (g_ticks % 90 == beast_number(b) % 90)
      spark_new(b->m.x, b->m.y, b->m.z + CM(20), 0, 0, 600, 22, 10, 0x9EF, SPARK_FLOAT);
    return;
  }

  /* Smoothly right itself after waking from SLEEP. */
  if (b->lean) b->lean = (short)(b->lean * 3 / 4);
  if (b->p[5] > 0){
    /* Curious pause after HELLO. */
    b->p[5] -= 1;
    beast_stop(b);
    beast_face(b, 800);
    beast_anim(b, FISH_TURN, 12);
    return;
  }

  /* Check for anything moving in a line that leads the shoal. */
  int lx;
  int ly;
  int lz;
  if (b->mood != FISH_PLUNGE && b->mood != MOOD_WIND && b->mood != MOOD_BLOW && fish_line_lure(b, &lx, &ly, &lz)){
    b->p[0] = lx;
    b->p[1] = ly;
    b->p[2] = lz;
    b->p[3] = 240;
    if (b->mood != FISH_FOLLOW) beast_mood(b, FISH_FOLLOW);
  }

  if (b->mood == FISH_FOLLOW){
    int ox;
    int oy;
    int oz;
    int wz;
    shoal_slot(b, &ox, &oy, &oz);
    beast_go(b, b->p[0] + ox / 2, b->p[1] + oy / 2, b->p[2] + oz / 2, speed);
    if (fx_near_hypot(b->m.vx, b->m.vy) > 300) beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 1600);
    beast_anim(b, FISH_SWIM, 18);
    if (b->timer > 18 && fish_water_below(b, b->m.x, b->m.y, b->m.z, &wz)){
      b->p[0] = b->m.x;
      b->p[1] = b->m.y;
      b->p[2] = wz;
      beast_mood(b, FISH_PLUNGE);
      sound_at(SFX_FISH_SWIM, b->m.x, b->m.y, b->m.z, 190);
      return;
    }
    if (--b->p[3] <= 0) beast_mood(b, MOOD_REST);
    return;
  }

  if (b->mood == FISH_PLUNGE){
    int wz = b->p[2];
    b->tip = -9000;
    beast_go(b, b->p[0], b->p[1], wz, speed * 5 / 4);
    b->m.vz = -7500;
    beast_anim(b, FISH_DART, 18);
    if (b->m.z <= wz + CM(60) || b->m.ground || b->timer > 90){
      b->m.z = wz + CM(15);
      b->m.vx = 0;
      b->m.vy = 0;
      b->m.vz = 0;
      b->tip = 0;
      sound_at(SFX_STEP_WATER, b->m.x, b->m.y, b->m.z, 220);
      sound_at(SFX_FISH_END, b->m.x, b->m.y, b->m.z, 200);
      dust_burst(b->m.x, b->m.y, b->m.z + CM(25), 0x8EF, 20, 3200);
      beast_calm(b);
    }
    return;
  }

  int notices = beast_notices(b);
  int ox;
  int oy;
  int oz;
  shoal_slot(b, &ox, &oy, &oz);

  if (b->mood == MOOD_REST){
    int orbit = (g_ticks * 180 + b->thing * 5000) & ANGLE_MASK;
    int cx = b->home_x + BYDIR(CM(240), fx_cos(orbit)) + ox;
    int cy = b->home_y + BYDIR(CM(240), fx_sin(orbit)) + oy;
    int cz = b->home_z + CM(40) + oz;
    beast_go(b, cx, cy, cz, speed / 2);
    if (fx_near_hypot(b->m.vx, b->m.vy) > 200) beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 900);
    b->tip = (short)fx_clamp(b->m.vz * 2, -4500, 4500);
    beast_anim(b, FISH_SWIM, 14);
    if (shoal_leader(b) && g_ticks % 95 == b->thing % 95 && beast_far(b) < M(22))
      sound_at(SFX_FISH_SWIM, b->m.x, b->m.y, b->m.z, 130);
    if (notices){
      shoal_alert(b);
      beast_mood(b, MOOD_HUNT);
    }
  } else if (b->mood == MOOD_LOOK){
    beast_stop(b);
    beast_face(b, 1400);
    beast_anim(b, FISH_TURN, 16);
    if (notices) beast_mood(b, MOOD_HUNT);
    else if (b->timer > 150) beast_mood(b, MOOD_REST);
  } else if (b->mood == MOOD_HUNT){
    int far = beast_far(b);
    if (b->seen_ago > 420){
      beast_mood(b, MOOD_REST);
      return;
    }
    /* Circle together at striking height, waiting turns to dart. */
    int ring_a = (fx_atan2(b->m.y - pl.m.y, b->m.x - pl.m.x) + (b->thing & 1 ? 6500 : -6500)) & ANGLE_MASK;
    int stand_off = b->wait || shoal_darting(b) ? CM(480) : CM(320);
    int tx = b->seen_x + BYDIR(stand_off, fx_cos(ring_a)) + ox / 2;
    int ty = b->seen_y + BYDIR(stand_off, fx_sin(ring_a)) + oy / 2;
    int tz = b->seen_z + CM(160) + oz;
    /* At a doorway a wide orbit can take the last fish behind the
     * jamb. Close on the last sighting before circling again. */
    if (!b->sees){
      tx = b->seen_x;
      ty = b->seen_y;
    }
    beast_go(b, tx, ty, tz, speed);
    if (b->sees) beast_face(b, 1400);
    else if (fx_near_hypot(b->m.vx, b->m.vy) > 250) beast_turn(b, fx_atan2(b->m.vy, b->m.vx), 1400);
    b->tip = (short)fx_clamp(b->m.vz * 2, -5500, 5500);
    beast_anim(b, FISH_SWIM, 18);
    if (shoal_leader(b) && g_ticks % 70 == b->thing % 70)
      sound_at(SFX_FISH_SWIM, b->m.x, b->m.y, b->m.z, 150);
    if (b->sees && !b->wait && !b->bound && far < M(7) && !shoal_darting(b)){
      beast_mood(b, MOOD_WIND);
      sound_at(SFX_FISH_TEETH, b->m.x, b->m.y, b->m.z, 235);
    }
  } else if (b->mood == MOOD_WIND){
    /* Announced telegraph: turn sharply, open the smile, grind teeth (>= 0.7 s). */
    beast_stop(b);
    beast_face(b, 2200);
    b->tip = 0;
    beast_anim(b, b->timer < 18 ? FISH_TURN : FISH_BITE, 16);
    if (b->timer % 6 == 0){
      int at[3];
      int dir[3];
      beast_spot(b, FISH_TAG_MOUTH, at, dir);
      spark_new(at[0], at[1], at[2], 0, 0, 500, 18, 6, 0xEFF, SPARK_LIGHT);
    }
    /* Stop following the player halfway through the grinding sound. */
    if (b->timer <= FISH_WIND / 2){
      b->p[0] = pl.m.x;
      b->p[1] = pl.m.y;
      b->p[2] = pl.m.z + CM(95);
    }
    if (b->timer >= FISH_WIND){
      int dx = b->p[0] - b->m.x;
      int dy = b->p[1] - b->m.y;
      int dz = b->p[2] - b->m.z;
      int len = fx_max(fx_hypot3(dx, dy, dz), 1);
      b->m.vx = fx_mul(fx_div(dx, len), 15000);
      b->m.vy = fx_mul(fx_div(dy, len), 15000);
      b->m.vz = fx_mul(fx_div(dz, len), 15000);
      b->p[4] = 0;
      beast_mood(b, MOOD_BLOW);
      sound_at(SFX_FISH_BITE, b->m.x, b->m.y, b->m.z, 220);
    }
  } else if (b->mood == MOOD_BLOW){
    beast_anim(b, FISH_DART, 22);
    if (!b->p[4] && beast_strikes(b, CM(55), 14000, 3, 4600)) b->p[4] = 1;
    if (b->timer >= FISH_DART_TICKS || b->m.wall || b->m.ground){
      b->wait = 140;
      beast_mood(b, MOOD_AFTER);
    }
  } else if (b->mood == MOOD_AFTER){
    beast_stop(b);
    beast_anim(b, FISH_TURN, 14);
    b->tip = 0;
    if (b->timer >= 36) beast_mood(b, MOOD_HUNT);
  }
}

/* Handle signs on an air-fish: SLEEP floats it belly up, COLD freezes and drops it, HELLO pauses its dart. */
int fish_answers(struct Beast* b, int sign, int by){
  if (b->mood == MOOD_DEAD || b->mood == MOOD_CALM) return b->mood == MOOD_CALM ? 0 : -1;
  if (sign == SIGN_SLEEP){
    /* Float belly up in the air, harmless. */
    b->asleep = 600;
    b->lean = 32768;
    b->tip = 0;
    b->m.vx = 0;
    b->m.vy = 0;
    b->m.vz = 0;
    beast_anim(b, FISH_FLOAT, 10);
    if (b->mood > MOOD_HUNT && b->mood < MOOD_CALM) beast_mood(b, MOOD_HUNT);
    sound_at(SFX_SLEEP_HUSH, b->m.x, b->m.y, b->m.z, 190);
    return 1;
  }
  if (sign == SIGN_COLD){
    /* Freeze solid, drop hard to the ground, and shatter on impact. */
    b->burning = 0;
    b->frozen = 240;
    b->pinned = 240;
    b->p[6] = 1;
    b->m.vx = 0;
    b->m.vy = 0;
    if (b->m.ground) b->m.z += CM(25);
    b->m.ground = 0;
    b->m.vz = -13500;
    sound_at(SFX_COLD_FREEZE, b->m.x, b->m.y, b->m.z, 220);
    dust_burst(b->m.x, b->m.y, b->m.z + CM(40), 0xFEB, 16, 2600);
    return 1;
  }
  if (sign == SIGN_WAKE){
    b->asleep = 0;
    b->lean = 0;
    return -1;
  }
  if (sign == SIGN_HELLO){
    b->p[5] = 120;
    if (b->mood == MOOD_WIND || b->mood == MOOD_BLOW) beast_mood(b, MOOD_HUNT);
    sound_at(SFX_FISH_SWIM, b->m.x, b->m.y, b->m.z, 190);
    return 1;
  }
  if (sign == SIGN_GOODBYE){
    b->seen_ago = 10000;
    beast_mood(b, MOOD_REST);
    sound_at(SFX_FISH_SWIM, b->m.x, b->m.y, b->m.z, 150);
    return 1;
  }
  (void)by;
  return -1;
}

/* ---- The Big Fish ----
 * Seen from the first minute gliding between the waves (MOVES_FREE). In the
 * deep basin it fights in three stages: circling, diving through the stone,
 * sending a bulge through the floor before breaching under the player. FALL
 * pins it to the ground, OPEN opens its jaws (enter its belly or send LIGHT
 * into its mouth to make it cough), and leading it with a moving light into
 * the deep water when the sea is high calms it kindly. */
#define BF_CIRCLE MOOD_HUNT
#define BF_DIVE 17
#define BF_BULGE 18
#define BF_BREACH 19
#define BF_STRAND 20
#define BF_MOUTH 21
#define BF_LURE 22

#define BF_BASIN_X M(2)
#define BF_BASIN_Y M(55)
#define BF_FLOOR_Z CM(-580)

/* A crest earns one opening (p[6]), worth up to p[7] wounds. Each
 * completed lure counts once in p[5], even under a continuous light. */
#define BF_LIGHTS 15
#define BF_WOUNDS 7
#define BF_SURGES 8                  /* strong tide, in openings on either route */
#define BF_RUSH 32                   /* beats from the first foam to the fast breach */

/* Raise the tempo at each third of either route. */
static int bf_stage(struct Beast* b){
  if (b->hp <= 34 || b->p[5] >= 10) return 3;
  if (b->hp <= 67 || b->p[5] >= 5) return 2;
  return 1;
}

/* Return 1 if the player is currently inside Deep_Basin (excluding Fish_Belly). */
static int player_in_basin(void){
  return !pl.dead && pl.m.x > M(-16) && pl.m.x < M(19) && pl.m.y > M(43) && pl.m.y < M(73);
}

/* Return 1 if a moving light can lure the Big Fish while the sea is high. */
static int bf_high_light(struct Beast* b, int* tx, int* ty, int* tz){
  if (st.region != REGION_SEA) return 0;
  int* own = region_own();
  if (own[SEA_TIDE_U] < 640) return 0;
  /* A flying LIGHT sign. */
  for (int i = 0; i < SHOTS_MAX; ++i){
    struct Shot* s = &shots[i];
    if (s->kind == SHOT_SIGN && s->sign == SIGN_LIGHT && fx_near_hypot(s->x - b->m.x, s->y - b->m.y) < M(42)){
      *tx = s->x + s->vx * 8;
      *ty = s->y + s->vy * 8;
      *tz = s->z;
      return 1;
    }
  }
  /* The player carrying LIGHT on themselves along the pier or basin. */
  if (pl.glow && !pl.dead && pl.m.x < M(28) && pl.m.y > M(-10) && pl.m.y < M(72) && beast_far(b) < M(48)){
    *tx = pl.m.x;
    *ty = pl.m.y;
    *tz = pl.m.z + CM(120);
    return 1;
  }
  /* A fresh light placed over the pier or deep basin. */
  for (int i = 0; i < PATCHES_MAX; ++i){
    struct Patch* p = &patches[i];
    if (p->kind == PATCH_LIGHT && p->whole - p->left < 480 && p->x > M(-16) && p->x < M(20) && p->y > M(0) && p->y < M(72)){
      if (fx_near_hypot(p->x - b->m.x, p->y - b->m.y) < M(45)){
        *tx = p->x;
        *ty = p->y;
        *tz = p->z;
        return 1;
      }
    }
  }
  return 0;
}

/* Smoothly steer the Big Fish in 3D through stone (MOVES_FREE) with turning animation. */
static void bf_swim_to(struct Beast* b, int tx, int ty, int tz, int speed, int turn_rate){
  int dx = tx - b->m.x;
  int dy = ty - b->m.y;
  int dz = tz - b->m.z;
  int far = fx_max(fx_hypot3(dx, dy, dz), 1);
  int vx = fx_mul(fx_div(dx, far), speed);
  int vy = fx_mul(fx_div(dy, far), speed);
  int vz = fx_mul(fx_div(dz, far), speed);
  if (far < speed * 4){
    vx = dx / 6;
    vy = dy / 6;
    vz = dz / 6;
  }
  b->m.vx += (vx - b->m.vx) / 10;
  b->m.vy += (vy - b->m.vy) / 10;
  b->m.vz += (vz - b->m.vz) / 10;
  if (fx_near_hypot(b->m.vx, b->m.vy) > 400){
    int want = fx_atan2(b->m.vy, b->m.vx);
    int diff = fx_turn(b->yaw, want);
    beast_turn(b, want, turn_rate);
    if (diff > 2200) beast_anim(b, BIGFISH_TURN_LEFT, 14);
    else if (diff < -2200) beast_anim(b, BIGFISH_TURN_RIGHT, 14);
    else beast_anim(b, BIGFISH_SWIM, 14);
  } else beast_anim(b, BIGFISH_SWIM, 12);
  b->tip = (short)fx_clamp(b->m.vz * 2, -9000, 9000);
}

/* Make the Big Fish cough violently from a light in its mouth or belly. */
static void bf_cough(struct Beast* b, int dmg){
  int at[3];
  int dir[3];
  beast_spot(b, BIGFISH_TAG_MOUTH, at, dir);
  sound_at(SFX_BIGFISH_HURT, b->m.x, b->m.y, b->m.z, 255);
  flare(at[0], at[1], at[2], M(14), 260, 290, 210, 46, b->zone);
  ring_burst(at[0], at[1], at[2], 0xAFF, 650);
  dust_burst(at[0], at[1], at[2], 0x9EF, 32, 5200);
  g_quake = fx_max(g_quake, 22);
  pl.breath = fx_min(pl.breath + 48, breath_most());
  b->opened = 120;
  beast_hurt(b, dmg, at[0], at[1], at[2]);
  if (b->mood != MOOD_DEAD){
    b->p[4] = 90;
    beast_mood(b, BF_STRAND);
  }
}

/* Step the Great Fish: wave patrol, high-tide light luring, basin circling, floor bulge breach, and belly entry. */
void bigfish_think(struct Beast* b){
  int* own = st.region == REGION_SEA ? region_own() : NULL;
  int tu = own ? own[SEA_TIDE_U] : 0;
  b->m.mind = MOVES_FREE;

  /* Dead: settle gently on the basin floor and rest there. */
  if (b->mood == MOOD_DEAD){
    b->m.vx = b->m.vx * 7 / 8;
    b->m.vy = b->m.vy * 7 / 8;
    if (b->m.z > BF_FLOOR_Z) b->m.vz = -3200;
    else {
      b->m.z = BF_FLOOR_Z;
      b->m.vz = 0;
    }
    b->tip = (short)(b->tip * 7 / 8);
    mind_dead(b, BIGFISH_STRANDED, 0);
    return;
  }

  /* Calm: swim peaceful loops through the flooded deep basin. */
  if (b->mood == MOOD_CALM){
    int a = (g_ticks * 110) & ANGLE_MASK;
    int tx = BF_BASIN_X + BYDIR(M(7), fx_cos(a));
    int ty = BF_BASIN_Y + BYDIR(M(7), fx_sin(a));
    int tz = M(-1) + FROM_UNITS(tu) / 2 + BYDIR(CM(50), fx_sin((g_ticks * 220) & ANGLE_MASK));
    bf_swim_to(b, tx, ty, tz, 3400, 500);
    if (g_ticks % 220 < 28) beast_anim(b, BIGFISH_BLINK, 12);
    return;
  }

  /* If the player just coughed their way out of Fish_Belly with LIGHT, take a full stage hit. */
  if (own && own[SEA_COUGH]){
    own[SEA_COUGH] = 0;
    bf_cough(b, 18);
    return;
  }

  /* If the player is currently inside Fish_Belly, hover calmly in the basin until they emerge. */
  if (own && own[SEA_BELLY]){
    bf_swim_to(b, BF_BASIN_X, BF_BASIN_Y, M(-1), 2400, 400);
    return;
  }

  /* Check the kind way: moving light when the sea is high lures it into the deep basin. */
  int lx;
  int ly;
  int lz;
  if (b->mood == BF_CIRCLE && b->p[6] && bf_high_light(b, &lx, &ly, &lz)){
    b->p[0] = lx;
    b->p[1] = ly;
    b->p[2] = lz;
    b->p[3] = 360;
    b->p[6] = 0;
    beast_mood(b, BF_LURE);
    sound_at(SFX_BIGFISH_RISE, b->m.x, b->m.y, b->m.z, 170);
    return;
  }

  if (b->mood == BF_LURE){
    if (bf_high_light(b, &lx, &ly, &lz)){
      b->p[0] = lx;
      b->p[1] = ly;
      b->p[2] = lz;
      b->p[3] = 360;
    }
    int tx = b->p[0];
    int ty = b->p[1];
    int tz = fx_clamp(b->p[2], M(-2), M(5));
    /* Once near the basin mouth or inside the basin, glide toward the deep center water. */
    if (b->m.y > M(36) && ty > M(42)){
      tx = (tx + BF_BASIN_X) / 2;
      ty = fx_max(ty, M(54));
      tz = M(0);
    }
    bf_swim_to(b, tx, ty, tz, 7800, 950);
    if (b->m.x > M(-12) && b->m.x < M(16) && b->m.y > M(45) && b->m.y < M(68) && tu >= 640 && b->timer > 30){
      sound_at(SFX_STEP_WATER, b->m.x, b->m.y, b->m.z, 250);
      sound_at(SFX_BIGFISH_RISE, b->m.x, b->m.y, b->m.z, 210);
      dust_burst(b->m.x, b->m.y, b->m.z + CM(80), 0x8EF, 36, 4800);
      beast_anim(b, BIGFISH_BLINK, 12);
      ++b->p[5];
      if (b->p[5] >= BF_LIGHTS) beast_calm(b);
      else beast_mood(b, BF_CIRCLE);
      return;
    }
    if (--b->p[3] <= 0) beast_mood(b, own && own[SEA_BOSS] == 1 ? BF_CIRCLE : MOOD_REST);
    return;
  }

  /* Initial patrol: gliding gracefully between the waves from the very first minute. */
  if (b->mood == MOOD_REST || b->mood == MOOD_LOOK){
    if (player_in_basin() || (own && own[SEA_BOSS] == 1)){
      if (own && own[SEA_BOSS] == 0) own[SEA_BOSS] = 1;
      beast_mood(b, BF_CIRCLE);
      sound_at(SFX_BIGFISH_RISE, b->m.x, b->m.y, b->m.z, 220);
      return;
    }
    int a = (g_ticks * 120) & ANGLE_MASK;
    int tx = M(1) + BYDIR(M(13), fx_cos(a));
    int ty = M(16) + BYDIR(M(11), fx_sin((a * 2) & ANGLE_MASK));
    int tz = M(1) + FROM_UNITS(tu) + BYDIR(CM(90), fx_sin((a * 3) & ANGLE_MASK));
    bf_swim_to(b, tx, ty, tz, 4600, 520);
    if (g_ticks % 180 == 0 && beast_far(b) < M(38))
      sound_at(SFX_FISH_SWIM, b->m.x, b->m.y, b->m.z, 140);
    return;
  }

  int stage = bf_stage(b);

  if (b->mood == BF_CIRCLE){
    int speed = stage == 1 ? 6200 : stage == 2 ? 7600 : 9000;
    int cycle = stage == 1 ? 190 : stage == 2 ? 150 : 120;
    if (g_harder) cycle += 24;
    /* If still swimming north from Sea_Main into Deep_Basin, hurry into the arena. */
    if (b->m.y < M(44)){
      bf_swim_to(b, BF_BASIN_X, BF_BASIN_Y, M(0), 9500, 1100);
      b->timer = 0;
      return;
    }
    /* The eyes brighten above the surface before the next circuit. */
    if (b->p[6] && b->timer < 95){
      beast_stop(b);
      b->m.vz = (pl.m.z - b->m.z) / 10;
      beast_anim(b, BIGFISH_BLINK, 12);
      return;
    }
    int a = (g_ticks * (stage == 1 ? 200 : stage == 2 ? 260 : 320)) & ANGLE_MASK;
    int tx = BF_BASIN_X + BYDIR(CM(560), fx_cos(a));
    int ty = BF_BASIN_Y + BYDIR(CM(640), fx_sin(a));
    int tz = CM(-120) + BYDIR(CM(140), fx_sin((a * 2) & ANGLE_MASK));
    bf_swim_to(b, tx, ty, tz, speed, 850);
    /* Passing the bank is harmless. The marked breach is the bite. */
    if (b->timer >= cycle && player_in_basin()){
      beast_mood(b, BF_DIVE);
      sound_at(SFX_BIGFISH_RISE, b->m.x, b->m.y, b->m.z, 220);
    }
  } else if (b->mood == BF_DIVE){
    /* Dive straight down through the basin floor as if stone were water. */
    b->m.vx = b->m.vx * 7 / 8;
    b->m.vy = b->m.vy * 7 / 8;
    b->m.vz = -8800;
    b->tip = -12000;
    beast_anim(b, BIGFISH_DIVE, 16);
    if (b->timer == 6) dust_burst(b->m.x, b->m.y, BF_FLOOR_Z + CM(50), 0x578, 24, 3800);
    if (b->m.z <= M(-10) || b->timer > 42){
      /* The swelling ground starts under the player, even on the far bank. */
      b->p[0] = pl.m.x;
      b->p[1] = pl.m.y;
      b->p[2] = pl.m.z;
      b->p[6] = 0;
      if (g_harder){
        /* The tide slackens after eight openings. Until then, one
         * wave in eight on average is a slow swell. The lure timer
         * is free until the fish breaks the surface again. */
        int strong = b->hp > g_beast[BEAST_BIGFISH].hp - BF_SURGES * BF_WOUNDS && b->p[5] < BF_SURGES;
        b->p[3] = strong && fx_random(&g_seed, 8) ? BF_RUSH : 69;
      }
      beast_mood(b, BF_BULGE);
      sound_at(SFX_BIGFISH_RISE, pl.m.x, pl.m.y, pl.m.z, 220);
    }
  } else if (b->mood == BF_BULGE){
    /* A swelling ring chases the player until the crest commits. */
    int total = g_harder ? b->p[3] : stage == 1 ? 72 : stage == 2 ? 60 : 55;
    /* Early dodges should clear the ring too. End the chase
     * before a full dash can be followed to its far end. */
    int lock = g_harder ? fx_min(total - 8, 27) : fx_min(total - 25, 36);
    b->m.z = M(-10) - CM(50);
    b->m.vx = 0;
    b->m.vy = 0;
    b->m.vz = 0;
    if (b->timer < lock){
      int dx = pl.m.x - b->p[0];
      int dy = pl.m.y - b->p[1];
      int far = fx_max(fx_hypot(dx, dy), 1);
      int bspd = stage == 1 ? 6200 : stage == 2 ? 7600 : 8800;
      if (far > bspd){
        b->p[0] += fx_mul(fx_div(dx, far), bspd);
        b->p[1] += fx_mul(fx_div(dy, far), bspd);
      } else {
        b->p[0] = pl.m.x;
        b->p[1] = pl.m.y;
      }
      b->p[2] = pl.m.z;
    }
    b->m.x = b->p[0];
    b->m.y = b->p[1];
    g_quake = fx_max(g_quake, 8);
    hum_at(HUM_WATER, b->p[0], b->p[1], b->p[2], 235);
    if (b->timer % 3 == 0) dust_burst(b->p[0], b->p[1], b->p[2] + CM(15), 0x578, 8, 2600);
    if (b->timer >= total){
      b->p[4] = 0;
      b->m.z = b->p[2] - CM(260);
      b->m.vz = 13500;
      b->tip = 12000;
      beast_mood(b, BF_BREACH);
      sound_at(SFX_BIGFISH_RISE, b->p[0], b->p[1], b->p[2], 255);
      sound_at(SFX_BIGFISH_BITE, b->p[0], b->p[1], b->p[2], 230);
      dust_burst(b->p[0], b->p[1], b->p[2] + CM(40), 0x578, 30, 5200);
      g_quake = fx_max(g_quake, 18);
    }
  } else if (b->mood == BF_BREACH){
    /* Erupt upward out of the floor, then arc smoothly back into circling. */
    beast_anim(b, BIGFISH_RISE, 18);
    b->m.vz -= 420;
    b->tip = (short)fx_clamp(b->m.vz * 2, -8000, 12000);
    /* Draw the water back toward the crest as the mouth comes up.
     * A dash has to clear the undertow as well as the jaws. */
    if (g_harder && b->timer < 16){
      pl.m.vx += fx_clamp((b->m.x - pl.m.x) / 215, -1300, 1300);
      pl.m.vy += fx_clamp((b->m.y - pl.m.y) / 215, -1300, 1300);
    }
    if (!b->p[4] && b->timer < 24 && fx_near_hypot(pl.m.x - b->m.x, pl.m.y - b->m.y) < CM(270) && fx_abs(pl.m.z - b->m.z) < M(3)){
      if (player_hurt(stage == 3 ? 6 : 5, b->m.x, b->m.y, 6800)) b->p[4] = 1;
    }
    if (b->timer > 48){
      b->tip = 0;
      b->p[6] = 1;
      b->p[7] = BF_WOUNDS;
      ring_burst(b->m.x, b->m.y, b->m.z + M(1), 0x6FF, 500);
      sound_at(SFX_BIGFISH_OPEN, b->m.x, b->m.y, b->m.z, 230);
      beast_mood(b, BF_CIRCLE);
    }
  } else if (b->mood == BF_STRAND){
    /* Held on the ground by FALL (or reeling after a cough). Keep it in the open pit. */
    b->m.vx = b->m.vx * 3 / 4;
    b->m.vy = b->m.vy * 3 / 4;
    if (b->m.y > M(43)){
      int cx = fx_clamp(b->m.x, CM(-380), CM(780));
      int cy = fx_clamp(b->m.y, CM(4700), CM(6200));
      b->m.x += (cx - b->m.x) / 4;
      b->m.y += (cy - b->m.y) / 4;
    }
    int floor_z = b->m.y > M(43) ? BF_FLOOR_Z : M(-3) + FROM_UNITS(tu);
    if (b->m.z > floor_z + CM(20)) b->m.vz = -11000;
    else {
      if (b->m.vz < -4000){
        sound_at(SFX_FALL_SHOCK, b->m.x, b->m.y, floor_z, 245);
        dust_burst(b->m.x, b->m.y, floor_z + CM(30), 0x578, 28, 4600);
        g_quake = fx_max(g_quake, 18);
      }
      b->m.z = floor_z;
      b->m.vz = 0;
    }
    b->tip = (short)(b->tip * 3 / 4);
    beast_anim(b, BIGFISH_STRANDED, 14);
    int hold = b->p[4] > 0 ? b->p[4] : 220;
    if (b->timer >= hold){
      b->p[4] = 0;
      beast_mood(b, BF_CIRCLE);
    }
  } else if (b->mood == BF_MOUTH){
    /* Jaws held wide open by OPEN: a LIGHT in its mouth makes it cough, or walk inside its belly. */
    b->m.vx = b->m.vx * 7 / 8;
    b->m.vy = b->m.vy * 7 / 8;
    b->m.vz = b->m.vz * 7 / 8;
    b->tip = 0;
    beast_face(b, 500);
    beast_anim(b, BIGFISH_OPEN, 12);
    int at[3];
    int dir[3];
    beast_spot(b, BIGFISH_TAG_MOUTH, at, dir);
    /* Catch a flying LIGHT sign passing into the open mouth. */
    for (int i = 0; i < SHOTS_MAX; ++i){
      struct Shot* s = &shots[i];
      if (s->kind == SHOT_SIGN && s->sign == SIGN_LIGHT && fx_near_hypot(s->x - at[0], s->y - at[1]) < CM(280) && fx_abs(s->z - at[2]) < CM(260)){
        s->kind = 0;
        bf_cough(b, 17);
        return;
      }
    }
    /* Walking directly into the open mouth enters Fish_Belly! */
    if (!pl.dead && own && fx_near_hypot(pl.m.x - at[0], pl.m.y - at[1]) < CM(200) && fx_abs(pl.m.z + CM(70) - at[2]) < CM(220)){
      own[SEA_RET_X] = M(11) >> 8;
      own[SEA_RET_Y] = M(56) >> 8;
      own[SEA_RET_Z] = CM(30) >> 8;
      own[SEA_BELLY] = 1;
      player_place(M(92), CM(-350), M(-11), ANGLE_QUARTER);
      sound_at(SFX_BIGFISH_OPEN, M(92), CM(-350), M(-11), 240);
      g_quake = fx_max(g_quake, 14);
      beast_mood(b, BF_CIRCLE);
      return;
    }
    int hold = b->p[4] > 0 ? b->p[4] : 200;
    if (b->timer >= hold){
      b->p[4] = 0;
      beast_mood(b, BF_CIRCLE);
    }
  }
}

/* Handle signs on the Great Fish: FALL strands it, OPEN holds its jaws wide, LIGHT makes it cough or lures it. */
int bigfish_answers(struct Beast* b, int sign, int by){
  if (b->mood == MOOD_DEAD || b->mood == MOOD_CALM) return b->mood == MOOD_CALM ? 0 : -1;
  if (sign == SIGN_FALL){
    /* Hold the great fish on the ground so it cannot dive or flee. */
    if (!b->p[6] || b->mood != BF_CIRCLE) return 0;
    b->p[6] = 0;
    b->p[4] = 240;
    beast_mood(b, BF_STRAND);
    sound_at(SFX_FALL_SHOCK, b->m.x, b->m.y, b->m.z, 230);
    return 1;
  }
  if (sign == SIGN_OPEN){
    /* Open its massive mouth: longer when already pinned on the ground. */
    if (b->mood != BF_STRAND && (!b->p[6] || b->mood != BF_CIRCLE)) return 0;
    if (!b->p[7]) return 0;
    b->p[6] = 0;
    b->p[4] = b->mood == BF_STRAND ? 260 : 190;
    b->opened = 200;
    beast_mood(b, BF_MOUTH);
    sound_at(SFX_BIGFISH_OPEN, b->m.x, b->m.y, b->m.z, 240);
    return 1;
  }
  if (sign == SIGN_LIGHT){
    /* A light straight into its open mouth makes it cough violently. */
    if (b->mood == BF_MOUTH){
      bf_cough(b, 17);
      return 1;
    }
    /* On high tide, LIGHT also draws it into the kind lure state. */
    if (b->mood == BF_CIRCLE && b->p[6] && st.region == REGION_SEA && region_own()[SEA_TIDE_U] >= 640){
      b->p[6] = 0;
      b->p[0] = pl.m.x;
      b->p[1] = pl.m.y;
      b->p[2] = pl.m.z + CM(120);
      b->p[3] = 360;
      beast_mood(b, BF_LURE);
      return 1;
    }
    return -1;
  }
  if (sign == SIGN_HELLO){
    sound_at(SFX_BIGFISH_RISE, b->m.x, b->m.y, b->m.z, 170);
    beast_anim(b, BIGFISH_BLINK, 12);
    return 1;
  }
  (void)by;
  return -1;
}

/* Allow damage only while stranded, open-mouthed, or coughing, capped to remaining crest wounds in p[7]. */
int bigfish_armour(struct Beast* b, int blows, int x, int y, int z){
  (void)x; (void)y; (void)z;
  /* Repeated OPEN cannot keep the mouth open across the next dive. */
  if (b->mood != BF_STRAND && b->mood != BF_MOUTH && blows < 16) return 0;
  blows = fx_min(b->p[7], blows);
  b->p[7] -= blows;
  return blows;
}

/* Draw the Great Fish's underground breach ring, bright distant eyes, open-mouth glow, and stage-3 core pulse. */
void bigfish_adorn(struct Frame* f, struct Beast* b, int x, int y, int z){
  int at[3];
  int dir[3];
  (void)x; (void)y; (void)z;
  if (b->mood == MOOD_DEAD) return;

  /* Underground bulge racing through the stone floor before breaching. */
  if (b->mood == BF_BULGE){
    int bx = b->p[0];
    int by = b->p[1];
    int bz = b->p[2] + CM(18);
    int r = 130 + (g_ticks * 11 & 63);
    /* The centre can be directly underfoot. Lift the wave's rim into
     * the lower field of view, including when looking out to sea. */
    /* Show the quick crest by lifting the foam twice as quickly. */
    int rise = g_harder && b->p[3] == BF_RUSH ? b->timer * 2 : b->timer;
    for (int i = 0; i < 12; ++i){
      int a = i * 65536 / 12;
      int h = CM(38) + fx_min(rise,42) * 1100;
      glow_add(f, bx + BYDIR(CM(240),fx_cos(a)), by + BYDIR(CM(240),fx_sin(a)),
               bz + h, 24 + rise / 2, 0xFE6, GLOW_RING, 0);
    }
    glow_add(f, bx, by, bz, r, 0x8EF, GLOW_RING, 0);
    glow_add(f, bx, by, bz + CM(12), 70, 0xDFF, GLOW_ROUND, 0);
    glim_add(f, bx, by, bz + CM(40), M(7), 90, 260, 260, b->zone);
    return;
  }

  /* Glowing eyes visible even from the High Overlook between the waves. */
  beast_spot(b, BIGFISH_TAG_EYES, at, dir);
  int eye_col = b->p[6] || b->mood == BF_LURE || b->mood == MOOD_CALM ? 0x6FF : 0x5EF;
  glow_add(f, at[0], at[1], at[2], 64, eye_col, GLOW_ROUND, 0);

  /* Open mouth radiates a warm inviting glow when opened by OPEN. */
  if (b->mood == BF_MOUTH){
    beast_spot(b, BIGFISH_TAG_MOUTH, at, dir);
    glow_add(f, at[0], at[1], at[2], 140, 0x7EF, GLOW_ROUND, 0);
    glow_add(f, at[0], at[1], at[2], 55, 0xFFF, GLOW_ROUND, 0);
    glim_add(f, at[0], at[1], at[2], M(9), 140, 310, 260, b->zone);
  }

  /* Stage 3 core pulse while fighting in the basin. */
  if ((b->mood == BF_CIRCLE || (b->mood >= BF_DIVE && b->mood <= BF_MOUTH)) && b->hp <= 34){
    beast_spot(b, BIGFISH_TAG_CORE, at, dir);
    glow_add(f, at[0], at[1], at[2], 95 + (g_ticks * 9 & 31), 0x3AF, GLOW_ROUND, 0);
  }
}
