/* Loose bodies: crates, barrels, balls, wheels, carts, stones. Each is an upright cylinder
 * that falls, slides or rolls, can be stood on and pushed, lifted, frozen, burnt. */
#include "game.h"
#include "body.h"
#include "figures.h"

struct Loose loose[LOOSE_MAX];

struct LooseKind g_loose[LOOSE_KINDS] = {
  {0, 0, 0, 0, 0, 0},
  {FIG_CRATE, 100, 200, 1, 0, 1},
  {FIG_BARREL, 80, 220, 1, 1, 1},
  {FIG_BALL, 72, 144, 1, 1, 1},
  {FIG_WHEEL, 130, 330, 3, 1, 0},
  {FIG_ORE_CART, 180, 300, 4, 1, 0},
  {FIG_CRYSTAL_SEAM, 110, 180, 2, 1, 0},
  {FIG_FLOE, 330, 70, 9, 0, 0},
  {FIG_PILLAR, 150, 640, 9, 0, 0},
  {FIG_LEDGE, 150, 80, 9, 0, 0},
};

#define LOOSE_GRAVITY 338
#define HIT_SPEED 5200               /* what comes faster than this hurts */

void loose_clear(void){
  for (int i = 0; i < LOOSE_MAX; ++i) loose[i].kind = 0;
}

/* Allocate a loose body in loose[], lifted 2 units above z to clear the floor; returns NULL when full. */
struct Loose* loose_new(int kind, int x, int y, int z, int yaw, int thing){
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* b = &loose[i];
    if (b->kind) continue;
    int* a = (int*)b;
    for (int k = 0; k < (int)(sizeof(struct Loose) / 4); ++k) a[k] = 0;
    b->kind = (short)kind;
    b->thing = (short)thing;
    b->x = b->px = x;
    b->y = b->py = y;
    b->z = b->pz = z + 512;
    b->yaw = yaw;
    b->zone = (short)region_zone(x, y, z + 30000, -1, 0);
    return b;
  }
  return NULL;
}

void loose_push(struct Loose* b, int vx, int vy, int vz, int by){
  int w = g_loose[b->kind].weight;
  b->asleep = 0;
  if (b->kind == LOOSE_CART){
    /* Only along its rails. */
    int c = fx_cos(b->yaw);
    int s = fx_sin(b->yaw);
    int along = BYDIR(vx, c) + BYDIR(vy, s);
    vx = BYDIR(along, c);
    vy = BYDIR(along, s);
    vz = 0;
    w = 2;
  }
  b->vx += vx / w;
  b->vy += vy / w;
  b->vz += vz / w;
  b->thrown = 90;
  b->by = (short)by;
}

int loose_near(int x, int y, int z, int reach){
  int best = -1;
  int nearest = reach;
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* b = &loose[i];
    if (!b->kind) continue;
    int far = fx_near_hypot(fx_near_hypot(b->x - x, b->y - y), b->z + FROM_UNITS(g_loose[b->kind].height) / 2 - z) - FROM_UNITS(g_loose[b->kind].radius);
    if (far < nearest){
      nearest = far;
      best = i;
    }
  }
  return best;
}

static int mover_number = -1;        /* the one that is itself on its way: not in its own way */

