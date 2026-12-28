/* The sun lance (ARM_LANCE in shot.h, glass.h): gathers direct sunlight from
 * the nose lens into a focused straight-ahead beam. Only works when the sun is up and
 * the aircraft is not in shade (clouds, terrain shadows, local walls, or night).
 *
 * Effects along the beam:
 *   - Aircraft and ground targets straight ahead take steady HOW_RAY burn damage.
 *   - MELTS covers (ice) lower into real flowing water (g_water, water_wake).
 *   - BURNS covers (weed, grass, paper, cloth) catch bounded creeping fire and leave damp.
 *   - VITRIFIES covers (sand, damp) fuse into smooth, uncuttable COVER_GLASS. */
#include "glass.h"
#include "target.h"
#include "blast.h"
#include "stamp.h"
#include "spark.h"
#include "view.h"

#define LANCE_REACH_M 760            /* maximum metres from nose lens along flight axis */
#define BEAM_STEP_M 4                /* coarse ray step in metres */
#define SUN_CHECK_STEPS 8            /* local wall-shadow probes toward the sun */
#define SUN_CHECK_STEP_M 14          /* metres per local shade probe */
#define CLOUD_DECK_M 1700            /* altitude above which the cloud deck lies below us */
#define CLOUD_SHADE_MIN 52           /* dense cloud thickness that blocks direct sunlight */
#define MELT_RADIUS_M 24             /* metres melted around the focal spot */
#define MELT_STEP_H 48               /* 1/32 m melted per pulse (1.5 m; cuts dams at 90 m/s) */
#define MELT_POOL_DONE HEIGHT(4)     /* meltwater depth at which ice clears to damp */
#define BURN_RADIUS_M 12             /* metres directly ignited by the spot */
#define GLASS_RADIUS_M 12            /* metres vitrified per pulse */
#define FIRES_MAX 128                /* simultaneous creeping fire cells */
#define FIRE_LIFE 135                /* beats a single cell burns (~2.25 s) */
#define FIRE_SPREAD_MAX 3            /* hops a creeping fire may spread from the spot */
#define WEED_DROP_H 4                /* 1/32 m weed/grass sinks per burn tick */

/* One burning cell of a creeping fire. */
struct Fire {
  short cx;
  short cy;
  short life;
  unsigned char spread;
  unsigned char cover;
  short drop_left;                   /* remaining height units weed/grass may burn down */
};

static struct Fire fires[FIRES_MAX];
static int nf;
static int beam_on;                  /* 1 while firing in direct sunlight */
static int shaded_now;               /* 1 when trigger held in shade, clouds, or night */
static int spot_ok;                  /* 1 while beam reaches terrain within reach */
static int working;                  /* 1 while hurting a target or altering the ground */
static int spot_cov;                 /* COVER_* under the focal spot */
static int origin[3];                /* 16.16 m lens position */
static int spot[3];                  /* 16.16 m beam end / ground focal point */
static int reach_fix;                /* 16.16 m distance from origin to beam end */
static int focus;                    /* beats of steady ground focus */

void glass_open(void){
  nf = 0;
  beam_on = 0;
  shaded_now = 0;
  spot_ok = 0;
  working = 0;
  spot_cov = COVER_SAND;
  reach_fix = 0;
  focus = 0;
}

int glass_shaded(void){ return shaded_now; }
int glass_spot(int* out){
  if (!beam_on || !spot_ok) return 0;
  if (out){
    out[0] = spot[0];
    out[1] = spot[1];
    out[2] = spot[2];
  }
  return 1;
}

/* Match relief.c's drifting cloud banks so cloud shade works identically headless too. */
static int in_cloud_shade(int x, int y, int z, int clouds){
  if (!clouds || z >= M(CLOUD_DECK_M)) return 0;
  int xm = x >> 16, ym = y >> 16, t = g_beats;
  int a = fx_sin(xm * 29 + ym * 13 + t * 3);
  int b = fx_sin(ym * 37 - xm * 21 - t);
  int c = fx_sin(xm * 17 + ym * 53 + t * 3);
  int thick = ((a + b + (c >> 1)) >> 9) + clouds * 5 - 25;
  return thick >= CLOUD_SHADE_MIN;
}

/* Test whether world point (x, y, z) receives direct sunlight: checks sun elevation,
 * drifting clouds, relief.c's global shade map when initialized, and
 * a short local ray toward the sun so banks cast immediate shade. */
