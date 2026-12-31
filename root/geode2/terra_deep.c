/* What grows, hangs and stands in the Hollow (terra_in.h).
 *
 * There is no light here but what these things give, so each land has something large that
 * shines and is seen from the next one: crowns of leaves on the floor and upside down under the
 * roof, falls of lava, bells with light in them, windows. As few lamps as will do, and strong
 * ones: leaves, vines, crystals and lava shine in cubes of eight (glow.c).
 *
 * As on the Surface, things stand in nets of cells, and every tile draws its share of all that
 * reaches into it, in the same order. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define KIND(biome) ((biome) - BIOME_GLOW_FOREST)

void deep_begin(void){ }

/* A place so far from another in a direction, rounded. */
static int out_x(int X, int angle, int far){ return X + ((fx_cos(angle) >> 8) * far + 128 >> 8); }
static int out_z(int Z, int angle, int far){ return Z + ((fx_sin(angle) >> 8) * far + 128 >> 8); }

static int roof_at(int X, int Z){ return quad_at(X >> 3, Z >> 3)->roof[(X & 7) + (Z & 7) * 8]; }

/* Is there dry level ground, and so much air over it? */
static int stands(int X, int Z, int slope, int room){
  struct Quad* q = quad_at(X >> 3, Z >> 3);
  int at = (X & 7) + (Z & 7) * 8;
  int h = q->high[at];
  if (h <= sea_top || q->what[at] == ON_BARE || q->what[at] == ON_WALL || q->roof[at] < h + room) return 0;
  return fx_abs(map_height(X + 1, Z) - h) <= slope && fx_abs(map_height(X - 1, Z) - h) <= slope &&
         fx_abs(map_height(X, Z + 1) - h) <= slope && fx_abs(map_height(X, Z - 1) - h) <= slope;
}

/* ---- the glow forest ---- */

/* The leaves of a place: groves of blue light and of rose, and here and there one among the
 * others. */
static int leaf_at(int X, int Z, unsigned dice){
  int n = NOISE_A(X, Z, WAVE(90), 249) + (int)(dice & 63) - 32;
  return n > 34 ? BLOCK_ROSE_LEAVES : BLOCK_GLOW_LEAVES;
}

/* Strings of leaves that hang from the rim of a crown. */
static void strings(int X, int y, int Z, int r, int count, int most, int leaf){
  int turn = roll(4096);
  for (int i = 0; i < count; ++i){
    int a = turn + i * 4096 / count + roll(400);
    int len = 1 + roll(most);
    draw_run(out_x(X, a, r), out_z(Z, a, r), y - len, y + 1, leaf);
  }
}

/* A tree like an umbrella that the wind has turned: a tall stem, arms that climb outwards, and
 * a flat crown on each. */
void tree_glow(int X, int y, int Z, int size, int leaf){
  int high = size == 0 ? 4 + roll(4) : size == 1 ? 9 + roll(7) : 20 + roll(12);
  int wide = size == 0 ? 1 : size == 1 ? 1 + (high > 12) : 3;
  int mid = wide / 2;
  int turn = roll(4096);
  if (size) for (int i = 0; i < 4 + size * 2; ++i){
    /* Roots stand like walls around the stem. */
    int a = turn + i * 4096 / (4 + size * 2) + roll(300);
    int len = size == 1 ? 1 + roll(2) : 3 + roll(4);
    for (int k = 1; k <= len; ++k){
      int rx = out_x(X + mid, a, k + mid);
      int rz = out_z(Z + mid, a, k + mid);
      if (!draws_near(rx, rz, 0)) continue;
      int g = ground_at(rx, rz);
      if (fx_abs(g - y) < 4) draw_run(rx, rz, g - 1, g + (len - k) * (len - k) / 3 + 1, BLOCK_GLOW_LOG);
    }
  }
  draw_trunk(X, y, Z, high, wide, BLOCK_GLOW_LOG);
  int arms = size == 0 ? 0 : size == 1 ? 2 + roll(2) : 5 + roll(3);
  for (int i = 0; i < arms; ++i){
    int a = turn + i * 4096 / arms + roll(500);
    int far = size == 1 ? 3 + roll(2) : 6 + roll(4);
    int from = high - 1 - roll(size == 1 ? 4 : 11);
    int to = from + 2 + roll(size == 1 ? 3 : 5);
    int r = size == 1 ? 2 + roll(2) : 3 + roll(2);
    int lx = out_x(X + mid, a, far);
    int lz = out_z(Z + mid, a, far);
    draw_limb(X + mid, y + from, Z + mid, lx, y + to, lz, BLOCK_GLOW_LOG);
    draw_clump(lx, y + to + 1, lz, r, 1, 0, leaf);
    strings(lx, y + to, lz, r, size == 1 ? 1 : 2, size == 1 ? 3 : 9, leaf);
  }
  int r = size == 0 ? 2 : size == 1 ? 3 + roll(2) : 6;
  draw_clump(X + mid, y + high, Z + mid, r, size == 2 ? 3 : 1 + (r > 3), size == 2 ? 1 : 0, leaf);
  strings(X + mid, y + high - 1, Z + mid, r, 3 + size, 2 + size * 4, leaf);
}

