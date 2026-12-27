/* What flies: the staff's sparks, signs on their way, what creatures throw. */
#include "game.h"
#include "body.h"
#include "figures.h"

struct Shot shots[SHOTS_MAX];

/* Clear all active projectiles on region transition. */
void shots_clear(void){
  for (int i = 0; i < SHOTS_MAX; ++i) shots[i].kind = 0;
}

/* Allocate a projectile moving along `dir` (2.14) at `speed` (16.16 m/tick); returns NULL when shots[] is full. */
struct Shot* shot_new(int kind, int sign, int by, int* at, int* dir, int speed){
  for (int i = 0; i < SHOTS_MAX; ++i){
    struct Shot* s = &shots[i];
    if (s->kind) continue;
    s->kind = (short)kind;
    s->sign = (short)sign;
    s->sign2 = SIGN_NONE;
    s->by = (short)by;
    s->x = s->px = at[0];
    s->y = s->py = at[1];
    s->z = s->pz = at[2];
    s->vx = BYDIR(speed, dir[0]);
    s->vy = BYDIR(speed, dir[1]);
    s->vz = BYDIR(speed, dir[2]);
    s->zone = (short)region_zone(at[0], at[1], at[2], pl.zone, 0);
    s->age = 0;
    s->life = 150;
    s->power = 1;
    s->owner = -1;
    return s;
  }
  return NULL;
}

/* How near a flying thing passes a creature: whether its way in this tick touches the upright
 * cylinder, widened by `wide` units. */
static int touches(struct Shot* s, struct Beast* b, int wide){
  int mx = (s->x + s->px) / 2 - b->m.x;
  int my = (s->y + s->py) / 2 - b->m.y;
  int mz = (s->z + s->pz) / 2 - b->m.z;
  int half = fx_near_hypot(s->x - s->px, s->y - s->py) / 2;
  int r = FROM_UNITS((b->m.radius + wide) * b->scale >> 8);
  int h = FROM_UNITS(b->m.height * b->scale >> 8);
  if (fx_abs(mx) > r + half || fx_abs(my) > r + half || mz < -FROM_UNITS(wide) - fx_abs(s->z - s->pz) || mz > h + FROM_UNITS(wide) + fx_abs(s->z - s->pz)) return 0;
  /* The point of the way nearest to the axis. */
  int dx = s->x - s->px;
  int dy = s->y - s->py;
  int len = fx_max(fx_hypot(dx, dy), 1);
  int off = fx_abs(fx_mul(mx, fx_div(dy, len)) - fx_mul(my, fx_div(dx, len)));
  return off < r;
}

/* A spark has met something. */
static void spark_ends(struct Shot* s, struct Beast* b){
  spark_burst(s->x, s->y, s->z, 0x8F9, 5, 2600, 3);
  flare(s->x, s->y, s->z, 180000, 60, 170, 90, 8, s->zone);
  if (b){
    int hp_before = b->hp;
    beast_hurt(b, s->power, s->px, s->py, s->pz);
    /* Every spark that hits gives a little breath back. */
    pl.breath = fx_min(pl.breath + 5, breath_most());
    /* Only sound the warm body-hit thump when the blow actually took health;
     * blocked/armored blows keep beast_hurt's dry glassy stone deflection clear. */
    if (b->hp < hp_before) sound_at(SFX_SPARK_BODY, s->x, s->y, s->z, 195);
  } else {
    sound_at(SFX_SPARK_STONE, s->x, s->y, s->z, 80);
    things_struck(s->x, s->y, s->z, 1);
  }
  s->kind = 0;
}

/* A sign has met something: a face with the normal n, or a creature. */
static void sign_ends(struct Shot* s, struct Beast* b, int* n){
  int great = sign_great(s->sign, s->sign2);
  struct SignKind* k = &g_sign[s->sign];
  spark_burst(s->x, s->y, s->z, k->colour, 14, 3800, 4);
  flare(s->x, s->y, s->z, M(6), k->r * 5 / 4, k->g * 5 / 4, k->b * 5 / 4, 26, s->zone);
  ring_burst(s->x, s->y, s->z, k->colour, 160);
  if (great >= 0) act_great(great, s->x, s->y, s->z, s->zone);
  else for (int i = 0; i < 2; ++i){
    int sign = i ? s->sign2 : s->sign;
    if (sign == SIGN_NONE) continue;
    if (b) beast_sign(b, sign, s->by, s->px, s->py, s->pz);
    /* The direct hit above already reached b. Its neighbours still hear it. */
    g_spared = b;
    act_at(sign, s->x, s->y, s->z, n, s->zone, s->by);
    g_spared = NULL;
  }
  s->kind = 0;
}

/* A creature's bolt has reached the player or a wall. */
static void bolt_ends(struct Shot* s, int hit){
  int colour = s->sign == SIGN_NONE ? 0x6CF : g_sign[s->sign].colour;
  spark_burst(s->x, s->y, s->z, colour, 12, 3600, 4);
  flare(s->x, s->y, s->z, M(4), 220, 130, 60, 14, s->zone);
  if (hit) player_hurt(s->power, s->px, s->py, 3200);
  else {
    sound_at(SFX_SPARK_STONE, s->x, s->y, s->z, 130);
    things_struck(s->x, s->y, s->z, s->power);
  }
  s->kind = 0;
}