int glass_in_sun(int x, int y, int z){
  struct Hour h;
  day_light(g_time, &h);
  if (h.sun_up < DEGREES(4)) return 0;
  if (in_cloud_shade(x, y, z, h.clouds)) return 0;
  if (g_window[0] && relief_sun(x, y, z) < 110) return 0;
  int cu = fx_cos(h.sun_up);
  int sx = fx_cos(h.sun_yaw) * cu >> 14;
  int sy = fx_sin(h.sun_yaw) * cu >> 14;
  int sz = fx_sin(h.sun_up);
  int steps = g_window[0] ? SUN_CHECK_STEPS : 18;
  for (int k = 1; k <= steps; ++k){
    int dist = M(k * SUN_CHECK_STEP_M);
    int px = x + BYDIR(dist, sx);
    int py = y + BYDIR(dist, sy);
    int pz = z + BYDIR(dist, sz);
    if (land_ground(px, py) > pz + M(2)) return 0;
  }
  return 1;
}

/* Queue a single cell into the creeping fire list unless already burning. */
static void ignite_cell(int cx, int cy, int spread){
  if ((unsigned)cx > LAND_LAST || (unsigned)cy > LAND_LAST) return;
  int at = LAND_AT(cx, cy);
  int cov = g_cover[at];
  if (!(g_covers[cov].ways & BURNS) || g_water[at] > 16) return;
  for (int i = 0; i < nf; ++i){
    if (fires[i].cx == cx && fires[i].cy == cy){
      if (spread > fires[i].spread) fires[i].spread = (unsigned char)spread;
      if (fires[i].life < FIRE_LIFE / 2) fires[i].life = FIRE_LIFE / 2;
      return;
    }
  }
  if (nf >= FIRES_MAX) return;
  struct Fire* fi = &fires[nf++];
  fi->cx = (short)cx;
  fi->cy = (short)cy;
  fi->life = (short)(FIRE_LIFE + spark_random(40));
  fi->spread = (unsigned char)spread;
  fi->cover = (unsigned char)cov;
  /* Weed thickets and tall grass burn down in height so blocked channels open. */
  fi->drop_left = (cov == COVER_WEED || cov == COVER_WEED_GREEN) ? HEIGHT(24)
                : (cov == COVER_GRASS) ? HEIGHT(6) : 0;
}

/* Advance all active creeping fires: smoke, embers, local spread, and leaving damp sand. */
static void fires_beat(void){
  int x0 = LAND_LAST, y0 = LAND_LAST, x1 = 0, y1 = 0;
  int n = 0;
  for (int i = 0; i < nf; ++i){
    struct Fire f = fires[i];
    int at = LAND_AT(f.cx, f.cy);
    int wx = (f.cx << CELL_SHIFT) + M(2);
    int wy = (f.cy << CELL_SHIFT) + M(2);
    int wz = HEIGHT_TO_FIX(g_ground[at]);
    /* Water snuffs fire at once. */
    if (g_water[at] > 16){
      if (g_covers[g_cover[at]].ways & BURNS){
        g_cover[at] = COVER_DAMP;
        stamp_gone(at);
        if (f.cx < x0) x0 = f.cx;
        if (f.cx > x1) x1 = f.cx;
        if (f.cy < y0) y0 = f.cy;
        if (f.cy > y1) y1 = f.cy;
      }
      continue;
    }
    --f.life;
    if ((g_ticks + i) % 8 == 0){
      spark_new(wx + spark_about(M(2)), wy + spark_about(M(2)), wz + M(2),
                spark_about(2500), spark_about(2500), PER_BEAT(700) + spark_random(4000),
                54 + spark_random(24), 480, 0x333, SPARK_PUFF);
      if ((g_ticks + i) % 16 == 0)
        spark_new(wx + spark_about(M(2)), wy + spark_about(M(2)), wz + M(1),
                  spark_about(4000), spark_about(4000), PER_BEAT(900),
                  28 + spark_random(14), 70, 0x2AF, SPARK_LIGHT);
    }
    /* Lower burning weed or grass gradually while it burns. */
    if (f.drop_left > 0 && f.life % 6 == 0 && g_ground[at] > HEIGHT(202)){
      int d = fx_min(WEED_DROP_H, f.drop_left);
      g_ground[at] = (unsigned short)(g_ground[at] - d);
      f.drop_left = (short)(f.drop_left - d);
      stamp_gone(at);
      if (f.cx < x0) x0 = f.cx;
      if (f.cx > x1) x1 = f.cx;
      if (f.cy < y0) y0 = f.cy;
      if (f.cy > y1) y1 = f.cy;
    }
    /* Creeping spread to neighbouring burnable cells. */
    if (f.spread > 0 && f.life == FIRE_LIFE - 45){
      static short dx[4] = {1, -1, 0, 0};
      static short dy[4] = {0, 0, 1, -1};
      for (int d = 0; d < 4; ++d) ignite_cell(f.cx + dx[d], f.cy + dy[d], f.spread - 1);
    }
    if (f.life <= 0){
      if (g_covers[g_cover[at]].ways & BURNS){
        g_cover[at] = COVER_DAMP;
        g_damp[at] = 180;
        stamp_gone(at);
        if (f.cx < x0) x0 = f.cx;
        if (f.cx > x1) x1 = f.cx;
        if (f.cy < y0) y0 = f.cy;
        if (f.cy > y1) y1 = f.cy;
      }
      continue;
    }
    fires[n++] = f;
  }
  nf = n;
  if (x0 <= x1){
    land_changed(x0, y0, x1, y1);
    land_dirty(x0, y0, x1, y1);
    water_wake(x0, y0, x1, y1);
    sand_wake(x0, y0, x1, y1);
  }
}

