/* Procedural islands for free play: a seed chooses one of four island characters
 * (ring lagoon, great snow mountain, archipelago, or long ridge with a sea arch)
 * and places hills, cliffs, beaches, two kinds of woods, a highland lake whose
 * spring runs down to the sea, crystal caves of all eight hues, a glowcap hollow,
 * a warm steam spring, old ruins, and hanging sky islets.
 *
 * Everything is pure 32-bit integer arithmetic and evaluated column-by-column in
 * 8-row slices (`land_rows`, driven by JOB_LAND) so all four cores work in parallel
 * with zero cross-row races and bit-identical output on host and Dioptase. */
#include "game.h"
#include "body.h"
#include "crew.h"

#define SEA FREE_SEA
#define ARCH_ISLES 5

/* Precomputed macro layout of one island, derived deterministically from seed. */
struct LandPlan {
  int seed;
  int kind;                          /* 0 lagoon, 1 mountain, 2 archipelago, 3 ridge+arch */
  int rot;                           /* orientation angle 0..4095 */
  int cos_r;                         /* Q16 */
  int sin_r;
  int cx;                            /* island center (block coords) */
  int cz;
  int peak_x;                        /* highest point */
  int peak_z;
  int peak_h;
  /* Archipelago islet centers and radii (kind == 2). */
  int isle_x[ARCH_ISLES];
  int isle_z[ARCH_ISLES];
  int isle_r[ARCH_ISLES];
  int isle_h[ARCH_ISLES];
  /* Highland lake and downhill brook target. */
  int lake_x;
  int lake_z;
  int lake_y;
  int brook_x;
  int brook_z;
  /* Floating sky islets (2). */
  int sky_x[2];
  int sky_z[2];
  int sky_y[2];
  int sky_r[2];
  /* Old stone ruins (2). */
  int ruin_x[2];
  int ruin_z[2];
  int ruin_bell[2];
  /* Underground crystal caves (2), glowcap hollow, warm spring. */
  int cave_x[2];
  int cave_z[2];
  int cave_y[2];
  int cave_dx[2];
  int cave_dz[2];
  int hollow_x;
  int hollow_z;
  int warm_x;
  int warm_z;
  /* A drowned court on the floor of the sea: its middle and its floor. */
  int sunk_x;
  int sunk_z;
  int sunk_y;                        /* 0: the sea is too shallow for one */
  /* Where the skiff lies. */
  int ship_x;
  int ship_z;
  /* Start overlook and lamp position (resolved in land_finish). */
  int start_x;
  int start_y;
  int start_z;
  int start_yaw;
};

static struct LandPlan plan;
static int plan_ready;

/* ---- deterministic integer noise ---- */

/* Scramble a 32-bit unsigned integer into well-distributed pseudorandom bits. */
static unsigned mix32(unsigned h){
  h ^= h >> 16;
  h *= 0x7FEB352Du;
  h ^= h >> 15;
  h *= 0x846CA68Bu;
  h ^= h >> 16;
  return h;
}

/* Deterministic 2D grid hash returning 0..255. */
static int hash2(int x, int z, int salt){
  unsigned h = (unsigned)x * 374761393u ^ (unsigned)z * 668265263u ^ (unsigned)salt * 1442695041u;
  return (int)(mix32(h) >> 24);
}

/* Smooth cubic interpolation weight for t in 0..255, returning 0..256. */
static int smooth(int t){
  return (t * t * (768 - 2 * t)) >> 16;
}

/* Smooth 2D value noise at cell size (1 << shift), returning -128..127. */
static int noise2(int x, int z, int shift, int salt){
  int gx = x >> shift;
  int gz = z >> shift;
  int mask = (1 << shift) - 1;
  int tx = ((x & mask) << 8) >> shift;
  int tz = ((z & mask) << 8) >> shift;
  int sx = smooth(tx);
  int sz = smooth(tz);
  int a = hash2(gx, gz, salt);
  int b = hash2(gx + 1, gz, salt);
  int c = hash2(gx, gz + 1, salt);
  int d = hash2(gx + 1, gz + 1, salt);
  int top = a + (((b - a) * sx) >> 8);
  int bot = c + (((d - c) * sx) >> 8);
  return top + (((bot - top) * sz) >> 8) - 128;
}

/* Three-octave fractional Brownian motion, returning roughly -190..190. */
static int fbm2(int x, int z, int base_shift, int salt){
  int n0 = noise2(x, z, base_shift, salt);
  int n1 = noise2(x, z, base_shift - 1, salt + 17);
  int n2 = noise2(x, z, base_shift - 2, salt + 41);
  return n0 + (n1 >> 1) + (n2 >> 2);
}

/* Ridged noise emphasizing sharp mountain crests, returning 0..255. */
static int ridge2(int x, int z, int shift, int salt){
  int v = 128 - fx_abs(noise2(x, z, shift, salt));
  int v2 = (v * v) >> 6;
  int d = 128 - fx_abs(noise2(x, z, shift - 1, salt + 29));
  return fx_min(255, v2 + ((d * d) >> 8));
}

/* Pick a deterministic integer in [lo, hi] from a running seed. */
static int pick_range(unsigned* rng, int lo, int hi){
  if (hi <= lo) return lo;
  return lo + (int)(fx_rand(rng) % (unsigned)(hi - lo + 1));
}

/* ---- terrain heightfield ---- */

/* Heights of all columns, worked out once before the land is made from them. They lie
 * where the light of the corners will be, which nobody needs until there is land. */
#define HEIGHTS ((short*)g_vert)
static int heights_ready;