/* A tree that grows down out of the roof. */
static void tree_hanging(int X, int roof, int Z, int size, int leaf){
  int down = size == 0 ? 5 + roll(6) : 12 + roll(16);
  int wide = size ? 2 : 1;
  int turn = roll(4096);
  for (int i = 0; i < wide * wide; ++i) draw_run(X + (i & 1), Z + (i >> 1), roof - down, roof + 6, BLOCK_GLOW_LOG);
  int arms = 3 + size * 2;
  for (int i = 0; i < arms; ++i){
    int a = turn + i * 4096 / arms + roll(500);
    int far = 2 + size * 2 + roll(3);
    int from = down - roll(size ? 9 : 3);
    int to = from + 1 + roll(3);
    int r = 2 + (size ? roll(2) : 0);
    int lx = out_x(X, a, far);
    int lz = out_z(Z, a, far);
    draw_limb(X, roof - from, Z, lx, roof - to, lz, BLOCK_GLOW_LOG);
    draw_clump(lx, roof - to - 1, lz, r, 0, 1, leaf);
    strings(lx, roof - to - 1, lz, r - 1, 1, size ? 9 : 4, leaf);
  }
  draw_clump(X, roof - down - 1, Z, 3 + size, 1, 2, leaf);
  strings(X, roof - down - 2, Z, 2 + size, 3 + size, size ? 12 : 5, leaf);
}

/* ---- the ember coast ---- */

/* Lava comes out of the roof and falls into the sea, or into a bowl that it has made. */
static void lava_fall(int X, int y, int Z){
  int roof = roof_at(X, Z);
  int wide = 1 + roll(2);
  int below = y <= sea_top ? sea_top : y;
  for (int z = -3; z <= 3; ++z) for (int x = -3; x <= 3; ++x){
    if (!draws_near(X + x, Z + z, 0)) continue;
    int d = x * x + z * z;
    int in = x >= 0 && z >= 0 && x <= wide && z < wide;
    /* A lip of slag around where it comes out. */
    if (d < 11) for (int k = 0; k < 3 - d / 5; ++k) draw_leaf(X + x, roof_at(X + x, Z + z) - 1 - k, Z + z, BLOCK_SLAG);
    if (y > sea_top && d < 13){
      int g = ground_at(X + x, Z + z);
      if (fx_abs(g - y) < 3){
        draw_set(X + x, g - 1, Z + z, d < 7 ? BLOCK_LAVA : BLOCK_EMBERCRUST);
        if (d < 7) draw_set(X + x, g - 2, Z + z, BLOCK_BASALT);
      }
    }
    if (in) for (int k = below - 1; k < roof; ++k) draw_set(X + x, k, Z + z, BLOCK_LAVA);
  }
}