/* Advance all active projectiles via ray sweeps, resolving world impacts, flammable catches, and creature or player hits. */
void shots_tick(void){
  for (int i = 0; i < SHOTS_MAX; ++i){
    struct Shot* s = &shots[i];
    int from[3];
    int to[3];
    struct Sweep w;
    int still[3];
    if (!s->kind) continue;
    s->age += 1;
    if (s->age > s->life){
      s->kind = 0;
      continue;
    }
    from[0] = s->px = s->x;
    from[1] = s->py = s->y;
    from[2] = s->pz = s->z;
    to[0] = s->x + s->vx;
    to[1] = s->y + s->vy;
    to[2] = s->z + s->vz;
    clip_ray(&w, from, to, CLIP_SHOT);
    s->x = w.x;
    s->y = w.y;
    s->z = w.z;
    int zone = region_zone(s->x, s->y, s->z, s->zone, 0);
    if (zone >= 0) s->zone = (short)zone;
    still[0] = still[1] = still[2] = 0;
    if (s->kind == SHOT_SIGN && (s->sign == SIGN_FIRE || s->sign == SIGN_AFTER || s->sign2 == SIGN_FIRE || s->sign2 == SIGN_AFTER)){
      to[0] = s->x;
      to[1] = s->y;
      to[2] = s->z;
      if (things_catch(from, to)){
        sign_ends(s, NULL, still);
        continue;
      }
    }
    if (s->by == BY_PLAYER && (s->kind == SHOT_SIGN || s->kind == SHOT_SPARK)){
      to[0] = s->x;
      to[1] = s->y;
      to[2] = s->z;
      if (things_meet(to, s->kind == SHOT_SPARK) || realm_meets(to)){
        if (s->kind == SHOT_SPARK) spark_ends(s, NULL);
        else sign_ends(s, NULL, still);
        continue;
      }
    }
    if (s->by == BY_PLAYER){
      struct Beast* hit = NULL;
      int nearest = 0x7FFFFFFF;
      for (int k = 0; k < BEASTS_MAX; ++k){
        struct Beast* b = &beasts[k];
        if (!b->kind || b->burst || b->mood == MOOD_ALLY) continue;
        if ((b->mood == MOOD_CALM || b->mood == MOOD_DEAD) && s->kind == SHOT_SPARK) continue;
        if (!touches(s, b, s->kind == SHOT_SIGN ? 40 : 14)) continue;
        int far = fx_near_hypot(b->m.x - s->px, b->m.y - s->py);
        if (far < nearest){
          nearest = far;
          hit = b;
        }
      }
      if (hit){
        if (s->kind == SHOT_SPARK) spark_ends(s, hit);
        else sign_ends(s, hit, still);
        continue;
      }
    } else if (!pl.dead){
      int dx = s->x - pl.m.x;
      int dy = s->y - pl.m.y;
      int dz = (s->z - pl.m.z) * player_up();
      if (fx_near_hypot(dx, dy) < 34000 && dz > -8000 && dz < FROM_UNITS(pl.m.height) + 8000 && !pl.skip){
        bolt_ends(s, 1);
        continue;
      }
    }
    if (w.hit){
      if (s->kind == SHOT_SPARK){
        if (w.hit == HIT_LOOSE){
          struct Loose* l = &loose[w.what];
          loose_push(l, s->vx / 40, s->vy / 40, 0, BY_PLAYER);
        }
        spark_ends(s, NULL);
      } else if (s->kind == SHOT_SIGN) sign_ends(s, NULL, w.n);
      else bolt_ends(s, 0);
    }
  }
}

/* Submit active sparks, flying signs, and enemy bolts to the frame as glows, strokes, and glims. */
void shots_draw(struct Frame* f){
  for (int i = 0; i < SHOTS_MAX; ++i){
    struct Shot* s = &shots[i];
    if (!s->kind) continue;
    if (s->kind == SHOT_SPARK){
      glow_add(f, s->x, s->y, s->z, 16, 0x6E7, GLOW_ROUND, 0);
      glow_add(f, s->x, s->y, s->z, 6, 0xDFD, GLOW_SPARK, 0);
      if (s->age < 30) glim_add(f, s->x, s->y, s->z, 200000, 40, 150, 70, s->zone);
    } else if (s->kind == SHOT_SIGN){
      /* The sign itself flies, facing the eye, and lights the way. */
      struct SignKind* k = &g_sign[s->sign];
      int at[3];
      at[0] = s->x;
      at[1] = s->y;
      at[2] = s->z;
      sign_draw(f, s->sign, at, g_eye_right, g_eye_up, 15000, 5 * 256, k->colour, 0);
      if (s->sign2 != SIGN_NONE) sign_draw(f, s->sign2, at, g_eye_right, g_eye_up, 22000, 5 * 256, g_sign[s->sign2].colour, 0);
      glow_add(f, s->x, s->y, s->z, 90, dimmed_colour(k->colour, 8), GLOW_ROUND, 0);
      glim_add(f, s->x, s->y, s->z, M(7), k->r, k->g, k->b, s->zone);
      if (s->age & 1) spark_new(s->x, s->y, s->z, 0, 0, 0, 16, 5, k->colour, SPARK_LIGHT);
    } else {
      int colour = s->sign == SIGN_NONE ? 0x4AF : g_sign[s->sign].colour;
      glow_add(f, s->x, s->y, s->z, 40, colour, GLOW_ROUND, 0);
      glow_add(f, s->x, s->y, s->z, 12, 0xFFF, GLOW_ROUND, 0);
      if (s->sign == SIGN_NONE) glim_add(f, s->x, s->y, s->z, M(4), 260, 170, 70, s->zone);
      else glim_add(f, s->x, s->y, s->z, M(4), g_sign[s->sign].r, g_sign[s->sign].g, g_sign[s->sign].b, s->zone);
      if (s->age & 1) spark_new(s->x, s->y, s->z, 0, 0, 0, 14, 5, colour, SPARK_LIGHT);
    }
  }
}