/* Melt ice cells around the focal spot into real flowing water. */
static int melt_at(int x, int y){
  int cx = x >> CELL_SHIFT, cy = y >> CELL_SHIFT;
  int span = MELT_RADIUS_M / CELL_M + 1;
  int r2 = MELT_RADIUS_M * MELT_RADIUS_M;
  int changed = 0;
  for (int j = -span; j <= span; ++j) for (int i = -span; i <= span; ++i){
    int gx = cx + i, gy = cy + j;
    if ((unsigned)gx > LAND_LAST || (unsigned)gy > LAND_LAST) continue;
    int d2 = i * i * 16 + j * j * 16;
    if (d2 > r2) continue;
    int at = LAND_AT(gx, gy);
    if (!(g_covers[g_cover[at]].ways & MELTS)) continue;
    /* Stronger melt at the centre of the bright spot. */
    int step = d2 < r2 / 3 ? MELT_STEP_H : (MELT_STEP_H + 1) / 2;
    if (g_ground[at] > HEIGHT(204)){
      g_ground[at] = (unsigned short)(g_ground[at] - step);
      g_water[at] = (unsigned short)fx_min(60000, g_water[at] + step);
      g_damp[at] = 255;
      stamp_gone(at);
      /* Inherit spring water bits from adjacent water (e.g., W4) when breaching an ice dam. */
      int from = g_from[at];
      if (!from || from == FROM_POND){
        static short ox[4] = {1, -1, 0, 0};
        static short oy[4] = {0, 0, 1, -1};
        for (int k = 0; k < 4; ++k){
          int nb = land_at(gx + ox[k], gy + oy[k]);
          if (g_water[nb] && g_from[nb] && g_from[nb] < FROM_POND){
            from = g_from[nb];
            break;
          }
        }
        g_from[at] = (unsigned char)(from ? from : FROM_POND);
      }
      /* Once meltwater pools deeply over a flattened spot, expose damp ground underneath. */
      if (g_water[at] >= MELT_POOL_DONE) g_cover[at] = COVER_DAMP;
      changed = 1;
    }
  }
  if (changed){
    int x0 = fx_clamp(cx - span, 0, LAND_LAST), y0 = fx_clamp(cy - span, 0, LAND_LAST);
    int x1 = fx_clamp(cx + span, 0, LAND_LAST), y1 = fx_clamp(cy + span, 0, LAND_LAST);
    land_changed(x0, y0, x1, y1);
    land_dirty(x0, y0, x1, y1);
    water_wake(x0, y0, x1, y1);
    sand_wake(x0, y0, x1, y1);
    if (g_ticks % 2 == 0)
      spark_new(x + spark_about(M(5)), y + spark_about(M(5)), land_surface(x, y) + M(1),
                spark_about(6000), spark_about(6000), PER_BEAT(800) + spark_random(6000),
                38, 220, 0xFFE, SPARK_SPRAY);
  }
  return changed;
}