/* Six-sided columns of basalt close together, higher towards the middle. */
static void organ(int X, int y, int Z){
  int high = 6 + roll(16);
  int r = 3 + roll(3);
  for (int z = -r; z <= r; ++z) for (int x = -r; x <= r; ++x){
    int d = x * x + z * z;
    if (d > r * r + 1 || !draws_near(X + x, Z + z, 0)) continue;
    int k = high - d * high / (r * r + 6) + (int)(place_dice((X + x) >> 1, (Z + z) >> 1, 84) & 3);
    int g = ground_at(X + x, Z + z);
    draw_run(X + x, Z + z, fx_min(g, y) - 1, y + k, BLOCK_BASALT);
    for (int u = g; u < sea_top; ++u) draw_set(X + x, u, Z + z, BLOCK_BASALT);
  }
}

/* An arch of black glass that begins and ends in the sea or on its shore. */
static void lava_arch(int X, int Z){
  int a = roll(4096);
  int half = 12 + roll(12);
  int high = 9 + roll(10);
  int before = 0;
  for (int i = 0; i <= half * 2; ++i){
    int t = i - half;
    int up = high - high * t / half * t / half;
    int cx = out_x(X, a, t);
    int cz = out_z(Z, a, t);
    if (draws_near(cx, cz, 3)) for (int z = -2; z <= 2; ++z) for (int x = -2; x <= 2; ++x){
      if (x * x + z * z > 5) continue;
      int y = sea_top + up;
      int low = i == 0 || i == half * 2 ? y - 8 : fx_min(before, up) + sea_top - 2;
      for (int k = low; k <= y; ++k) draw_leaf(cx + x, k, cz + z, BLOCK_BASALT);
      if (fx_abs(t) > half - 3) for (int k = ground_at(cx + x, cz + z); k < y; ++k) draw_set(cx + x, k, cz + z, BLOCK_BASALT);
    }
    before = up;
  }
}

/* ---- the bell canyon ---- */

/* A bell on a chain, with a light in it; some have come down. */
static void bell(int X, int Z, int floor){
  int roof = roof_at(X, Z);
  int r = 2 + roll(3);
  int fallen = roll(6) == 0;
  int y = fallen ? floor + r * 2 : roof - 8 - roll(fx_max(roof - floor - r * 2 - 22, 1));       /* its crown */
  if (y - r * 2 < floor + (fallen ? 0 : 7)) return;
  if (!fallen) draw_run(X, Z, y, roof + 2, BLOCK_IRON);
  bell_body(X, y, Z, r);
}

void bell_body(int X, int y, int Z, int r){
  for (int k = 0; k <= r * 2; ++k){
    /* Narrow at the shoulder, wide at the lip. */
    int at = k < 2 ? r - 1 + k * (r > 2) / 2 : k > r * 2 - 2 ? r + 1 : r;
    for (int z = -at; z <= at; ++z) for (int x = -at; x <= at; ++x){
      int d = x * x + z * z;
      if (d > at * at + at / 2 || k && d < (at - 1) * (at - 1) + (at - 1) / 2) continue;
      draw_leaf(X + x, y - k, Z + z, k == r * 2 ? BLOCK_VERDIGRIS : BLOCK_BRASS);
    }
  }
  draw_run(X, Z, y - r * 2 + 1, y, BLOCK_IRON);
  draw_clump(X, y - r * 2, Z, 1, 0, 1, BLOCK_LAMP_VIOLET);
}

/* Rods of stone of different length in a row under the roof, each with a crystal at its end. */
static void chimes(int X, int Z){
  int a = roll(4096);
  int count = 5 + roll(5);
  int long_one = 14 + roll(26);
  for (int i = 0; i < count; ++i){
    int cx = out_x(X, a, i * 2 - count);
    int cz = out_z(Z, a, i * 2 - count);
    int len = long_one * (count + 2 - i) / (count + 2) + roll(3);
    if (!draws_near(cx, cz, 0)) continue;
    int roof = roof_at(cx, cz);
    len = fx_min(len, roof - map_height(cx, cz) - 8);
    if (len < 4) continue;
    draw_run(cx, cz, roof - len, roof, BLOCK_BELLSTONE);
    draw_run(cx, cz, roof - len - 2, roof - len, BLOCK_CRYSTAL_VIOLET);
  }
}

/* ---- the bone plain ---- */

/* A block of bone two thick. */
static void bone(int X, int y, int Z){
  if (!draws_near(X, Z, 1)) return;
  for (int i = 0; i < 8; ++i) draw_leaf(X + (i & 1), y + (i >> 2), Z + (i >> 1 & 1), BLOCK_BONE);
}