/* Evaluate base terrain elevation (before lake/brook/caves/ruins) at (x, z). */
static int height_at(int x, int z){
  int dx = x - plan.cx;
  int dz = z - plan.cz;
  /* Rotate into island-local coordinates (u, v). */
  int u = (dx * plan.cos_r + dz * plan.sin_r) >> FIX_SHIFT;
  int v = (-dx * plan.sin_r + dz * plan.cos_r) >> FIX_SHIFT;
  int warp_u = u + (noise2(x, z, 5, plan.seed + 3) >> 3);
  int warp_v = v + (noise2(x, z, 5, plan.seed + 11) >> 3);
  int wr = fx_hypot(warp_u, warp_v);
  int h_noise = fbm2(x, z, 5, plan.seed + 53);
  int detail = noise2(x, z, 3, plan.seed + 97);
  int h = 10;

  if (plan.kind == 0){
    /* Character 0: Lush ring lagoon atoll with outer hills, sandy inner coves,
     * a navigable sea channel, and a central green jewel islet. */
    int ring_d = fx_abs(wr - 56);
    int ring = fx_max(0, 30 - ring_d);
    /* Carve one navigable sea channel along +u. */
    int mouth = warp_u > 18 && fx_abs(warp_v) < 15 ? (15 - fx_abs(warp_v)) * 2 : 0;
    int back = warp_u < -12 ? fx_min(14, (-warp_u - 12) / 3) : 0;
    int rim = ring > 0 ? 18 + (ring * (20 + back)) / 30 + (h_noise >> 4) : 11;
    if (wr < 31){
      int mid = fx_max(0, 15 - wr);
      h = 20 + (mid * mid) / 14 + (detail >> 5);
    } else {
      h = rim - mouth;
    }
    if (ring_d < 14 && warp_u < -22){
      h += (14 - ring_d) / 2 + (ridge2(x, z, 5, plan.seed + 131) >> 5);
    }
    h = fx_min(h, 64);
  } else if (plan.kind == 1){
    /* Character 1: Graceful snow-capped mountain rising smoothly from wide green
     * foothills, sandy beaches, and a sheltered golden bay. */
    int body = fx_max(0, 92 - wr);
    int foothill = body > 0 ? 15 + (body * 18) / 92 + (body * body) / 520 : 10;
    int pdx = x - plan.peak_x;
    int pdz = z - plan.peak_z;
    int pr = fx_hypot(pdx, pdz);
    int cone = fx_max(0, 44 - pr);
    int peak = (cone * cone) / 54 + ((ridge2(x, z, 5, plan.seed + 149) * cone) >> 10);
    int terrace = h_noise / 16;
    int bay = warp_u > 34 && fx_abs(warp_v) < 26 ? (26 - fx_abs(warp_v)) / 3 : 0;
    h = foothill + peak + terrace + (detail >> 5) - bay;
    h = fx_min(h, 80);
  } else if (plan.kind == 2){
    /* Character 2: Archipelago of 5 varied islands linked by turquoise shallows. */
    h = 11 + (h_noise >> 5);
    for (int i = 0; i < ARCH_ISLES; ++i){
      int ix = x - plan.isle_x[i];
      int iz = z - plan.isle_z[i];
      int ir = fx_hypot(ix, iz) + (noise2(x, z, 4, plan.seed + 200 + i * 19) >> 4);
      int rad = plan.isle_r[i];
      if (ir < rad + 12){
        int t = fx_max(0, rad + 10 - ir);
        int ih = 16 + (t * plan.isle_h[i]) / (rad + 10);
        if (i == 1 && ir < rad / 2) ih += (ridge2(x, z, 5, plan.seed + 241) >> 5);
        if (ih > h) h = ih;
      }
    }
    /* Gentle turquoise sandbar shoal between islands 0 and 2. */
    int sx = (plan.isle_x[0] + plan.isle_x[2]) / 2;
    int sz = (plan.isle_z[0] + plan.isle_z[2]) / 2;
    int sr = fx_hypot(x - sx, z - sz);
    if (sr < 22 && h < 22) h = fx_max(h, 22 - sr / 6);
    h += detail >> 5;
    h = fx_min(h, 72);
  } else {
    /* Character 3: Sweeping twin-headland green island spanned by a great sea arch.
     * Keep coordinates unwarped near the arch so bridge deck and tunnel always align. */
    int au = fx_abs(u);
    int av = fx_abs(v);
    int width = 50 + (noise2(x, z, 5, plan.seed + 307) >> 4);
    int fall_u = fx_max(0, 88 - fx_abs(warp_u));
    int fall_v = fx_max(0, width - fx_abs(warp_v));
    int spine = (fall_u * fall_v) / 62;
    /* Twin lush headlands at u = -42 and u = +42. */
    int h1 = fx_max(0, 40 - fx_hypot(u + 42, v));
    int h2 = fx_max(0, 36 - fx_hypot(u - 42, v));
    int peaks = (h1 * h1) / 56 + (h2 * h2) / 62 + ((ridge2(x, z, 5, plan.seed + 331) * fx_max(h1, h2)) >> 10);
    h = 12 + spine + peaks + (h_noise >> 4) + (detail >> 5);
    /* Deep turquoise sea channel across the waist (v axis) beneath the arch bridge. */
    if (au < 16 && av > 11){
      int bay_cut = (16 - au) * 2;
      h -= bay_cut;
    }
    /* Bold natural stone bridge deck spanning u = -18..+18 at exact unwarped (u, v). */
    if (au <= 18 && av <= 12){
      int arch_top = 48 + (18 - au) / 3;
      int arch_w = fx_max(0, 12 - av);
      int bridge = 20 + (arch_top - 20) * arch_w / 10;
      if (bridge > h) h = bridge;
    }
    h = fx_min(h, 74);
  }

  /* Smooth fade to deep sea near map edges so every island sits cleanly in ocean. */
  int edge = fx_min(fx_min(x, WORLD_W - 1 - x), fx_min(z, WORLD_W - 1 - z));
  if (edge < 22) h = 8 + (h - 8) * edge / 22;
  return fx_clamp(h, 5, 92);
}

/* The same, from the table if it is there. */
static int base_height(int x, int z){
  if (heights_ready && x >= 0 && z >= 0 && x < WORLD_W && z < WORLD_W) return HEIGHTS[z * WORLD_W + x];
  return height_at(x, z);
}

/* Compute exact island-local rotated coordinates for placing features cleanly. */
static void local_to_world(int u, int v, int* wx, int* wz){
  *wx = fx_clamp(plan.cx + ((u * plan.cos_r - v * plan.sin_r) >> FIX_SHIFT), 28, WORLD_W - 29);
  *wz = fx_clamp(plan.cz + ((u * plan.sin_r + v * plan.cos_r) >> FIX_SHIFT), 28, WORLD_W - 29);
}