/* Fuse cuttable sand into smooth, permanent, mirroring COVER_GLASS. */
static int vitrify_at(int x, int y){
  int cx = x >> CELL_SHIFT, cy = y >> CELL_SHIFT;
  int span = GLASS_RADIUS_M / CELL_M + 1;
  int r2 = GLASS_RADIUS_M * GLASS_RADIUS_M;
  int changed = 0;
  for (int j = -span; j <= span; ++j) for (int i = -span; i <= span; ++i){
    int gx = cx + i, gy = cy + j;
    if ((unsigned)gx > LAND_LAST || (unsigned)gy > LAND_LAST) continue;
    int d2 = i * i * 16 + j * j * 16;
    if (d2 > r2) continue;
    int at = LAND_AT(gx, gy);
    if (!(g_covers[g_cover[at]].ways & VITRIFIES) || g_water[at] > 32) continue;
    g_cover[at] = COVER_GLASS;
    g_loose[at] = 0;
    g_damp[at] = 0;
    stamp_gone(at);
    changed = 1;
  }
  if (changed){
    int x0 = fx_clamp(cx - span, 0, LAND_LAST), y0 = fx_clamp(cy - span, 0, LAND_LAST);
    int x1 = fx_clamp(cx + span, 0, LAND_LAST), y1 = fx_clamp(cy + span, 0, LAND_LAST);
    land_changed(x0, y0, x1, y1);
    land_dirty(x0, y0, x1, y1);
    sand_wake(x0, y0, x1, y1);
    spark_new(x + spark_about(M(4)), y + spark_about(M(4)), land_surface(x, y) + M(1),
              spark_about(7000), spark_about(7000), PER_BEAT(1100),
              26, 80, 0x7FF, SPARK_LIGHT);
  }
  return changed;
}

/* Trace the focused sun lance straight ahead from the nose until it strikes terrain. */
static void trace_lance(void){
  struct Bird* b = &me.bird;
  origin[0] = b->x + BYDIR(M(5), b->nose_x);
  origin[1] = b->y + BYDIR(M(5), b->nose_y);
  origin[2] = b->z + BYDIR(M(5), b->nose_z);
  spot_ok = 0;
  int prev_d = 0;
  for (int m = BEAM_STEP_M; m <= LANCE_REACH_M; m += BEAM_STEP_M){
    int px = origin[0] + BYDIR(M(m), b->nose_x);
    int py = origin[1] + BYDIR(M(m), b->nose_y);
    int pz = origin[2] + BYDIR(M(m), b->nose_z);
    int at = land_at(px >> CELL_SHIFT, py >> CELL_SHIFT);
    int surf = HEIGHT_TO_FIX(g_ground[at] + g_water[at]);
    if (pz <= surf){
      int hit_m = m;
      for (int r = prev_d + 1; r <= m; ++r){
        px = origin[0] + BYDIR(M(r), b->nose_x);
        py = origin[1] + BYDIR(M(r), b->nose_y);
        pz = origin[2] + BYDIR(M(r), b->nose_z);
        surf = land_surface(px, py);
        if (pz <= surf){
          hit_m = r;
          break;
        }
      }
      spot[0] = px;
      spot[1] = py;
      spot[2] = surf + CM(40);
      reach_fix = M(hit_m);
      spot_ok = 1;
      return;
    }
    prev_d = m;
  }
  reach_fix = M(LANCE_REACH_M);
  spot[0] = origin[0] + BYDIR(reach_fix, b->nose_x);
  spot[1] = origin[1] + BYDIR(reach_fix, b->nose_y);
  spot[2] = origin[2] + BYDIR(reach_fix, b->nose_z);
}

/* Whether the beam goes through a target. */
static int pierced(struct Target* t){
  struct Bird* b = &me.bird;
  int x = t->x - origin[0], y = t->y - origin[1], z = t->z - origin[2];
  int d = BYDIR(x, b->nose_x) + BYDIR(y, b->nose_y) + BYDIR(z, b->nose_z);
  if (d <= 0 || d > reach_fix + t->reach) return 0;
  return fx_hypot3(x - BYDIR(d, b->nose_x), y - BYDIR(d, b->nose_y), z - BYDIR(d, b->nose_z)) <= t->reach + M(3);
}

int glass_touches(struct Target* t){
  if (!beam_on) return 0;
  return pierced(t) || (spot_ok && fx_near_hypot(t->x - spot[0], t->y - spot[1]) < t->reach + M(12));
}

/* Burn any hostile air or ground targets pierced by the straight-ahead beam. */
static void scorch_targets(void){
  int hurt_tick = (g_ticks & 3) == 0;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side == SIDE_US) continue;
    if (!pierced(t)) continue;
    working = 1;
    if (hurt_tick){
      if (target_hurt(i, 2, TARGET_ME, HOW_RAY))
        fx_burst(BLAST_SMALL | BLAST_THORN, t->x, t->y, t->z, t->vx, t->vy, t->vz);
      spark_new(t->x, t->y, t->z, spark_about(4000), spark_about(4000), PER_BEAT(500),
                16, 180, 0x4DF, SPARK_LIGHT);
    }
  }
}