#define GIANT_NET 140
#define GIANT_REACH 66
/* Whatever this was, it was longer than a street. It lies on its belly: a spine along the
 * ground, ribs that stand up on both sides and nearly meet, and a skull with light in it. */
static void giant(int X, int Z){
  int a = roll(4096);
  int cos = fx_cos(a) >> 8;
  int sin = fx_sin(a) >> 8;
  int ribs = 8 + roll(4);
  int gap = 7 + roll(2);
  int tall = 20 + roll(12);
  int bend = roll(60) - 30;
  int half = ribs * gap / 2;
  /* The spine, which winds a little, one knob for every four blocks. */
  for (int t = -half - 10; t <= half + 16; ++t){
    int side = (t * t / 60) * bend / 30;
    int cx = X + (cos * t - sin * side >> 8);
    int cz = Z + (sin * t + cos * side >> 8);
    if (!draws_near(cx, cz, 3)) continue;
    int g = map_rough(cx, cz);
    draw_clump(cx, g, cz, (t & 3) < 2 ? 2 : 1, (t & 3) < 2 ? 2 : 1, 1, BLOCK_BONE);
  }
  for (int i = 0; i < ribs; ++i){
    int t = i * gap - half;
    int side = (t * t / 60) * bend / 30;
    int cx = X + (cos * t - sin * side >> 8);
    int cz = Z + (sin * t + cos * side >> 8);
    int size = 256 - fx_abs(t) * 130 / half;
    int up = tall * size >> 8;
    int out = up * 5 / 8;
    int ends[2];
    ends[0] = roll(5) ? 60 : 16 + roll(36);
    ends[1] = roll(5) ? 60 : 16 + roll(36);
    int g = map_rough(cx, cz);
    if (!draws_near(cx, cz, out + 4)) continue;
    for (int s = 0; s < 2; ++s) for (int k = 0; k < ends[s]; ++k){
      /* From the ground outwards, up, and in over the spine again. */
      int b = k * 1840 / 60 - 380;
      int o = 2 + (out * (fx_cos(b) >> 8) >> 8);
      int y = g - 2 + (up * ((fx_sin(b) >> 8) + 92) / 348);
      if (s) o = -o;
      bone(cx - (sin * o >> 8), y, cz + (cos * o >> 8));
    }
  }
  /* Something shines in the hollow of its body. */
  for (int i = 0; i < 4; ++i){
    int t = (i * 2 - 3) * half / 5;
    int side = (t * t / 60) * bend / 30;
    int off = roll(9) - 4;
    int cx = X + (cos * t - sin * (side + off) >> 8);
    int cz = Z + (sin * t + cos * (side + off) >> 8);
    int high = 3 + roll(5);
    int lean = 30 + roll(100);
    if (draws_near(cx, cz, 9)) rock_spike(cx, map_rough(cx, cz), cz, high, 1, lean, BLOCK_CRYSTAL_WHITE, 0);
    else {
      for (int k = 0; k < 7; ++k) roll(2);
    }
  }
  /* The skull. */
  int t = half + 22;
  int side = (t * t / 60) * bend / 30;
  int cx = X + (cos * t - sin * side >> 8);
  int cz = Z + (sin * t + cos * side >> 8);
  int g = map_rough(cx, cz);
  if (!draws_near(cx, cz, 13)) return;
  for (int z = -12; z <= 12; ++z) for (int x = -12; x <= 12; ++x){
    if (!draws_near(cx + x, cz + z, 0)) continue;
    int along = (x * cos + z * sin) >> 8;
    int across = fx_abs((z * cos - x * sin) >> 8);
    /* Broad behind, narrow in front, hollow, with a jaw. */
    int wide = along < 1 ? 7 : 7 - along * 3 / 8;
    if (along < -8 || along > 11 || across > wide) continue;
    int high = 11 - (along > 1 ? (along - 1) * 2 / 3 : 0) - (along < -4 ? (-4 - along) : 0) - across * across / 9;
    for (int y = 0; y < high; ++y){
      int shell = y > high - 3 || across > wide - 2 || along < -6;
      int eye = along > 1 && along < 6 && across > 2 && y > 3 && y < 8;
      int mouth = along > 4 && y > 1 && y < 3 + (along - 4) / 5;
      int inside = along > 8 && y < high - 3;
      if (shell && !eye && !mouth && !inside) draw_leaf(cx + x, g - 1 + y, cz + z, BLOCK_BONE);
      if (along == 2 && across == 3 && y == 5) draw_leaf(cx + x, g - 1 + y, cz + z, BLOCK_LAMP_WHITE);
    }
  }
}