/* Build the deterministic macro plan for `seed` (O(1), called once per worker). */
static void build_plan(int seed){
  unsigned rng = mix32((unsigned)seed * 2654435761u + 1013904223u);
  plan.seed = seed;
  plan.kind = (int)((unsigned)seed % 4u);
  plan.rot = pick_range(&rng, 0, ANGLE_MASK);
  plan.cos_r = fx_cos(plan.rot);
  plan.sin_r = fx_sin(plan.rot);
  plan.cx = 120 + pick_range(&rng, -8, 8);
  plan.cz = 120 + pick_range(&rng, -8, 8);
  plan.peak_x = plan.cx;
  plan.peak_z = plan.cz;
  plan.peak_h = 60;

  if (plan.kind == 0){
    local_to_world(-54, pick_range(&rng, -12, 12), &plan.peak_x, &plan.peak_z);
    local_to_world(-52, pick_range(&rng, -8, 8), &plan.lake_x, &plan.lake_z);
    local_to_world(-28, 0, &plan.brook_x, &plan.brook_z);
  } else if (plan.kind == 1){
    int pu = pick_range(&rng, -16, -4);
    int pv = pick_range(&rng, -10, 10);
    local_to_world(pu, pv, &plan.peak_x, &plan.peak_z);
    local_to_world(10, pick_range(&rng, -14, 14), &plan.lake_x, &plan.lake_z);
    local_to_world(46, 0, &plan.brook_x, &plan.brook_z);
  } else if (plan.kind == 2){
    /* 5 well-separated archipelago islands around the map. */
    int base_a = plan.rot;
    int dists[ARCH_ISLES];
    int rads[ARCH_ISLES];
    int heights[ARCH_ISLES];
    dists[0] = 34; rads[0] = 34; heights[0] = 22;  /* home meadow isle */
    dists[1] = 48; rads[1] = 30; heights[1] = 46;  /* tall craggy peak isle */
    dists[2] = 52; rads[2] = 26; heights[2] = 24;  /* forest isle */
    dists[3] = 56; rads[3] = 22; heights[3] = 28;  /* ruin headland */
    dists[4] = 46; rads[4] = 20; heights[4] = 18;  /* quiet outer cay */
    for (int i = 0; i < ARCH_ISLES; ++i){
      int a = (base_a + i * 820 + pick_range(&rng, -140, 140)) & ANGLE_MASK;
      int d = dists[i] + pick_range(&rng, -5, 5);
      plan.isle_x[i] = fx_clamp(120 + ((fx_cos(a) * d) >> FIX_SHIFT), 44, WORLD_W - 45);
      plan.isle_z[i] = fx_clamp(120 + ((fx_sin(a) * d) >> FIX_SHIFT), 44, WORLD_W - 45);
      plan.isle_r[i] = rads[i] + pick_range(&rng, -3, 4);
      plan.isle_h[i] = heights[i] + pick_range(&rng, -3, 5);
    }
    plan.peak_x = plan.isle_x[1];
    plan.peak_z = plan.isle_z[1];
    plan.lake_x = plan.isle_x[1] + (120 - plan.isle_x[1]) / 6;
    plan.lake_z = plan.isle_z[1] + (120 - plan.isle_z[1]) / 6;
    plan.brook_x = 120;
    plan.brook_z = 120;
  } else {
    local_to_world(-40, 0, &plan.peak_x, &plan.peak_z);
    local_to_world(-34, pick_range(&rng, -6, 6), &plan.lake_x, &plan.lake_z);
    local_to_world(-10, 22, &plan.brook_x, &plan.brook_z);
  }

  /* Measure actual lake elevation so the spring sits neatly on the slope. */
  plan.lake_y = fx_clamp(base_height(plan.lake_x, plan.lake_z) - 2, SEA + 8, 66);

  /* Two floating sky islets hanging clearly in the open air over scenic flanks. */
  for (int k = 0; k < 2; ++k){
    int a = (plan.rot + 700 + k * 2048 + pick_range(&rng, -260, 260)) & ANGLE_MASK;
    int d = pick_range(&rng, 44, 68);
    plan.sky_x[k] = fx_clamp(120 + ((fx_cos(a) * d) >> FIX_SHIFT), 36, WORLD_W - 37);
    plan.sky_z[k] = fx_clamp(120 + ((fx_sin(a) * d) >> FIX_SHIFT), 36, WORLD_W - 37);
    plan.sky_y[k] = pick_range(&rng, 70, 86);
    plan.sky_r[k] = pick_range(&rng, 7, 10);
  }

  /* Place two old ruins on dry, gently sloped elevated sites (never on sheer cliffs). */
  for (int k = 0; k < 2; ++k){
    int best_x = plan.cx;
    int best_z = plan.cz;
    int best_s = -9999;
    for (int t = 0; t < 28; ++t){
      int u = (k == 0 ? 20 : -24) + pick_range(&rng, -36, 36);
      int v = (k == 0 ? 28 : -32) + pick_range(&rng, -26, 26);
      int wx, wz;
      local_to_world(u, v, &wx, &wz);
      int h = base_height(wx, wz);
      int sl = fx_abs(base_height(wx + 3, wz) - base_height(wx - 3, wz)) +
               fx_abs(base_height(wx, wz + 3) - base_height(wx, wz - 3));
      int score = (h >= SEA + 4 && h <= 54) ? 120 - fx_abs(h - 36) - sl * 12 : -200;
      if (plan.kind == 3 && fx_hypot(wx - plan.cx, wz - plan.cz) < 26) score -= 300;
      if (fx_hypot(wx - plan.lake_x, wz - plan.lake_z) < 18) score -= 200;
      if (k == 1 && fx_hypot(wx - plan.ruin_x[0], wz - plan.ruin_z[0]) < 36) score -= 200;
      if (score > best_s){
        best_s = score;
        best_x = wx;
        best_z = wz;
      }
    }
    plan.ruin_x[k] = best_x;
    plan.ruin_z[k] = best_z;
    plan.ruin_bell[k] = pick_range(&rng, 0, 7);
  }

  /* Two crystal caves carved beneath hillsides, plus a glowcap hollow and warm spring. */
  for (int k = 0; k < 2; ++k){
    int u = (k == 0 ? -18 : 16) + pick_range(&rng, -18, 18);
    int v = (k == 0 ? -24 : 24) + pick_range(&rng, -16, 16);
    local_to_world(u, v, &plan.cave_x[k], &plan.cave_z[k]);
    plan.cave_y[k] = pick_range(&rng, 14, 21);
    int a = pick_range(&rng, 0, ANGLE_MASK);
    plan.cave_dx[k] = fx_cos(a);
    plan.cave_dz[k] = fx_sin(a);
  }
  int hu = pick_range(&rng, -28, 28);
  int hv = pick_range(&rng, 14, 34);
  local_to_world(hu, hv, &plan.hollow_x, &plan.hollow_z);

  /* Warm spring: look for a coastal/lowland spot just above sea level. */
  plan.warm_x = plan.cx;
  plan.warm_z = plan.cz;
  int warm_best = -9999;
  for (int t = 0; t < 24; ++t){
    int u = pick_range(&rng, -56, 56);
    int v = pick_range(&rng, -56, 56);
    int wx, wz;
    local_to_world(u, v, &wx, &wz);
    int h = base_height(wx, wz);
    int s = (h >= SEA + 1 && h <= SEA + 10) ? 100 - fx_abs(h - (SEA + 4)) * 6 : -100;
    if (fx_hypot(wx - plan.lake_x, wz - plan.lake_z) < 22) s -= 200;
    if (s > warm_best){
      warm_best = s;
      plan.warm_x = wx;
      plan.warm_z = wz;
    }
  }

  /* The drowned court: where the sea is deep and its floor nearly level, not too far out. */
  int sunk_best = -9999;
  plan.sunk_y = 0;
  for (int t = 0; t < 72; ++t){
    int a = pick_range(&rng, 0, ANGLE_MASK);
    int dist = pick_range(&rng, 44, 98);
    int wx = plan.cx + ((fx_cos(a) * dist) >> FIX_SHIFT);
    int wz = plan.cz + ((fx_sin(a) * dist) >> FIX_SHIFT);
    if (wx < 22 || wz < 22 || wx > WORLD_W - 23 || wz > WORLD_W - 23) continue;
    int h = base_height(wx, wz);
    if (h > SEA - 8 || h < 5) continue;
    int bend = fx_abs(base_height(wx + 5, wz) - h) + fx_abs(base_height(wx - 5, wz) - h) +
               fx_abs(base_height(wx, wz + 5) - h) + fx_abs(base_height(wx, wz - 5) - h);
    int s = 200 - bend * 10 - fx_abs(h - (SEA - 11)) * 4 - dist;
    if (s > sunk_best){
      sunk_best = s;
      plan.sunk_x = wx;
      plan.sunk_z = wz;
      plan.sunk_y = h;
    }
  }
  plan_ready = 1;
}

/* ---- column feature helpers ---- */

/* Check if (x, z) lies inside the carved lake basin or downhill brook trench. */
static int brook_cut(int x, int z, int h){
  int dl = fx_hypot(x - plan.lake_x, z - plan.lake_z);
  if (dl <= 7){
    int depth = 3 - dl / 3;
    int floor_y = plan.lake_y - depth;
    if (h > floor_y) return floor_y;
  }
  /* Segment from lake center toward brook target: carve a gentle channel. */
  int ax = plan.lake_x;
  int az = plan.lake_z;
  int bx = plan.brook_x;
  int bz = plan.brook_z;
  int dx = bx - ax;
  int dz = bz - az;
  int len2 = dx * dx + dz * dz;
  if (len2 < 16) return h;
  int t = ((x - ax) * dx + (z - az) * dz) * 256 / len2;
  if (t < 24 || t > 270) return h;
  int px = ax + (dx * t) / 256;
  int pz = az + (dz * t) / 256;
  int perp = fx_hypot(x - px, z - pz);
  if (perp <= 2){
    int want = plan.lake_y - (plan.lake_y - SEA) * t / 260 - (2 - perp);
    if (want < h) return fx_max(want, SEA - 2);
  }
  return h;
}