int bodies_sweep(int* from, int* to, int radius, int low, int high, int* part, int* n){
  int found = -1;
  int x1 = fx_max(from[0], to[0]) + FROM_UNITS(radius);
  int x0 = fx_min(from[0], to[0]) - FROM_UNITS(radius);
  int y1 = fx_max(from[1], to[1]) + FROM_UNITS(radius);
  int y0 = fx_min(from[1], to[1]) - FROM_UNITS(radius);
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* b = &loose[i];
    if (!b->kind || i == mover_number || b->held) continue;
    int r = FROM_UNITS(g_loose[b->kind].radius);
    if (b->x - r > x1 || b->x + r < x0 || b->y - r > y1 || b->y + r < y0) continue;
    r += FROM_UNITS(radius);
    if (b->rise > FROM_UNITS(g_loose[b->kind].height) - 20000) continue;
    int bottom = b->z - FROM_UNITS(high) - 64;                          /* for the point of the other */
    int top = b->z + FROM_UNITS(g_loose[b->kind].height + low) + 64;
    int dx = from[0] - b->x;
    int dy = from[1] - b->y;
    int far = fx_hypot(dx, dy);
    int inside = far < r;
    if (inside && from[2] < top - 4096 && from[2] > bottom + 4096) continue;     /* is in it already */
    if (inside){
      /* From above or below. */
      int dz = to[2] - from[2];
      int at = from[2] >= top - 4096 ? top : bottom;
      if ((at == top && dz >= 0) || (at == bottom && dz <= 0)) continue;
      if ((at == top && to[2] >= top) || (at == bottom && to[2] <= bottom)) continue;
      int f = fx_clamp(fx_div(from[2] - at, -dz), 0, 65536);
      if (f < *part){
        *part = f;
        n[0] = 0;
        n[1] = 0;
        n[2] = at == top ? 16384 : -16384;
        found = i;
      }
      continue;
    }
    /* From the side: where the way comes nearest to the axis, minus how deep it goes in. */
    int wx = to[0] - from[0];
    int wy = to[1] - from[1];
    int len = fx_hypot(wx, wy);
    if (len < 8) continue;
    int ux = fx_div(wx, len);
    int uy = fx_div(wy, len);
    int along = -(fx_mul(dx, ux) + fx_mul(dy, uy));
    if (along <= 0) continue;
    int off = fx_abs(fx_mul(dx, uy) - fx_mul(dy, ux));
    if (off >= r) continue;
    /* sqrt(r^2 - off^2) by (r - off)(r + off) */
    int deep = (int)fx_isqrt((unsigned)((r - off) >> 6) * (unsigned)((r + off) >> 6)) << 6;
    int enter = along - deep - 64;
    if (enter > len) continue;
    int f = enter <= 0 ? 0 : fx_div(enter, len);
    int z = from[2] + fx_mul(to[2] - from[2], fx_min(f, 65536));
    if (z >= top || z <= bottom || f >= *part) continue;
    *part = f;
    int nx = dx + fx_mul(wx, f);
    int ny = dy + fx_mul(wy, f);
    int nl = fx_max(fx_hypot(nx, ny), 1);
    n[0] = fx_div(nx, nl) >> 2;
    n[1] = fx_div(ny, nl) >> 2;
    n[2] = 0;
    found = i;
  }
  return found;
}

/* It has run into something: somebody, or a wall. */
static void loose_hits(struct Loose* b, struct Mover* m){
  int speed = fx_near_hypot(b->vx, b->vy);
  if (m->wall && speed > 1500){
    int into = BYDIR(b->vx, m->wall_n[0]) + BYDIR(b->vy, m->wall_n[1]);
    if (into < -2200){
      sound_at(b->kind == LOOSE_CART ? SFX_CART : b->kind == LOOSE_WHEEL ? SFX_WHEEL_ROLL : SFX_BARREL, b->x, b->y, b->z, fx_min(-into / 40, 230));
      things_struck(b->x - BYDIR(FROM_UNITS(g_loose[b->kind].radius + 20), m->wall_n[0]), b->y - BYDIR(FROM_UNITS(g_loose[b->kind].radius + 20), m->wall_n[1]), b->z + 40000, 2 + g_loose[b->kind].weight * 2);
    }
  }
}

/* Whom does it hit on its way? */
static void loose_strikes(struct Loose* b){
  int speed = fx_near_hypot(b->vx, b->vy) + fx_abs(b->vz);
  if (speed < HIT_SPEED) return;
  int blows = 1 + g_loose[b->kind].weight + (speed > 12000);
  int r = g_loose[b->kind].radius;
  for (int i = 0; i < BEASTS_MAX; ++i){
    struct Beast* k = &beasts[i];
    if (!k->kind || k->mood >= MOOD_CALM || k->flash > 2 || i + 1 == b->held) continue;
    if (fx_near_hypot(k->m.x - b->x, k->m.y - b->y) > FROM_UNITS(r + k->m.radius) + 6000 || fx_abs(k->m.z - b->z) > FROM_UNITS(g_loose[b->kind].height)) continue;
    if (b->by == BY_PLAYER){
      beast_hurt(k, blows, b->px, b->py, b->pz);
      b->vx /= 2;
      b->vy /= 2;
    }
  }
  if (b->by == BY_BEAST && fx_near_hypot(pl.m.x - b->x, pl.m.y - b->y) < FROM_UNITS(r + PLAYER_RADIUS) + 5000 && player_low() < b->z + FROM_UNITS(g_loose[b->kind].height) && player_low() + FROM_UNITS(pl.m.height) > b->z){
    if (player_hurt(g_loose[b->kind].weight >= 3 ? 6 : 3, b->px, b->py, 7000)){
      b->vx /= 3;
      b->vy /= 3;
    }
  }
}