/* A tusk or a rib that stands alone in the dust. */
static void tusk(int X, int y, int Z){
  int a = roll(4096);
  int high = 7 + roll(12);
  for (int k = -2; k <= high; ++k){
    int out = k * k / (high + 4);
    int cx = out_x(X, a, out);
    int cz = out_z(Z, a, out);
    if (k < high * 2 / 3) bone(cx, y + k, cz);
    else draw_leaf(cx, y + k, cz, BLOCK_BONE);
  }
}

/* ---- the frost grotto ---- */

/* Crystals in the ice, one tall and some small ones around it. */
static void frost_light(int X, int y, int Z){
  int type = roll(3) ? BLOCK_CRYSTAL_BLUE : BLOCK_CRYSTAL_WHITE;
  int count = 2 + roll(3);
  int lean = 40 + roll(90);
  int high = 6 + roll(9);
  rock_spike(X, y, Z, high, 1 + roll(2), lean, type, BLOCK_BLUE_ICE);
  for (int i = 0; i < count; ++i){
    int cx = X - 4 + roll(9);
    int cz = Z - 4 + roll(9);
    high = 2 + roll(4);
    lean = 60 + roll(120);
    rock_spike(cx, y, cz, high, 1, lean, type, 0);
  }
}

/* ---- the nets ---- */

#define WIDE 18
#define WIDE_REACH 17
#define NARROW 8
#define NARROW_REACH 9

/* What stands or hangs in a cell of the wide net. */
static void draw_wide(int cx, int cz){
  unsigned d = place_dice(cx, cz, 262);
  int X = cx * WIDE + 3 + (int)((d & 255) * 12 >> 8);
  int Z = cz * WIDE + 3 + (int)((d >> 8 & 255) * 12 >> 8);
  if (!draws_near(X, Z, 26)) return;
  int kind = KIND(terra_biome(X, Z));
  int n = (int)(d >> 16 & 255);
  int y = map_height(X, Z);
  int roof = roof_at(X, Z);
  int near = kind != 1 && draws_near(X, Z, WIDE_REACH);
  if (roof < y + 12) return;
  roll_from(d * 1103515245u + 12345u);
  if (kind == 0 && near){
    int leaf = leaf_at(X, Z, d >> 5);
    if (n < 80){
      if (stands(X, Z, 1, 40) && !site_stands(X, Z, 6)) tree_glow(X, y, Z, 2, leaf);
    } else if (n < 134 && !hollow_pillar(X, Z, 8)) tree_hanging(X, roof, Z, 1, leaf);
  } else if (kind == 1){
    int open = !hollow_pillar(X, Z, 6) && !site_stands(X, Z, 6);
    if (n < 26 && open) lava_fall(X, y, Z);
    else if (n < 70 && draws_near(X, Z, WIDE_REACH) && open) organ(X, y, Z);
    else if (n < 90 && y < sea_top && open) lava_arch(X, Z);
  } else if (kind == 2 && near){
    if (hollow_pillar(X, Z, 8)) return;
    if (n < 84) bell(X, Z, y);
    else if (n < 130) chimes(X, Z);
  } else if (kind == 3 && near){
    if (n < 20 && stands(X, Z, 1, 30) && !site_stands(X, Z, 4)) tusk(X, y, Z);
  } else if (kind == 4 && near){
    if (n < 70 && y > sea_top && !hollow_pillar(X, Z, 4) && !site_stands(X, Z, 5)) frost_light(X, y, Z);
  }
}

