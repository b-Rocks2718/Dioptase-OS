/* The drifts: fields of rocks that hang in the air over any land, some hundred blocks across
 * and a thousand apart (terra_in.h).
 *
 * A field is a net of cells, most of which have a rock: grass on top, a ragged point below, a
 * tree or two, and on some a pool that runs over its edge and falls until it is mist. Long
 * roots go from rock to rock, and from one of them down to the ground, so that whoever cannot
 * fly gets up there. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define FIELD 1100                   /* blocks from one field to the next */
#define FIELD_ROUND 150              /* from its middle to its rim */
#define CELL_WIDE 44                 /* from one rock to the next */
#define ROCK_MOST 15                 /* the greatest is so wide to each side */

struct Rock {
  int there;
  int X;
  int y;                             /* the first air over it */
  int Z;
  int r;
  int falls;                         /* water runs over its edge, that way (0 .. 3), -1: none */
  unsigned dice;
};

/* The middle of the field in a cell of the net of fields; 0 if there is none. */
static int field_at(int fx, int fz, int* X, int* Z){
  unsigned d = place_dice(fx, fz, 120);
  *X = fx * FIELD + 200 + (int)((d & 255) * 700 >> 8);
  *Z = fz * FIELD + 200 + (int)((d >> 8 & 255) * 700 >> 8);
  return (d >> 16 & 7) < 6;
}

/* The rock of a cell. */
static void rock_at(int cx, int cz, struct Rock* k){
  int FX;
  int FZ;
  unsigned d = place_dice(cx, cz, 121);
  k->there = 0;
  k->dice = d;
  k->X = cx * CELL_WIDE + (cz & 3) * 9 + (int)((d & 255) * 32 >> 8);
  k->Z = cz * CELL_WIDE + (cx & 3) * 9 + (int)((d >> 8 & 255) * 32 >> 8);
  if (!field_at(floor_div(k->X, FIELD), floor_div(k->Z, FIELD), &FX, &FZ)) return;
  int away = fx_near_hypot(k->X - FX, k->Z - FZ);
  if (away > FIELD_ROUND) return;
  k->r = 6 + (int)(d >> 16 & 7) + (away < 60 ? 2 : 0);
  if ((d >> 19 & 15) < 3 && away > 40) return;
  k->y = 88 + (int)(d >> 23 & 15) + (FIELD_ROUND - away) / 16;
  if (k->y > 113) k->y = 113;
  /* Not where a mountain stands in the way. */
  if (map_height(k->X, k->Z) > k->y - k->r - 16) return;
  k->falls = (d >> 27 & 3) == 0 && k->r > 8 ? (int)(d >> 29 & 3) : -1;
  k->there = 1;
}

/* How high the top of a rock is over its middle's, and how far down it goes, at a place. 0: the
 * place is beside it. */
static int rock_shape(struct Rock* k, int X, int Z, int* top, int* low){
  int dx = X - k->X;
  int dz = Z - k->Z;
  int n = NOISE_A(X, Z, WAVE(13), 122);
  int d = dx * dx + dz * dz + (n * k->r >> 5);
  int most = k->r * k->r;
  if (d >= most) return 0;
  int in = 256 - d * 256 / most;     /* 256 in the middle, 0 at the rim */
  *top = (n > 60 && in > 90) - (in < 30);
  *low = 1 + (in * k->r * 5 >> 10) + (in * in >> 8) * (k->r + (NOISE_B(X, Z, WAVE(7), 123) >> 4)) / 420;
  return 1;
}

static void draw_rock(struct Rock* k){
  int top;
  int low;
  if (!draws_near(k->X, k->Z, k->r + 2)) return;
  for (int z = -k->r - 2; z <= k->r + 2; ++z) for (int x = -k->r - 2; x <= k->r + 2; ++x){
    int X = k->X + x;
    int Z = k->Z + z;
    if (!draws_near(X, Z, 0) || !rock_shape(k, X, Z, &top, &low)) continue;
    int y = k->y + top;
    unsigned d = place_dice(X, Z, 124);
    draw_run(X, Z, k->y - low, y - 1, BLOCK_CLOUDSTONE);
    draw_run(X, Z, y - 1, y, BLOCK_WINDGRASS);
    if ((d & 31) == 0) draw_run(X, Z, y, y + 1, BLOCK_FLOWERS);
    else if ((d & 15) == 1) draw_run(X, Z, y, y + 1, BLOCK_TUFT);
    /* Vines hang from the rim. */
    if (low < 4 && (d >> 8 & 7) == 0) draw_run(X, Z, k->y - low - 2 - (int)(d >> 11 & 7), k->y - low, BLOCK_VINE);
  }
}

static int fall_x[4] = {1, -1, 0, 0};
static int fall_z[4] = {0, 0, 1, -1};