/* Step active loose bodies: rising pillars, fire, lift, gravity, sliding, rolling, and impact hits. */
void loose_tick(void){
  struct Mover m;
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* b = &loose[i];
    struct LooseKind* k = &g_loose[b->kind];
    if (!b->kind) continue;
    b->px = b->x;
    b->py = b->y;
    b->pz = b->z;
    if (b->thrown) b->thrown -= 1;
    if (b->frozen) b->frozen -= 1;
    if (b->life){
      b->life -= 1;
      if (b->rise){
        /* It comes up, and whoever stands on it with it, stopping before any ceiling. */
        int up = fx_min(b->rise, 5000);
        int rider = !pl.over && ((pl.m.ground && pl.m.on == HIT_LOOSE && pl.m.on_what == i) ||
          (fx_near_hypot(pl.m.x - b->x, pl.m.y - b->y) < FROM_UNITS(k->radius) && pl.m.z < b->z + FROM_UNITS(k->height) + up && pl.m.z > b->z));
        if (rider){
          int rf[3];
          int rt[3];
          struct Sweep rs;
          rf[0] = rt[0] = pl.m.x;
          rf[1] = rt[1] = pl.m.y;
          rf[2] = pl.m.z;
          rt[2] = pl.m.z + up + 1024;
          clip_sweep(&rs, rf, rt, PLAYER_RADIUS - 2, 0, pl.m.height, CLIP_WORLD);
          if (rs.hit){
            up = fx_max(rs.z - pl.m.z - 1024, 0);
            b->rise = up;
          }
          if (up > 0 && (!clip_free(pl.m.x, pl.m.y, pl.m.z + up + 1024, PLAYER_RADIUS, pl.m.height, CLIP_WORLD) ||
              region_zone(pl.m.x, pl.m.y, pl.m.z + up + FROM_UNITS(pl.m.height), pl.zone, 0) < 0)){
            up = 0;
            b->rise = 0;
          }
        }
        b->rise -= up;
        b->z += up;
        if (up > 0 && rider){
          if (pl.m.ground && pl.m.on == HIT_LOOSE && pl.m.on_what == i) pl.m.z += up;
          else {
            /* Beside it or in it: on top of it, if there is room. */
            int top = b->z + FROM_UNITS(k->height) + 600;
            if (pl.m.z < top - 600 && clip_free(pl.m.x, pl.m.y, top, PLAYER_RADIUS, pl.m.height, CLIP_WORLD)) pl.m.z = top;
          }
        }
      }
      if (b->life == 0){
        dust_burst(b->x, b->y, b->z + FROM_UNITS(k->height) / 2, b->kind == LOOSE_FLOE ? 0xFEB : 0x677, 26, 3000);
        sound_at(b->kind == LOOSE_FLOE ? SFX_ICE_SHATTER : SFX_FALL_SHOCK, b->x, b->y, b->z, 150);
        b->kind = 0;
      }
      continue;
    }
    if (b->held || b->asleep) continue;
    if (b->burning && --b->burning == 0 && k->burns){
      dust_burst(b->x, b->y, b->z + 20000, 0x223, 20, 2600);
      if (b->thing >= 0) thing_state(b->thing, 2);
      b->kind = 0;
      continue;
    }
    if (b->burning && g_ticks % 4 == 0) spark_new(b->x, b->y, b->z + FROM_UNITS(k->height) / 2, 0, 0, 1400, 22, 14, 0x27F, SPARK_FLOAT);
    if (b->lifted){
      b->lifted -= 1;
      int over = b->z - pl.m.z;
      b->vz += ((over < 90000 ? 1700 : 0) - b->vz) / 10;
    } else b->vz = fx_max(b->vz - LOOSE_GRAVITY, -40000);
    m.x = b->x;
    m.y = b->y;
    m.z = b->z;
    m.vx = b->vx;
    m.vy = b->vy;
    m.vz = b->ground && b->vz < 0 ? 0 : b->vz;
    m.radius = k->radius;
    m.height = k->height;
    m.step = (short)(k->rolls ? 40 : 0);
    m.ground = b->ground;
    m.on = 0;
    m.mind = CLIP_BODY;
    m.over = 0;
    mover_number = i;
    int speed = b->vz;
    mover_tick(&m);
    mover_number = -1;
    loose_hits(b, &m);
    if (m.wall && k->rolls && b->kind != LOOSE_CART){
      /* It comes back a little. */
      int into = BYDIR(b->vx, m.wall_n[0]) + BYDIR(b->vy, m.wall_n[1]);
      if (into < 0){
        m.vx -= BYDIR(into / 2, m.wall_n[0]);
        m.vy -= BYDIR(into / 2, m.wall_n[1]);
      }
    }
    if (m.ground && !b->ground && speed < -4000){
      sound_at(SFX_BARREL, b->x, b->y, b->z, fx_min(-speed / 90, 220));
      things_struck(b->x, b->y, b->z, 1 + k->weight);
    }
    int went = BYDIR(m.x - b->x, fx_cos(b->yaw)) + BYDIR(m.y - b->y, fx_sin(b->yaw));
    b->roll += k->rolls ? fx_div(went, FROM_UNITS(k->radius)) * 10430 >> 16 : 0;
    b->x = m.x;
    b->y = m.y;
    b->z = m.z;
    b->vx = m.vx;
    b->vy = m.vy;
    b->vz = m.vz;
    b->ground = m.ground;
    if (m.ground){
      int slow = b->frozen ? 255 : k->rolls ? 252 : 214;
      b->vx = b->vx * slow >> 8;
      b->vy = b->vy * slow >> 8;
      /* On a slope what rolls goes down. */
      if (k->rolls && m.floor_n[2] < 16300 && b->kind != LOOSE_CART){
        b->vx += m.floor_n[0] >> 7;
        b->vy += m.floor_n[1] >> 7;
      }
      if (k->rolls && b->kind != LOOSE_CART && fx_near_hypot(b->vx, b->vy) > 600) b->yaw = fx_atan2(b->vy, b->vx);
      if (fx_abs(b->vx) + fx_abs(b->vy) < 90 && !b->lifted && !b->burning && !b->frozen){
        b->vx = 0;
        b->vy = 0;
        b->asleep = m.on == HIT_WORLD;
      }
    }
    int zone = region_zone(b->x, b->y, b->z + 20000, b->zone, 0);
    if (zone >= 0) b->zone = (short)zone;
    else if (b->z < -8000000){
      b->kind = 0;
      continue;
    }
    if (b->thrown) loose_strikes(b);
  }
}