static void draw_narrow(int cx, int cz){
  unsigned d = place_dice(cx, cz, 263);
  int X = cx * NARROW + (int)(d & 7);
  int Z = cz * NARROW + (int)(d >> 3 & 7);
  if (!draws_near(X, Z, NARROW_REACH)) return;
  int kind = KIND(terra_biome(X, Z));
  int n = (int)(d >> 6 & 255);
  if (kind != 0 && kind != 1) return;
  int y = map_height(X, Z);
  roll_from(d * 1103515245u + 54321u);
  int grove = NOISE_B(X, Z, WAVE(46), 244);
  if (kind == 0){
    if (n < 46 + grove / 3){
      if (stands(X, Z, 1, 20) && !site_stands(X, Z, 3)) tree_glow(X, y, Z, (d >> 16 & 3) == 0, leaf_at(X, Z, d >> 18));
    } else if (n > 243) tree_hanging(X, roof_at(X, Z), Z, 0, leaf_at(X, Z, d >> 18));
  } else if (n < 14 && stands(X, Z, 1, 12)) tree_dead(X, y, Z, 3 + roll(6), BLOCK_CHARWOOD);
}

/* The giant of a cell, if one lies there. */
int giant_at(int cx, int cz, int* X, int* Z){
  unsigned d = place_dice(cx, cz, 265);
  *X = cx * GIANT_NET + 30 + (int)((d & 255) * 80 >> 8);
  *Z = cz * GIANT_NET + 30 + (int)((d >> 8 & 255) * 80 >> 8);
  return land_of(*X, *Z)->biome == BIOME_BONE_PLAIN && !hollow_pillar(*X, *Z, 40);
}

static void giants(int X0, int Z0){
  for (int cz = floor_div(Z0 - GIANT_REACH, GIANT_NET); cz <= floor_div(Z0 + 30 + GIANT_REACH, GIANT_NET); ++cz) for (int cx = floor_div(X0 - GIANT_REACH, GIANT_NET); cx <= floor_div(X0 + 30 + GIANT_REACH, GIANT_NET); ++cx){
    int X;
    int Z;
    if (!giant_at(cx, cz, &X, &Z) || !draws_near(X, Z, GIANT_REACH)) continue;
    roll_from(place_dice(cx, cz, 265) * 40503u + 7u);
    giant(X, Z);
  }
}

/* ---- star ore, bridges, shelves ---- */

/* Star ore sits in the roof, most of it over lava, and shines, so one sees what one cannot
 * reach. */
#define STAR_NET 21
static void stars(int X0, int Z0){
  for (int cz = floor_div(Z0 - 4, STAR_NET); cz <= floor_div(Z0 + 34, STAR_NET); ++cz) for (int cx = floor_div(X0 - 4, STAR_NET); cx <= floor_div(X0 + 34, STAR_NET); ++cx){
    unsigned d = place_dice(cx, cz, 266);
    int X = cx * STAR_NET + (int)((d & 255) * STAR_NET >> 8);
    int Z = cz * STAR_NET + (int)((d >> 8 & 255) * STAR_NET >> 8);
    if (!draws_near(X, Z, 4)) continue;
    int over = map_height(X, Z) < sea_top;
    if ((int)(d >> 16 & 255) > (over ? 110 : 26)) continue;
    int y = roof_at(X, Z);
    roll_from(d * 69069u + 1u);
    int count = 4 + roll(4);
    for (int i = 0; i < count; ++i){
      draw_ore(X, y, Z, BLOCK_STAR_ORE);
      int step = roll(5);
      if (step < 2) X += step * 2 - 1;
      else if (step < 4) Z += step * 2 - 5;
      else y += 1;
    }
  }
}

/* What the ways between pillars are made of. */
static short bridge_of[6] = {BLOCK_OLDROOT, BLOCK_BASALT, BLOCK_BELLSTONE, BLOCK_CHALK, BLOCK_BLUE_ICE, BLOCK_HOLLOWBRICK};