/* Deterministic tree check in a 6x6 cell grid: fills trunk/canopy in column (x, z). */
static void place_trees_in_col(unsigned char* col, int x, int z, int surf_y){
  if (surf_y < SEA + 2 || surf_y > 68) return;
  int gx = x / 6;
  int gz = z / 6;
  for (int dz = -1; dz <= 1; ++dz){
    for (int dx = -1; dx <= 1; ++dx){
      int cx = gx + dx;
      int cz = gz + dz;
      int h0 = hash2(cx, cz, plan.seed + 503);
      if (h0 > 138) continue;
      int tx = cx * 6 + 1 + (hash2(cx, cz, plan.seed + 521) & 3);
      int tz = cz * 6 + 1 + (hash2(cx, cz, plan.seed + 547) & 3);
      int rx = x - tx;
      int rz = z - tz;
      if (rx * rx + rz * rz > 9) continue;
      /* Keep trees clear of ruins, lake, warm spring, sea arch, and brook cuts. */
      if (fx_hypot(tx - plan.lake_x, tz - plan.lake_z) < 11) continue;
      if (fx_hypot(tx - plan.warm_x, tz - plan.warm_z) < 9) continue;
      if (fx_hypot(tx - plan.ruin_x[0], tz - plan.ruin_z[0]) < 9) continue;
      if (fx_hypot(tx - plan.ruin_x[1], tz - plan.ruin_z[1]) < 9) continue;
      if (plan.kind == 3){
        int adx = tx - plan.cx;
        int adz = tz - plan.cz;
        int au = fx_abs((adx * plan.cos_r + adz * plan.sin_r) >> FIX_SHIFT);
        int av = fx_abs((-adx * plan.sin_r + adz * plan.cos_r) >> FIX_SHIFT);
        if (au <= 19 && av <= 24) continue;
      }
      int th = base_height(tx, tz);
      if (th < SEA + 3 || th > 64) continue;
      if (fx_abs(surf_y - th) > 4 || !(g_blocks[col[surf_y]].flags & BF_SOLID)) continue;
      /* Only grow on gentle wooded ground (skip steep cliffs and open meadows). */
      int slope = fx_abs(base_height(tx + 2, tz) - base_height(tx - 2, tz)) +
                  fx_abs(base_height(tx, tz + 2) - base_height(tx, tz - 2));
      if (slope > 5) continue;
      int grove = noise2(tx, tz, 5, plan.seed + 577);
      if (grove < -24) continue;
      int pine = th > 44 || grove > 48;
      if (pine){
        /* Tall layered conifer: trunk + conical pine tiers. */
        int height = 7 + (h0 & 3);
        if (rx == 0 && rz == 0){
          for (int y = th + 1; y <= th + height && y < WORLD_H - 2; ++y) col[y] = BLOCK_LOG;
          if (th + height + 1 < WORLD_H - 1) col[th + height + 1] = BLOCK_PINE;
        }
        int dist2 = rx * rx + rz * rz;
        for (int dy = 3; dy <= height; ++dy){
          int rad2 = dy > height - 2 ? 1 : dy > height - 4 ? 2 : 5;
          if (dist2 <= rad2 && (rx || rz)){
            int yy = th + dy;
            if (yy < WORLD_H - 1 && col[yy] == BLOCK_AIR) col[yy] = BLOCK_PINE;
          }
        }
      } else {
        /* Warm leafy deciduous or blossom tree. */
        int height = 4 + (h0 & 3);
        int leaf = (h0 & 15) < 3 ? BLOCK_BLOSSOM : BLOCK_LEAVES;
        if (rx == 0 && rz == 0){
          for (int y = th + 1; y <= th + height && y < WORLD_H - 2; ++y) col[y] = BLOCK_LOG;
        }
        int dist2 = rx * rx + rz * rz;
        for (int dy = height - 1; dy <= height + 2; ++dy){
          int rad2 = dy == height + 2 ? 2 : 5;
          if (dist2 <= rad2){
            int yy = th + dy;
            if (yy < WORLD_H - 1 && col[yy] == BLOCK_AIR) col[yy] = (unsigned char)leaf;
          }
        }
      }
    }
  }
}

/* Carve the monumental natural sea arch for Character 3 in column (x, z). */
static void carve_sea_arch(unsigned char* col, int x, int z){
  if (plan.kind != 3) return;
  int dx = x - plan.cx;
  int dz = z - plan.cz;
  int u = (dx * plan.cos_r + dz * plan.sin_r) >> FIX_SHIFT;
  int v = (-dx * plan.sin_r + dz * plan.cos_r) >> FIX_SHIFT;
  if (fx_abs(u) > 15 || fx_abs(v) > 22) return;
  /* Semicircular vault: y = 24..38+ under the bridge deck at y = 44..50. */
  int span = 14 * 14 - u * u;
  if (span <= 0) return;
  int top = SEA + 4 + (fx_isqrt(span) * 14) / 14;
  for (int y = SEA + 1; y < top && y < WORLD_H - 2; ++y) col[y] = BLOCK_AIR;
  for (int y = SEA - 4; y <= SEA; ++y) if (y > 1) col[y] = BLOCK_WATER;
}

/* Carve crystal caves (all 8 hues) and glowcap hollow in column (x, z). */
static void carve_caves_in_col(unsigned char* col, int x, int z, int surf_y){
  /* Two winding crystal caves with all 8 crystal hues. */
  for (int k = 0; k < 2; ++k){
    int dx = x - plan.cave_x[k];
    int dz = z - plan.cave_z[k];
    if (fx_abs(dx) > 22 || fx_abs(dz) > 22) continue;
    int along = (dx * plan.cave_dx[k] + dz * plan.cave_dz[k]) >> FIX_SHIFT;
    int aside = (-dx * plan.cave_dz[k] + dz * plan.cave_dx[k]) >> FIX_SHIFT;
    if (fx_abs(along) > 18) continue;
    int bend = noise2(along * 4, k * 37, 4, plan.seed + 701) >> 5;
    int a2 = (aside - bend) * (aside - bend);
    if (a2 > 36) continue;
    int rad = 5 + (hash2(along / 3, k, plan.seed + 719) & 1);
    int cy = plan.cave_y[k] + (along > 6 ? (along - 6) / 2 : 0);
    int dy2_max = rad * rad - a2;
    if (dy2_max <= 0) continue;
    int dy = fx_isqrt(dy2_max);
    int y0 = fx_max(4, cy - dy);
    int y1 = fx_min(surf_y + 2, cy + dy);
    for (int y = y0; y <= y1; ++y){
      if (y <= SEA && surf_y <= SEA + 1) continue;
      col[y] = BLOCK_AIR;
    }
    if (y0 > 3 && y0 < surf_y){
      col[y0 - 1] = BLOCK_SLATE;
      int h = hash2(x, z, plan.seed + 733 + k * 13);
      if (h < 34 && col[y0] == BLOCK_AIR){
        /* All 8 crystal hues distributed cleanly across the two caves. */
        int hue = (k * 4 + (h % 4) + ((x + z) & 1)) & 7;
        col[y0] = (unsigned char)(BLOCK_CRYSTAL_GREEN + hue);
        if (h < 14 && y0 + 1 < y1) col[y0 + 1] = (unsigned char)(BLOCK_CRYSTAL_GREEN + hue);
      }
    }
  }

  /* Mossy glowcap hollow tucked into a hillside. */
  int hx = x - plan.hollow_x;
  int hz = z - plan.hollow_z;
  int hr2 = hx * hx + hz * hz;
  if (hr2 <= 49 && surf_y >= SEA + 5){
    int hbase = fx_max(SEA + 2, base_height(plan.hollow_x, plan.hollow_z) - 5);
    int htop = hbase + 4 + (49 - hr2) / 14;
    for (int y = hbase; y <= htop && y < surf_y + 2; ++y) col[y] = BLOCK_AIR;
    if (hbase > 2){
      col[hbase - 1] = (hr2 & 1) ? BLOCK_MOSS : BLOCK_HUMUS;
      int hh = hash2(x, z, plan.seed + 761);
      if (hh < 42 && col[hbase] == BLOCK_AIR){
        col[hbase] = (unsigned char)(hh < 22 ? BLOCK_GLOWCAP : hh < 32 ? BLOCK_CAP_BLUE : BLOCK_CAP_PALE);
      }
    }
  }
}