/* What a sign does to it; x, y, z: from where it came. */
int loose_sign(struct Loose* b, int sign, int x, int y, int z, int by){
  int away = fx_atan2(b->y - y, b->x - x);
  int c = fx_cos(away);
  int s = fx_sin(away);
  b->asleep = 0;
  if (sign == SIGN_PUSH) loose_push(b, BYDIR(26000, c), BYDIR(26000, s), 3600, by);
  else if (sign == SIGN_PULL) loose_push(b, -BYDIR(20000, c), -BYDIR(20000, s), 3000, by);
  else if (sign == SIGN_RISE && g_loose[b->kind].weight < 4) b->lifted = 300;
  else if (sign == SIGN_FALL){
    b->lifted = 0;
    b->vz = -16000;
    b->thrown = 60;
    b->by = (short)by;
  } else if (sign == SIGN_FIRE && g_loose[b->kind].burns) b->burning = 200;
  else if (sign == SIGN_COLD){
    b->burning = 0;
    b->frozen = 600;
  } else return 0;
  (void)z;
  return 1;
}

/* Submit active loose bodies to the frame, rolling round kinds about their centre and adding frost/fire cues. */
void loose_draw(struct Frame* f){
  for (int i = 0; i < LOOSE_MAX; ++i){
    struct Loose* b = &loose[i];
    if (!b->kind) continue;
    struct LooseKind* k = &g_loose[b->kind];
    int rolls = k->rolls && b->kind != LOOSE_CART;
    int z = b->z;
    int x = b->x;
    int y = b->y;
    int tip = 0;
    if (rolls && (b->kind == LOOSE_BALL || b->kind == LOOSE_WHEEL || (b->kind == LOOSE_BARREL && (b->vx || b->vy)))){
      /* It turns about its middle: the foot goes round it. */
      int r = FROM_UNITS(k->height) / 2;
      tip = b->roll;
      z += r - BYDIR(r, fx_cos(tip));
      x -= BYDIR(BYDIR(r, fx_sin(tip)), fx_cos(b->yaw));
      y -= BYDIR(BYDIR(r, fx_sin(tip)), fx_sin(b->yaw));
    }
    struct FigureDraw* d = draw_figure(f, k->fig, 0, 0, x, y, z, b->yaw, b->zone);
    if (!d) continue;
    d->tip = (short)tip;
    if (b->frozen){
      d->look = LOOK_TINTED;
      d->much = 130;
      d->tint = 180u << 1 | 330u << 11 | 420u << 21;
    }
    if (b->burning){
      glim_add(f, b->x, b->y, b->z + 60000, M(5), 330, 150, 40, b->zone);
      flames_draw(f, b->x, b->y, b->z + FROM_UNITS(k->height) / 3, FROM_UNITS(k->radius) * 3 / 4, fx_max(FROM_UNITS(k->height), CM(60)), 5, i);
    }
    if (b->lifted && b->lifted % 6 == 0) spark_new(b->x, b->y, b->z, 0, 0, -500, 18, 5, 0xF95, SPARK_LIGHT);
  }
}