/* A way from the ledge of a pillar to that of another one. */
static void bridge(struct Pillar* a, struct Pillar* b, unsigned d){
  int dx = b->X - a->X;
  int dz = b->Z - a->Z;
  int len = (int)fx_isqrt((unsigned)(dx * dx + dz * dz));
  int from = a->r + 1;
  int to = len - b->r - 1;
  if (to - from < 18) return;
  int ya = pillar_ledge(a, b->X, b->Z, 1 + (int)(d & 1));
  if (ya < a->y + 14) ya += LEDGE_RISE;
  int best = 0;
  int least = 1000;
  for (int k = 0; k < 5; ++k){
    int y = pillar_ledge(b, a->X, a->Z, k);
    if (fx_abs(y - ya) >= least) continue;
    least = fx_abs(y - ya);
    best = y;
  }
  int kind = KIND(land_of(a->X + dx / 2, a->Z + dz / 2)->biome);
  int type = bridge_of[kind];
  int brick = kind == 5;
  int wide = brick ? 2 : 1;
  int sag = brick ? 0 : 4;
  for (int t = from; t <= to; ++t){
    int X = a->X + dx * t / len;
    int Z = a->Z + dz * t / len;
    if (!draws_near(X, Z, 4)) continue;
    /* As level as the ledges for as far as they reach, and without cutting into them. */
    int part = fx_clamp((t - from - 5) * 256 / (to - from - 10), 0, 256);
    int at_end = part == 0 || part == 256 || hollow_pillar(X, Z, 6);
    int y = ya + ((best - ya) * part >> 8) - (sag * part * (256 - part) >> 14);
    int along = fx_abs(dx) > fx_abs(dz);
    for (int s = -wide; s <= wide; ++s){
      int bx = X + (along ? 0 : s);
      int bz = Z + (along ? s : 0);
      if (!draws_near(bx, bz, 0) || roof_at(bx, bz) < y + 4) continue;
      int low = y - (brick ? 1 + (fx_abs(part - 128) > 90) * 2 : 2);
      if (at_end) draw_run(bx, bz, low, y, type);
      else {
        for (int u = y; u < y + 4; ++u) draw_set(bx, u, bz, BLOCK_AIR);
        for (int u = low; u < y; ++u) draw_set(bx, u, bz, type);
      }
      if (at_end) continue;
      if (brick && fx_abs(s) == wide && t % 3 != 1) draw_set(bx, y, bz, t % 12 == 0 ? BLOCK_OLD_CARVED : BLOCK_HOLLOWBRICK);
      if (brick && s == -wide && t % 24 == 0) draw_set(bx, y + 1, bz, BLOCK_LAMP_BLUE);
    }
    if (kind == 0 && (place_dice(X, Z, 267) & 7) == 0) draw_run(X + (along ? 0 : 1), Z + (along ? 1 : 0), y - 4 - (int)(place_dice(X, Z, 268) & 7), y - 2, BLOCK_GLOW_LEAVES);
  }
}

#define SHELVES 5
static void pillar_things(int X0, int Z0){
  int far = 104;                     /* so far a bridge may begin from here */
  for (int cz = floor_div(Z0 - far, 88); cz <= floor_div(Z0 + 30 + 20, 88); ++cz) for (int cx = floor_div(X0 - far, 88); cx <= floor_div(X0 + 30 + 20, 88); ++cx){
    struct Pillar p = *pillar_at(cx, cz);
    if (!p.there) continue;
    if (p.turn) for (int i = 0; i < 2; ++i){
      struct Pillar o = *pillar_at(cx + (i == 0), cz + (i == 1));
      unsigned d = place_dice(cx, cz, 269 + i);
      if (!o.there || !o.turn || (d >> 8 & 3) == 0) continue;
      bridge(&p, &o, d);
    }
  }
  static struct Pillar near[6];
  int n = pillars_near(X0, Z0, X0 + 29, Z0 + 29, 12, near, 6);
  for (int i = 0; i < n; ++i){
    struct Pillar* p = &near[i];
    int kind = KIND(land_of(p->X, p->Z)->biome);
    roll_from(p->dice * 2891336453u + 3u);
    if (kind == 0 && p->colour < 0) for (int k = 0; k < SHELVES; ++k){
      /* Plates of a fungus grow out of the pillar, one over the other, and shine below; where
       * there is a ledge they are level with it. */
      int a = roll(4096);
      int y = p->y + 12 + k * 11 + roll(6);
      int r = 4 + roll(4);
      int leaf = roll(3) ? BLOCK_GLOW_LEAVES : BLOCK_ROSE_LEAVES;
      int cx = out_x(p->X, a, p->r + 1);
      int cz = out_z(p->Z, a, p->r + 1);
      if (!draws_near(cx, cz, r)) continue;
      if (p->turn) y = pillar_ledge(p, cx, cz, 1 + k) - 1;
      if (y > roof_at(out_x(p->X, a, p->r + 9), out_z(p->Z, a, p->r + 9)) - 12) continue;
      draw_disc(cx, y, cz, r, BLOCK_CAP_BLUE);
      draw_disc(cx, y - 1, cz, r - 2, leaf);
    }
  }
}