/* Place floating sky islets, old stone ruins, and warm steam spring in column (x, z). */
static void place_landmarks_in_col(unsigned char* col, int x, int z, int surf_y){
  /* Floating sky islets with cloudstone underside, float veins, blossom tree, rope tail. */
  for (int k = 0; k < 2; ++k){
    int dx = x - plan.sky_x[k];
    int dz = z - plan.sky_z[k];
    int r = plan.sky_r[k];
    int d2 = dx * dx + dz * dz;
    if (d2 > r * r) continue;
    int top = plan.sky_y[k];
    int depth = ((r * r - d2) * (r + 1)) / (r * r + 1);
    int n = hash2(x, z, plan.seed + 811 + k * 23) & 1;
    for (int d = 0; d <= depth + n; ++d){
      int yy = top - d;
      if (yy < 10 || yy >= WORLD_H - 2) continue;
      if (d == 0) col[yy] = BLOCK_WINDGRASS;
      else if (d == depth + n && ((x + z) & 3) == 0) col[yy] = BLOCK_FLOAT;
      else col[yy] = BLOCK_CLOUDSTONE;
    }
    /* Small palewood & blossom tree near islet center. */
    if (dx == 1 && dz == -1){
      for (int y = 1; y <= 4; ++y) if (top + y < WORLD_H - 1) col[top + y] = BLOCK_PALEWOOD;
    }
    int t2 = (dx - 1) * (dx - 1) + (dz + 1) * (dz + 1);
    if (t2 <= 4){
      for (int y = 4; y <= (t2 <= 1 ? 6 : 5); ++y){
        if (top + y < WORLD_H - 1 && col[top + y] == BLOCK_AIR) col[top + y] = BLOCK_BLOSSOM;
      }
    }
    /* Hanging rope tail beneath the edge. */
    if (dx == 0 && dz == r - 2){
      for (int y = 1; y <= 10; ++y) if (top - depth - y > SEA + 2) col[top - depth - y] = BLOCK_ROPEWORK;
    }
  }

  /* Old weathered stone ruins (two small pavilions with pillars, carved lintels, bell/lantern). */
  for (int k = 0; k < 2; ++k){
    int dx = x - plan.ruin_x[k];
    int dz = z - plan.ruin_z[k];
    if (fx_abs(dx) > 4 || fx_abs(dz) > 4) continue;
    int base = fx_max(SEA + 2, base_height(plan.ruin_x[k], plan.ruin_z[k]));
    /* Compact plinth foundation so ruins nestle naturally on hilltops. */
    int foot = fx_max(base - 4, fx_min(surf_y, base - 2));
    for (int y = foot; y <= base; ++y){
      if (y > 1) col[y] = (dx == 0 || dz == 0) ? BLOCK_OLD_TILE : BLOCK_OLD_BRICK;
    }
    for (int y = base + 1; y <= base + 8 && y < WORLD_H - 1; ++y) col[y] = BLOCK_AIR;
    int corner = fx_abs(dx) == 3 && fx_abs(dz) == 3;
    int wall = (fx_abs(dx) == 3 || fx_abs(dz) == 3) && fx_abs(dx) <= 3 && fx_abs(dz) <= 3;
    if (corner){
      int ph = 5 + ((dx + dz + k) & 1);
      for (int y = 1; y <= ph; ++y) col[base + y] = BLOCK_OLD_PILLAR;
      col[base + ph + 1] = BLOCK_OLD_CARVED;
    } else if (wall && fx_abs(dx) > 1 && fx_abs(dz) > 1){
      int wh = 2 + (hash2(x, z, plan.seed + 853) & 1);
      for (int y = 1; y <= wh; ++y) col[base + y] = BLOCK_OLD_BRICK;
    }
    if (dx == 0 && dz == 0){
      col[base + 1] = BLOCK_OLD_CARVED;
      col[base + 2] = (unsigned char)(k == 0 ? BLOCK_LANTERN : BLOCK_BELL0 + plan.ruin_bell[k]);
    }
  }

  /* Warm geothermal spring: ember bed beneath shallow water creates a steam column. */
  int wx = x - plan.warm_x;
  int wz = z - plan.warm_z;
  int wr2 = wx * wx + wz * wz;
  if (wr2 <= 16){
    int wy = fx_max(SEA + 1, base_height(plan.warm_x, plan.warm_z));
    if (wr2 <= 5){
      col[wy - 2] = BLOCK_BASALT;
      col[wy - 1] = wr2 <= 2 ? BLOCK_EMBER : BLOCK_BASALT;
      col[wy] = BLOCK_WATER;
      for (int y = wy + 1; y <= wy + 6 && y < WORLD_H - 1; ++y) col[y] = BLOCK_AIR;
    } else if (wr2 <= 12){
      col[wy] = BLOCK_BASALT;
      if (col[wy + 1] != BLOCK_AIR && wy + 1 < WORLD_H - 1) col[wy + 1] = BLOCK_AIR;
    }
  }
}

/* A column of the drowned court: a round floor of old tiles with a ring of pillars, some of
 * them broken, a star on a stone in the middle whose light one sees from the shore at
 * night, and a garden of corals and kelp around it. */
#define COURT 6                      /* blocks from the middle to the rim */
#define COURT_GARDEN 13
static void place_court_in_col(unsigned char* col, int x, int z, int surf_y){
  int dx = x - plan.sunk_x;
  int dz = z - plan.sunk_z;
  int r2 = dx * dx + dz * dz;
  if (!plan.sunk_y || r2 > COURT_GARDEN * COURT_GARDEN) return;
  int dice = hash2(x, z, plan.seed + 977) & 255;
  int floor = plan.sunk_y;
  if (r2 > COURT * COURT + 6){
    /* The garden stands on the floor of the sea as it is. */
    if (surf_y >= SEA - 4) return;
    int high = 0;
    int kind = BLOCK_KELP;
    if (dice < 22){ kind = BLOCK_CORAL_RED; high = 1 + dice % 3; }
    else if (dice < 40){ kind = BLOCK_CORAL_GOLD; high = 1 + dice % 2; }
    else if (dice < 74) high = 3 + dice % 5;
    else if (dice < 78){ kind = BLOCK_CRYSTAL_BLUE; high = 1; }
    for (int y = surf_y + 1; y <= surf_y + high && y < SEA - 1; ++y) col[y] = (unsigned char)kind;
    return;
  }
  for (int y = fx_max(fx_min(surf_y, floor) - 1, 2); y < floor; ++y) col[y] = BLOCK_OLD_BRICK;
  int ring = r2 > 4 && r2 <= 10;
  col[floor] = (unsigned char)(ring ? BLOCK_OLD_CARVED : dice < 30 ? BLOCK_SEABED : BLOCK_OLD_TILE);
  for (int y = floor + 1; y <= SEA; ++y) col[y] = BLOCK_WATER;
  int ax = fx_abs(dx);
  int az = fx_abs(dz);
  if ((ax == 6 && az == 0) || (ax == 0 && az == 6) || (ax == 4 && az == 4)){
    int high = 2 + dice % 6;
    for (int y = 1; y <= high; ++y) col[floor + y] = BLOCK_OLD_PILLAR;
    if (high >= 5) col[floor + high + 1] = (unsigned char)(dice & 8 ? BLOCK_LANTERN : BLOCK_OLD_CARVED);
  }
  if (r2 == 0){
    col[floor + 1] = BLOCK_OLD_CARVED;
    col[floor + 2] = BLOCK_STAR;
  }
}

/* ---- parallel row generation (JOB_LAND) ---- */

void land_rows(int step, int z0, int z1){
  int seed = step % LAND_BLOCKS;
  if (!plan_ready || plan.seed != seed){
    heights_ready = 0;
    build_plan(seed);
  }
  if (step < LAND_BLOCKS){
    for (int z = z0; z < z1; ++z) for (int x = 0; x < WORLD_W; ++x) HEIGHTS[z * WORLD_W + x] = (short)height_at(x, z);
    return;
  }
  heights_ready = 1;
  for (int z = z0; z < z1; ++z){
    for (int x = 0; x < WORLD_W; ++x){
      unsigned char* col = g_vox + (CELL(x, z) << COLUMN_SHIFT);
      g_region[x + z * WORLD_W] = 0;

      int raw_h = base_height(x, z);
      int h = brook_cut(x, z, raw_h);
      int slope = fx_abs(base_height(fx_min(x + 2, WORLD_W - 1), z) - base_height(fx_max(x - 2, 0), z)) +
                  fx_abs(base_height(x, fx_min(z + 2, WORLD_W - 1)) - base_height(x, fx_max(z - 2, 0)));
      int meadow_n = noise2(x, z, 4, plan.seed + 601);

      /* Solid ground up to h. */
      col[0] = BLOCK_RIND_BLACK;
      for (int y = 1; y <= h; ++y){
        unsigned char b = BLOCK_STONE;
        if (y == h){
          if (h <= SEA - 5) b = BLOCK_SEABED;
          else if (h <= SEA + 2) b = BLOCK_SAND;
          else if (h >= 60) b = BLOCK_SNOW;
          else if (h >= 54) b = slope > 11 ? BLOCK_CLIFF : BLOCK_SNOWY_GRASS;
          else if (slope > 11) b = BLOCK_CLIFF;
          else if (meadow_n > 24 && h < 48) b = BLOCK_MEADOW;
          else b = BLOCK_GRASS;
        } else if (y >= h - 2){
          if (h <= SEA + 2) b = BLOCK_SAND;
          else if (slope > 11 || h >= 58) b = BLOCK_CLIFF;
          else b = BLOCK_DIRT;
        } else if (y <= 6){
          b = BLOCK_BASALT;
        }
        col[y] = b;
      }

      /* Sea water or air above h. */
      int water_top = SEA;
      if (fx_hypot(x - plan.lake_x, z - plan.lake_z) <= 7 && plan.lake_y > water_top) water_top = plan.lake_y;
      for (int y = h + 1; y < WORLD_H; ++y){
        col[y] = (unsigned char)(y <= water_top ? BLOCK_WATER : BLOCK_AIR);
      }

      carve_sea_arch(col, x, z);
      carve_caves_in_col(col, x, z, h);
      place_court_in_col(col, x, z, h);
      place_landmarks_in_col(col, x, z, h);
      place_trees_in_col(col, x, z, h);
    }
  }
}