int glass_lance(int fire){
  struct Bird* b = &me.bird;
  int was_shaded = shaded_now;
  fires_beat();
  beam_on = 0;
  shaded_now = 0;
  spot_ok = 0;
  working = 0;
  if (!fire || b->under || me.falling){
    focus = 0;
    return 0;
  }
  if (!glass_in_sun(b->x, b->y, b->z)){
    shaded_now = 1;
    focus = 0;
    if (!was_shaded) audio_shot(SFX_EMPTY, 0, 0);
    return 0;
  }
  beam_on = 1;
  trace_lance();
  scorch_targets();
  if (!spot_ok){
    focus = 0;
    return 1;
  }
  ++focus;
  spot_cov = land_cover(spot[0], spot[1]);
  int ways = g_covers[spot_cov].ways;
  if (ways & MELTS){
    working = 1;
    if (g_ticks % 2 == 0) melt_at(spot[0], spot[1]);
  } else if (ways & BURNS){
    working = 1;
    if (g_ticks % 2 == 0){
      int cx = spot[0] >> CELL_SHIFT, cy = spot[1] >> CELL_SHIFT;
      int span = BURN_RADIUS_M / CELL_M;
      for (int j = -span; j <= span; ++j) for (int i = -span; i <= span; ++i)
        if (i * i + j * j <= span * span) ignite_cell(cx + i, cy + j, FIRE_SPREAD_MAX);
    }
  } else if (ways & VITRIFIES){
    working = 1;
    if (focus >= 2 && g_ticks % 2 == 0) vitrify_at(spot[0], spot[1]);
  } else {
    /* Grazing the edge of an ice wall or dam still melts ice cells within the focal spot. */
    if (g_ticks % 2 == 0 && melt_at(spot[0], spot[1])) working = 1;
  }
  if (g_ticks % 3 == 0)
    spark_new(spot[0] + spark_about(M(2)), spot[1] + spark_about(M(2)), spot[2] + CM(60),
              spark_about(4000), spark_about(4000), PER_BEAT(500),
              20, 90, 0x9FF, SPARK_LIGHT);
  return 1;
}

void glass_draw(struct Frame* f){
  /* Draw active creeping fires anywhere in sight. */
  for (int i = 0; i < nf; ++i){
    struct Fire* fi = &fires[i];
    int wx = (fi->cx << CELL_SHIFT) + M(2);
    int wy = (fi->cy << CELL_SHIFT) + M(2);
    int wz = HEIGHT_TO_FIX(g_ground[LAND_AT(fi->cx, fi->cy)]) + M(2);
    int far;
    if (!in_sight(f, wx, wy, wz, M(8), &far) || far > M(1400)) continue;
    int flick = 480 + (fx_sin(g_beats * 1900 + i * 7919) >> 7);
    glow_add(f, wx, wy, wz, flick, (i & 1) ? 0x17F : 0x2AF, GLOW_ROUND);
  }
  if (!beam_on) return;
  /* Focused golden-white sun lance from the nose lens straight ahead. */
  int pulse = fx_sin(g_beats * 2400) >> 10;
  stroke_add(f, origin, spot, (short)(400 + pulse), (short)(spot_ok ? 240 : 140), 0x3DF, STROKE_LIGHT);
  stroke_add(f, origin, spot, (short)(150), (short)(spot_ok ? 95 : 65), 0xFFF, STROKE_COVERS);
  /* Bright glint at the lens itself. */
  glow_add(f, origin[0], origin[1], origin[2], (short)(520 + pulse * 4), 0xCFF, GLOW_ROUND);
  if (!spot_ok) return;
  /* Blazing focal spot on the ground. */
  int glow_r = working ? 1350 : 950;
  glow_add(f, spot[0], spot[1], spot[2], (short)(glow_r + pulse * 8), 0x5EF, GLOW_ROUND);
  glow_add(f, spot[0], spot[1], spot[2] + CM(30), (short)(560 + pulse * 4), 0xFFF, GLOW_ROUND);
  if (working) glow_add(f, spot[0], spot[1], spot[2] + CM(50), (short)(1600 + pulse * 10), 0x3AF, GLOW_RING);
}