/* ---- small things ---- */

static void plants(int X0, int Z0){
  for (int z = 0; z < TILE_CELLS; ++z) for (int x = 0; x < TILE_CELLS; ++x){
    int X = X0 + x;
    int Z = Z0 + z;
    struct Quad* q = quad_at(X >> 3, Z >> 3);
    int at = (X & 7) + (Z & 7) * 8;
    int kind = KIND(q->biome[at]);
    int h = q->high[at];
    if (q->roof[at] <= h) continue;
    unsigned char* col = draw_column(X, Z);
    unsigned d = place_dice(X, Z, 87);
    unsigned patch = place_dice(floor_div(X, 6), floor_div(Z, 6), 88);
    int n = (int)(d & 255);
    int thick = (int)(patch & 15);
    int which = (int)(patch >> 4 & 15);
    if (kind == 0 && n < thick && which < 7 && (d >> 8 & 7) == 0){
      /* Vines of light, some down to the floor. */
      int roof = q->roof[at];
      int len = 6 + (int)(d >> 12 & 31) + which;
      draw_run(X, Z, fx_max(roof - len, h + 3), roof, BLOCK_GLOWVINE);
    }
    if (h < sea_top || col[h] != BLOCK_AIR || !(g_blocks[col[h - 1]].flags & BF_SOLID)) continue;
    int type = 0;
    if (kind == 0) type = n < thick * 3 ? (which < 7 ? BLOCK_TOADSTOOL : which == 9 && n < 12 ? BLOCK_GLOWCAP : 0) : 0;
    else if (kind == 4 && n == 0 && thick > 11) type = BLOCK_DEWSTONE;
    if (type) col[h] = (unsigned char)type;
  }
}

/* The rows of a net that a tile has to look at begin and end with these. */
static int first_row(int from, int net, int reach){ return floor_div(from - reach - net + 1, net); }
static int last_row(int from, int net, int reach){ return floor_div(from + TILE_CELLS + reach, net); }

#define WIDE_PIECES 3
#define NARROW_PIECES 2
void deep_grow(int tx, int tz, int piece){
  int X0 = tx * TILE_CELLS;
  int Z0 = tz * TILE_CELLS;
  draw_on_tile(tx, tz);
  if (piece == 0){
    ore_grow(tx, tz);
    stars(X0, Z0);
    return;
  }
  if (piece == 1){
    pillar_things(X0, Z0);
    return;
  }
  if (piece == 2){
    giants(X0, Z0);
    return;
  }
  piece -= 3;
  if (piece == WIDE_PIECES + NARROW_PIECES){
    city_grow(X0, Z0);
    site_grow(X0, Z0);
    plants(X0, Z0);
    return;
  }
  int wide = piece < WIDE_PIECES;
  int net = wide ? WIDE : NARROW;
  int reach = wide ? 26 : NARROW_REACH;
  int from = first_row(Z0, net, reach);
  int rows = last_row(Z0, net, reach) - from + 1;
  int of = wide ? WIDE_PIECES : NARROW_PIECES;
  int k = wide ? piece : piece - WIDE_PIECES;
  for (int cz = from + rows * k / of; cz < from + rows * (k + 1) / of; ++cz) for (int cx = first_row(X0, net, reach); cx <= last_row(X0, net, reach); ++cx){
    if (wide) draw_wide(cx, cz);
    else draw_narrow(cx, cz);
  }
}