/* ---- finishing pass on main core ---- */

/* Find a dry, scenic shore/meadow overlook facing the island landmark and add marks. */
static void place_start_and_spring(void){
  /* Put live water springs at the highland lake lip facing the downhill brook. */
  int dx = plan.brook_x - plan.lake_x;
  int dz = plan.brook_z - plan.lake_z;
  int far = fx_max(fx_hypot(dx, dz), 1);
  int sx = fx_clamp(plan.lake_x + dx * 6 / far, 8, WORLD_W - 9);
  int sz = fx_clamp(plan.lake_z + dz * 6 / far, 8, WORLD_W - 9);
  VOX(sx, plan.lake_y, sz) = BLOCK_SPRING;
  if (sx + 1 < WORLD_W - 2) VOX(sx + 1, plan.lake_y, sz) = BLOCK_SPRING;

  /* Look for a scenic dry shore/meadow overlook with open sky and clear forward view. */
  int look_tx = plan.kind == 3 ? plan.cx : plan.peak_x;
  int look_tz = plan.kind == 3 ? plan.cz : plan.peak_z;
  int best_x = -1;
  int best_y = SEA + 4;
  int best_z = -1;
  int best_score = -999999;

  for (int i = 0; i < 64; ++i){
    int a = (plan.rot + i * 64) & ANGLE_MASK;
    for (int dist = 24; dist <= 86; dist += 4){
      int cx = fx_clamp(plan.cx + ((fx_cos(a) * dist) >> FIX_SHIFT), 20, WORLD_W - 21);
      int cz = fx_clamp(plan.cz + ((fx_sin(a) * dist) >> FIX_SHIFT), 20, WORLD_W - 21);
      /* Skip the sea-arch span, ruins, and downhill brook corridor. */
      if (plan.kind == 3 && fx_hypot(cx - plan.cx, cz - plan.cz) < 28) continue;
      if (fx_hypot(cx - plan.lake_x, cz - plan.lake_z) < 18) continue;
      if (fx_hypot(cx - plan.brook_x, cz - plan.brook_z) < 18) continue;
      if (fx_hypot(cx - plan.ruin_x[0], cz - plan.ruin_z[0]) < 12) continue;
      if (fx_hypot(cx - plan.ruin_x[1], cz - plan.ruin_z[1]) < 12) continue;
      int y = WORLD_H - 3;
      while (y > SEA && VOX(cx, y, cz) == BLOCK_AIR) y -= 1;
      int ground = VOX(cx, y, cz);
      if (ground != BLOCK_GRASS && ground != BLOCK_MEADOW && ground != BLOCK_SAND) continue;
      if (y < SEA + 2 || y > SEA + 20) continue;
      /* Require open sky straight above (never inside a cave, arch, or tree) and
       * a walkable 3x3 patch (neighbors within +-1 block of y, no wall beside us). */
      int ok = 1;
      for (int yy = y + 1; yy < WORLD_H - 1 && ok; ++yy){
        if (VOX(cx, yy, cz) != BLOCK_AIR) ok = 0;
      }
      for (int oz = -1; oz <= 1 && ok; ++oz){
        for (int ox = -1; ox <= 1 && ok; ++ox){
          int ny = WORLD_H - 3;
          while (ny > SEA - 1 && VOX(cx + ox, ny, cz + oz) == BLOCK_AIR) ny -= 1;
          if (ny < y - 2 || ny > y + 1) ok = 0;
          if (!(g_blocks[VOX(cx + ox, ny, cz + oz)].flags & BF_SOLID)) ok = 0;
        }
      }
      if (!ok) continue;
      /* Check forward sightline toward the island landmark so no step or wall blocks the view. */
      int yaw = fx_atan2(look_tz - cz, look_tx - cx);
      int clear = 1;
      for (int step = 1; step <= 14 && clear; ++step){
        int fx = fx_clamp(cx + ((fx_cos(yaw) * step) >> FIX_SHIFT), 2, WORLD_W - 3);
        int fz = fx_clamp(cz + ((fx_sin(yaw) * step) >> FIX_SHIFT), 2, WORLD_W - 3);
        int b0 = VOX(fx, y + 1, fz);
        int b1 = VOX(fx, y + 2, fz);
        int b2 = VOX(fx, y + 3, fz);
        int ok0 = step > 5 || b0 == BLOCK_AIR || b0 == BLOCK_LEAVES || b0 == BLOCK_PINE || b0 == BLOCK_BLOSSOM || b0 == BLOCK_LOG;
        int ok1 = b1 == BLOCK_AIR || b1 == BLOCK_LEAVES || b1 == BLOCK_PINE || b1 == BLOCK_BLOSSOM || b1 == BLOCK_LOG;
        int ok2 = b2 == BLOCK_AIR || b2 == BLOCK_LEAVES || b2 == BLOCK_PINE || b2 == BLOCK_BLOSSOM || b2 == BLOCK_LOG;
        if (!ok0 || !ok1 || !ok2) clear = 0;
      }
      if (!clear) continue;
      int d_look = fx_hypot(cx - look_tx, cz - look_tz);
      int score = 300 - fx_abs(y - (SEA + 5)) * 5 - fx_abs(d_look - 50) * 2;
      if (ground == BLOCK_MEADOW) score += 35;
      else if (ground == BLOCK_SAND) score += 20;
      /* On arch islands, favor a flank view angled across the sea arch opening. */
      if (plan.kind == 3){
        int adx = cx - plan.cx;
        int adz = cz - plan.cz;
        int av = fx_abs((-adx * plan.sin_r + adz * plan.cos_r) >> FIX_SHIFT);
        score += av * 2;
      }
      if (score > best_score){
        best_score = score;
        best_x = cx;
        best_y = y + 1;
        best_z = cz;
      }
    }
  }

  /* Guaranteed fallback: scan for any dry, open-sky shore block with clear front view. */
  if (best_x < 0){
    for (int z = 28; z < WORLD_W - 28; z += 4){
      for (int x = 28; x < WORLD_W - 28; x += 4){
        if (fx_hypot(x - plan.ruin_x[0], z - plan.ruin_z[0]) < 12) continue;
        if (fx_hypot(x - plan.ruin_x[1], z - plan.ruin_z[1]) < 12) continue;
        int y = WORLD_H - 3;
        while (y > SEA && VOX(x, y, z) == BLOCK_AIR) y -= 1;
        int g = VOX(x, y, z);
        if (g != BLOCK_GRASS && g != BLOCK_MEADOW && g != BLOCK_SAND) continue;
        if (y < SEA + 2 || y > SEA + 24) continue;
        int fyaw = fx_atan2(look_tz - z, look_tx - x);
        int clear = 1;
        for (int step = 1; step <= 6 && clear; ++step){
          int fx = fx_clamp(x + ((fx_cos(fyaw) * step) >> FIX_SHIFT), 2, WORLD_W - 3);
          int fz = fx_clamp(z + ((fx_sin(fyaw) * step) >> FIX_SHIFT), 2, WORLD_W - 3);
          if (VOX(fx, y + 1, fz) != BLOCK_AIR || VOX(fx, y + 2, fz) != BLOCK_AIR) clear = 0;
        }
        int d = fx_hypot(x - look_tx, z - look_tz);
        int score = (clear ? 300 : 100) - fx_abs(d - 48) - fx_abs(y - (SEA + 6)) * 4;
        if (score > best_score){
          best_score = score;
          best_x = x;
          best_y = y + 1;
          best_z = z;
        }
      }
    }
  }
  if (best_x < 0){
    best_x = plan.cx;
    best_z = plan.cz;
    best_y = WORLD_H - 4;
    while (best_y > SEA + 2 && VOX(best_x, best_y - 1, best_z) == BLOCK_AIR) best_y -= 1;
  }

  /* Clear a clean viewing corridor of stray tree foliage in front of the start. */
  int yaw = fx_atan2(look_tz - best_z, look_tx - best_x);
  for (int step = 0; step <= 10; ++step){
    int fx = fx_clamp(best_x + ((fx_cos(yaw) * step) >> FIX_SHIFT), 2, WORLD_W - 3);
    int fz = fx_clamp(best_z + ((fx_sin(yaw) * step) >> FIX_SHIFT), 2, WORLD_W - 3);
    int rad = step <= 4 ? 2 : 1;
    for (int oz = -rad; oz <= rad; ++oz){
      for (int ox = -rad; ox <= rad; ++ox){
        for (int oy = 0; oy < 6; ++oy){
          int b = VOX(fx + ox, best_y + oy, fz + oz);
          if (b == BLOCK_LEAVES || b == BLOCK_PINE || b == BLOCK_BLOSSOM || b == BLOCK_LOG){
            VOX(fx + ox, best_y + oy, fz + oz) = BLOCK_AIR;
          }
        }
      }
    }
  }

  plan.start_x = best_x;
  plan.start_y = best_y;
  plan.start_z = best_z;
  plan.start_yaw = yaw;

  /* Emit MARK_START and one welcoming burning MARK_LAMP beside it. */
  g_mark_count = 0;
  struct Mark* m = &g_marks[g_mark_count++];
  m->kind = MARK_START;
  m->flags = 0;
  m->name = 0;
  m->yaw = (short)yaw;
  m->x = (best_x << FIX_SHIFT) + FIX_HALF;
  m->y = best_y << FIX_SHIFT;
  m->z = (best_z << FIX_SHIFT) + FIX_HALF;
  for (int i = 0; i < 6; ++i) m->p[i] = 0;

  /* Place Lamp 1 two blocks to the right of the starting overlook. */
  int side = (yaw + 1024) & ANGLE_MASK;
  int lx = fx_clamp(best_x + ((fx_cos(side) * 2) >> FIX_SHIFT), 4, WORLD_W - 5);
  int lz = fx_clamp(best_z + ((fx_sin(side) * 2) >> FIX_SHIFT), 4, WORLD_W - 5);
  int ly = WORLD_H - 3;
  while (ly > SEA && VOX(lx, ly, lz) == BLOCK_AIR) ly -= 1;
  if (ly <= SEA) ly = best_y - 1;
  m = &g_marks[g_mark_count++];
  m->kind = MARK_LAMP;
  m->flags = 0;
  m->name = 0;
  m->yaw = (short)yaw;
  m->x = (lx << FIX_SHIFT) + FIX_HALF;
  m->y = (ly + 1) << FIX_SHIFT;
  m->z = (lz << FIX_SHIFT) + FIX_HALF;
  m->p[0] = 1;
  for (int i = 1; i < 6; ++i) m->p[i] = 0;

  /* Moor a small starter airship (13 planks, 3 floats, stern fan, bow helm, bow
   * lantern) right beside the starting overlook, tethered by one rope to a post.
   * Pure 32-bit integer placement after all terrain and start/lamp selection so
   * existing islands stay otherwise identical for the same seed. */
  int ship_x = -1;
  int ship_z = -1;
  int ship_score = -999999;
  static short offsets[10] = {-460, 460, -680, 680, -960, 960, -300, 300, -1300, 1300};
  for (int oi = 0; oi < 10; ++oi){
    int ang = (yaw + offsets[oi]) & ANGLE_MASK;
    for (int dist = 7; dist <= 10; dist += 3){
      int cx = fx_clamp(best_x + ((fx_cos(ang) * dist) >> FIX_SHIFT), 12, WORLD_W - 14);
      int cz = fx_clamp(best_z + ((fx_sin(ang) * dist) >> FIX_SHIFT), 12, WORLD_W - 14);
      /* Keep clear of the starting block and Lamp 1. */
      if (fx_abs(cx - best_x) <= 4 && fx_abs(cz - best_z) <= 3) continue;
      if (fx_abs(cx - lx) <= 4 && fx_abs(cz - lz) <= 3) continue;
      int hi = SEA;
      int lo = WORLD_H;
      for (int oz = -2; oz <= 2; ++oz){
        for (int ox = -3; ox <= 3; ++ox){
          int gy = WORLD_H - 4;
          while (gy > SEA){
            int b = VOX(cx + ox, gy, cz + oz);
            if (b != BLOCK_AIR && b != BLOCK_LEAVES && b != BLOCK_PINE && b != BLOCK_BLOSSOM && b != BLOCK_LOG) break;
            gy -= 1;
          }
          if (gy > hi) hi = gy;
          if (gy < lo) lo = gy;
        }
      }
      if (hi - lo > 6 || hi >= WORLD_H - 10) continue;
      /* Check direct sightline from starting eyes to the ship deck so it is visible on arrival. */
      int sy = fx_max(hi, SEA + 1);
      int seen = 1;
      for (int s = 1; s < dist && seen; ++s){
        int tx = best_x + (cx - best_x) * s / dist;
        int tz = best_z + (cz - best_z) * s / dist;
        int ty = (best_y + 1) + ((sy + 2) - (best_y + 1)) * s / dist;
        int b = VOX(tx, ty, tz);
        if (b != BLOCK_AIR && b != BLOCK_LEAVES && b != BLOCK_PINE && b != BLOCK_BLOSSOM && b != BLOCK_LOG) seen = 0;
      }
      int sc = (seen ? 400 : 0) - fx_abs(sy - (best_y - 1)) * 18 - (hi - lo) * 12 - oi * 8;
      if (sc > ship_score){
        ship_score = sc;
        ship_x = cx;
        ship_z = cz;
      }
    }
  }
  if (ship_x < 0){
    int ang = (yaw - 512) & ANGLE_MASK;
    ship_x = fx_clamp(best_x + ((fx_cos(ang) * 8) >> FIX_SHIFT), 12, WORLD_W - 14);
    ship_z = fx_clamp(best_z + ((fx_sin(ang) * 8) >> FIX_SHIFT), 12, WORLD_W - 14);
  }

  /* Orient the bow & mooring post away from the starting overlook so the post
   * never stands between the player and the airship. Set keel y0 at the ship's
   * own 5x3 ground level (carving air through y0) so the deck sits at easy
   * boarding height y0 + 1. */
  plan.ship_x = ship_x;
  plan.ship_z = ship_z;
  int bow_e = (best_x <= ship_x);
  int x0 = ship_x - 2;
  int z0 = ship_z - 1;
  int ship_g = SEA + 1;
  for (int dz = 0; dz < 3; ++dz){
    for (int dx = 0; dx < 5; ++dx){
      int gy = WORLD_H - 4;
      while (gy > SEA){
        int b = VOX(x0 + dx, gy, z0 + dz);
        if (b != BLOCK_AIR && b != BLOCK_LEAVES && b != BLOCK_PINE && b != BLOCK_BLOSSOM && b != BLOCK_LOG) break;
        gy -= 1;
      }
      if (gy > ship_g) ship_g = gy;
    }
  }
  int y0 = fx_min(ship_g, WORLD_H - 8);
  for (int oz = -1; oz <= 3; ++oz){
    for (int ox = -2; ox <= 6; ++ox){
      for (int oy = 0; oy < 6; ++oy){
        int y = y0 + oy;
        if (y < WORLD_H - 2) VOX(x0 + ox, y, z0 + oz) = BLOCK_AIR;
      }
    }
  }

  /* Keel (y0): 3 floats along the centerline + 2 flank planks. */
  VOX(x0 + 1, y0, z0 + 1) = BLOCK_FLOAT;
  VOX(x0 + 2, y0, z0 + 1) = BLOCK_FLOAT;
  VOX(x0 + 3, y0, z0 + 1) = BLOCK_FLOAT;
  VOX(x0 + 2, y0, z0) = BLOCK_PLANKS;
  VOX(x0 + 2, y0, z0 + 2) = BLOCK_PLANKS;

  /* Deck (y0 + 1): 11 planks (3x3 main deck + tapered bow & stern = 13 planks total). */
  for (int dz = 0; dz < 3; ++dz){
    for (int dx = 1; dx <= 3; ++dx) VOX(x0 + dx, y0 + 1, z0 + dz) = BLOCK_PLANKS;
  }
  VOX(x0, y0 + 1, z0 + 1) = BLOCK_PLANKS;
  VOX(x0 + 4, y0 + 1, z0 + 1) = BLOCK_PLANKS;

  /* Fixtures (y0 + 2): stern fan, bow helm, glowing bow lantern. */
  VOX(x0 + (bow_e ? 0 : 4), y0 + 2, z0 + 1) = BLOCK_FAN;
  VOX(x0 + (bow_e ? 3 : 1), y0 + 2, z0 + 1) = BLOCK_HELM;
  VOX(x0 + (bow_e ? 4 : 0), y0 + 2, z0 + 1) = BLOCK_LANTERN;

  /* Tidy grounded mooring post on the bow end with one horizontal rope block,
   * plus a two-step plank boarding stair on the side facing the overlook. */
  int px = x0 + (bow_e ? 6 : -2);
  int rx = x0 + (bow_e ? 5 : -1);
  int pz = z0 + 1;
  int py = y0;
  while (py > SEA && VOX(px, py - 1, pz) == BLOCK_AIR) py -= 1;
  for (int y = py; y <= y0 + 1; ++y) VOX(px, y, pz) = BLOCK_BEAM;
  VOX(rx, y0 + 1, pz) = BLOCK_ROPEWORK;
  int sdir = best_z <= ship_z ? -1 : 1;
  for (int stp = 0; stp < 2; ++stp){
    int sz = (sdir < 0 ? z0 - 1 : z0 + 3) + sdir * stp;
    int top = y0 - stp;
    int sy_g = top;
    while (sy_g > SEA && VOX(ship_x, sy_g - 1, sz) == BLOCK_AIR) sy_g -= 1;
    for (int y = sy_g; y <= top; ++y) VOX(ship_x, y, sz) = BLOCK_PLANKS;
  }

  /* Emit MARK_BODY (BODY_SHIP) for the 5x3x3 skiff so taking the helm works immediately. */
  if (g_mark_count < MARKS_MAX){
    m = &g_marks[g_mark_count++];
    m->kind = MARK_BODY;
    m->flags = 0;
    m->name = 0;
    m->yaw = 0;
    m->x = (x0 << FIX_SHIFT) + (5 << FIX_SHIFT) / 2;
    m->y = (y0 << FIX_SHIFT) + (3 << FIX_SHIFT) / 2;
    m->z = (z0 << FIX_SHIFT) + (3 << FIX_SHIFT) / 2;
    m->p[0] = 5;
    m->p[1] = 3;
    m->p[2] = 3;
    m->p[3] = BODY_SHIP;
    m->p[4] = 0;
    m->p[5] = 0;
  }
}