static void draw_rock_top(struct Rock* k){
  roll_from(k->dice * 1103515245u + 777u);
  if (k->falls >= 0){
    /* A channel from the middle to the rim, and there the water goes over. */
    int gx = fall_x[k->falls];
    int gz = fall_z[k->falls];
    int top;
    int low;
    int out = 0;
    while (out < k->r + 3 && rock_shape(k, k->X + gx * out, k->Z + gz * out, &top, &low)) out += 1;
    for (int i = 0; i < out; ++i) for (int side = -2; side <= 2; ++side){
      int X = k->X + gx * i + gz * side;
      int Z = k->Z + gz * i + gx * side;
      if (!draws_near(X, Z, 0)) continue;
      int water = side >= -1 && side <= 1 && (i < 4 || side == 0);
      if (!water && i < out - 1 && fx_abs(side) > 1 + (i < 4)) continue;
      if (fx_abs(side) == 2 && i >= 5) continue;
      draw_set(X, k->y - 2, Z, BLOCK_CLOUDSTONE);
      draw_set(X, k->y - 1, Z, water ? BLOCK_WATER : BLOCK_WINDGRASS);
      for (int u = 0; u < 3; ++u) draw_set(X, k->y + u, Z, BLOCK_AIR);
    }
    int X = k->X + gx * out;
    int Z = k->Z + gz * out;
    int end = fx_max(k->y - 34, ground_at(X, Z) + 14);
    draw_run(X, Z, end, k->y, BLOCK_FALL);
    draw_clump(X, end, Z, 3, 2, 1, BLOCK_CLOUD);
    X += 2 - roll(5);
    Z += 2 - roll(5);
    draw_clump(X, end - 1, Z, 4, 1, 1, BLOCK_CLOUD);
  }
  draw_level(k->y);
  int trees = 1 + (k->r > 9);
  for (int i = 0; i < trees; ++i){
    int X = k->X + (i ? -1 : 1) * (k->r / 3) - 1 + roll(3);
    int Z = k->Z + (i ? 1 : -1) * (k->r / 3) - 1 + roll(3);
    if (roll(5) == 0) rock_spike(X, k->y + 1, Z, 4 + roll(5), 1, 40, BLOCK_CRYSTAL_WHITE, 0);
    else tree_pale(X, k->y, Z, k->r > 10 && i == 0 ? 2 : 1);
  }
  draw_level(-1);
}

/* A root from one rock to another, or to the ground: it sags in the middle. */
static void draw_root(int X, int y, int Z, int to_X, int to_y, int to_Z, int sag){
  int n = fx_max(fx_max(fx_abs(to_X - X), fx_abs(to_Z - Z)), 1);
  int before = y;
  for (int i = 0; i <= n; ++i){
    int ax = X + (to_X - X) * i / n;
    int az = Z + (to_Z - Z) * i / n;
    int ay = y + (to_y - y) * i / n - sag * i * (n - i) * 4 / (n * n);
    if (draws_near(ax, az, 1)){
      int a = fx_min(before, ay) - 1;
      int b = fx_max(before, ay);
      for (int k = a; k < b; ++k){
        draw_leaf(ax, k, az, BLOCK_OLDROOT);
        draw_leaf(ax + 1, k, az, BLOCK_OLDROOT);
        draw_leaf(ax, k, az + 1, BLOCK_OLDROOT);
      }
    }
    before = ay;
  }
}

/* Everything of the drifts that reaches into the tile at X0, Z0. */
void drift_grow(int X0, int Z0){
  int FX;
  int FZ;
  /* Most tiles have no field near them, and most of the rest is quickly said as well. */
  int near = 0;
  for (int i = 0; i < 4 && !near; ++i){
    int fx = floor_div(X0 + (i & 1 ? 100 : -70), FIELD);
    int fz = floor_div(Z0 + (i & 2 ? 100 : -70), FIELD);
    if (field_at(fx, fz, &FX, &FZ) && fx_near_hypot(X0 + 15 - FX, Z0 + 15 - FZ) < FIELD_ROUND + 100) near = 1;
  }
  if (!near) return;
  int cx0 = floor_div(X0 - 90, CELL_WIDE);
  int cz0 = floor_div(Z0 - 90, CELL_WIDE);
  int cx1 = floor_div(X0 + TILE_CELLS + 28, CELL_WIDE);
  int cz1 = floor_div(Z0 + TILE_CELLS + 28, CELL_WIDE);
  struct Rock k;
  struct Rock o;
  for (int pass = 0; pass < 2; ++pass) for (int cz = cz0; cz <= cz1; ++cz) for (int cx = cx0; cx <= cx1; ++cx){
    rock_at(cx, cz, &k);
    if (!k.there || !draws_near(k.X, k.Z, ROCK_MOST + 14)) continue;
    if (pass) draw_rock_top(&k);
    else draw_rock(&k);
  }
  /* The roots, from each rock to its neighbours east and south. */
  for (int cz = cz0; cz <= cz1; ++cz) for (int cx = cx0; cx <= cx1; ++cx){
    rock_at(cx, cz, &k);
    if (!k.there) continue;
    for (int i = 0; i < 2; ++i){
      rock_at(cx + (i == 0), cz + (i == 1), &o);
      if (!o.there) continue;
      if (i == 0) draw_root(k.X + k.r - 3, k.y, k.Z, o.X - o.r + 3, o.y, o.Z, 4);
      else draw_root(k.X, k.y, k.Z + k.r - 3, o.X, o.y, o.Z - o.r + 3, 4);
    }
    /* One in four holds on to the ground. */
    if ((k.dice >> 5 & 3) == 0){
      int X = k.X - k.r / 2;
      int Z = k.Z + k.r / 2 - 1;
      int g = map_height(X, Z);
      for (int y = g - 1; y < k.y; ++y){
        int sx = X + (fx_cos(y * 90) >> 15);
        int sz = Z + (fx_sin(y * 90) >> 15);
        for (int u = 0; u < 4; ++u) draw_leaf(sx + (u & 1), y, sz + (u >> 1), BLOCK_OLDROOT);
        draw_leaf(X + 3, y, Z, BLOCK_VINE);
      }
    }
  }
}