/* The highest block at a place that is not of a tree. */
static int ground_at(int x, int z){
  int y = WORLD_H - 4;
  while (y > 2){
    int b = VOX(x, y, z);
    if (b != BLOCK_AIR && b != BLOCK_WATER && b != BLOCK_LEAVES && b != BLOCK_PINE && b != BLOCK_BLOSSOM && b != BLOCK_LOG) break;
    y -= 1;
  }
  return y;
}

/* A second hull, still on its stocks, not far from the start: all a ship needs is there, but
 * two posts hold it. Its helm says so when it is asked (body_ask), and whoever cuts the
 * posts has made a ship and knows how. It counts as built by somebody, not as grown. */
#define STOCKS_HIGH 3                /* blocks between the ground and the keel */
void land_stocks(void){
  static short turns[12] = {520, -520, 760, -760, 1000, -1000, 1300, -1300, 1600, -1600, 2048, 300};
  int best = -9999;
  int at_x = 0;
  int at_z = 0;
  int keel = 0;
  for (int i = 0; i < 12; ++i){
    int a = (plan.start_yaw + turns[i]) & ANGLE_MASK;
    for (int dist = 11; dist <= 25; dist += 2){
      int cx = plan.start_x + ((fx_cos(a) * dist) >> FIX_SHIFT);
      int cz = plan.start_z + ((fx_sin(a) * dist) >> FIX_SHIFT);
      if (cx < 12 || cz < 12 || cx > WORLD_W - 13 || cz > WORLD_W - 13) continue;
      if (fx_abs(cx - plan.ship_x) + fx_abs(cz - plan.ship_z) < 10) continue;
      int hi = 0;
      int lo = WORLD_H;
      for (int z = cz - 2; z <= cz + 2; ++z) for (int x = cx - 3; x <= cx + 3; ++x){
        int y = ground_at(x, z);
        hi = fx_max(hi, y);
        lo = fx_min(lo, y);
      }
      if (hi < SEA - 2 || hi - lo > 5 || hi > WORLD_H - 16) continue;
      /* Nothing hangs over it, and no tree stands in it. */
      int from = fx_max(hi, SEA) + 1;
      int clear = 1;
      for (int z = cz - 2; z <= cz + 2 && clear; ++z) for (int x = cx - 3; x <= cx + 3 && clear; ++x) for (int y = from; y < from + STOCKS_HIGH + 8 && clear; ++y) clear = VOX(x, y, z) == BLOCK_AIR;
      if (!clear) continue;
      int s = 300 - dist * 6 - (hi - lo) * 14 - fx_abs(hi + 1 - plan.start_y) * 9 - i * 4;
      if (s > best){
        best = s;
        at_x = cx - 2;
        at_z = cz - 1;
        keel = from + STOCKS_HIGH;
      }
    }
  }
  if (best == -9999) return;
  for (int k = 1; k <= 3; k += 2) for (int y = ground_at(at_x + k, at_z + 1) + 1; y < keel; ++y) edit_place(at_x + k, y, at_z + 1, BLOCK_BEAM);
  for (int x = 0; x < 5; ++x){
    if (x > 0 && x < 4) edit_place(at_x + x, keel, at_z + 1, BLOCK_FLOAT);
    for (int z = 0; z < 3; ++z) if ((x > 0 && x < 4) || z == 1) edit_place(at_x + x, keel + 1, at_z + z, BLOCK_PLANKS);
  }
  edit_place(at_x, keel + 2, at_z + 1, BLOCK_FAN);
  edit_place(at_x + 3, keel + 2, at_z + 1, BLOCK_HELM);
}

void land_make(int seed){
  if (seed < 0) seed = -seed;
  seed = seed % LAND_BLOCKS;
  heights_ready = 0;
  build_plan(seed);
  crew_job(JOB_LAND, seed, WORLD_W / 8);
  crew_job(JOB_LAND, seed + LAND_BLOCKS, WORLD_W / 8);
  heights_ready = 1;
  place_start_and_spring();
  heights_ready = 0;
}

int land_character(void){ return plan.kind; }
