/* The old city of the Hollow (terra_in.h): squares of streets under the roof of the cavern, and
 * on the plots between them towers that one climbs, others that hang down from the rock,
 * halls of pillars, squares with a light on a needle. Ways of brick lead from tower to tower high
 * over the streets. Whoever lived here has gone, but lamps still burn at the crossings and
 * behind some of the windows. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define PLOT_NET 27                  /* from one street to the next */
#define PLOT_HALF 10                 /* what stands in the middle of a plot is no wider to each side */
#define LOT_NONE 0
#define LOT_TOWER 1
#define LOT_HANGS 2
#define LOT_HALL 3
#define LOT_NEEDLE 4
#define LOT_RUIN 5
#define DECK 15                      /* the ways between towers lie so high over the lower one's door */
struct Lot {
  int cx;
  int cz;
  int full;
  int kind;
  int X;
  int y;                             /* the first air over its floor */
  int Z;
  int half;                          /* of a tower, with its walls */
  int high;
  int roof;
  int broken;
  unsigned dice;
};
#define LOT_SLOTS 64
static struct Lot lots[LOT_SLOTS];

void city_begin(void){ for (int i = 0; i < LOT_SLOTS; ++i) lots[i].full = 0; }

static int roof_at(int X, int Z){ return quad_at(X >> 3, Z >> 3)->roof[(X & 7) + (Z & 7) * 8]; }

/* What stands on a plot. */
static struct Lot* lot_at(int cx, int cz){
  struct Lot* l = &lots[(cx & 7) | (cz & 7) << 3];
  if (l->full && l->cx == cx && l->cz == cz) return l;
  unsigned d = place_dice(cx, cz, 280);
  struct Lot n;
  n.cx = cx;
  n.cz = cz;
  n.full = 1;
  n.dice = d;
  n.kind = LOT_NONE;
  n.X = cx * PLOT_NET + PLOT_NET / 2;
  n.Z = cz * PLOT_NET + PLOT_NET / 2;
  n.half = 4 + (int)(d >> 4 & 1) + (int)((d >> 5 & 3) == 0);
  n.y = 0;
  n.high = 0;
  n.roof = 0;
  n.broken = (d >> 7 & 3) == 0;
  int in = 1;
  for (int i = 0; i < 4; ++i) in &= land_of(n.X + (i & 1 ? 9 : -9), n.Z + (i & 2 ? 9 : -9))->biome == BIOME_OLD_CITY;
  if (in && !hollow_pillar(n.X, n.Z, 13) && !site_stands(n.X, n.Z, 10)){
    int what = (int)(d & 15);
    n.y = map_height(n.X, n.Z);
    n.roof = roof_at(n.X, n.Z);
    n.kind = what < 7 ? LOT_TOWER : what < 10 ? LOT_HANGS : what < 12 ? LOT_HALL : what < 14 ? LOT_NEEDLE : LOT_RUIN;
    n.high = 19 + (int)(d >> 12 & 31);
    n.high = fx_min(n.high, n.roof - n.y - 14);
    if (n.kind == LOT_TOWER && n.high < 12 || n.roof - n.y < 30) n.kind = LOT_RUIN;
  }
  *l = n;
  return l;
}

/* A block of a building; bricks are not all alike. */
static void put(int X, int y, int Z, int type){
  if (!draws_near(X, Z, 0)) return;
  if (type == BLOCK_HOLLOWBRICK){
    int n = (int)(place_dice(X + y * 57, Z, 281) & 63);
    if (n < 7) type = BLOCK_DEEP_BRICK;
    else if (n == 7) type = BLOCK_MOSSBRICK;
  }
  draw_set(X, y, Z, type);
}

/* From the ground up to a floor, so that nothing stands on air. */
static void footing(int X, int y, int Z, int type){
  if (!draws_near(X, Z, 0)) return;
  for (int k = fx_min(map_height(X, Z), y) - 1; k < y; ++k) put(X, k, Z, type);
}

/* The way round along the inside of the walls, `w` from the middle: step k of 8 w. */
static void round_way(int k, int w, int* u, int* v){
  int side = w * 2;
  k = (k + w + 1) % (side * 4);      /* it begins beside the door, which is at v = w */
  if (k < side){ *u = -w + k; *v = w; }
  else if (k < side * 2){ *u = w; *v = w - (k - side); }
  else if (k < side * 3){ *u = w - (k - side * 2); *v = -w; }
  else { *u = -w; *v = -w + (k - side * 3); }
}

/* A floor inside a tower at step f of its stairs, open where they come up. */
static void storey(struct Lot* l, int f){
  int w = l->half - 1;
  int y = l->y + f - 1;
  int u;
  int v;
  for (v = -w; v <= w; ++v) for (u = -w; u <= w; ++u) put(l->X + u, y, l->Z + v, ((u ^ v) & 1) ? BLOCK_OLD_TILE : BLOCK_HOLLOWBRICK);
  for (int k = f - 4; k < f - 1; ++k){
    round_way(k, w, &u, &v);
    put(l->X + u, y, l->Z + v, BLOCK_AIR);
  }
}

static void tower(struct Lot* l){
  int w = l->half;
  int high = l->high;
  int y = l->y;
  int u;
  int v;
  for (v = -w; v <= w; ++v) for (u = -w; u <= w; ++u){
    int X = l->X + u;
    int Z = l->Z + v;
    int rim = fx_abs(u) == w || fx_abs(v) == w;
    int corner = fx_abs(u) == w && fx_abs(v) == w;
    if (!draws_near(X, Z, 0)) continue;
    footing(X, y, Z, rim ? BLOCK_HOLLOWBRICK : BLOCK_OLD_TILE);
    int top = high + (rim && ((u + v) & 1));
    if (l->broken) top = high - fx_max(0, (l->dice & 32 ? u : v) + w + (NOISE_A(X, Z, WAVE(7), 181) >> 5));
    if (!rim){
      for (int k = 0; k < high + 3; ++k) put(X, y + k, Z, BLOCK_AIR);
      continue;
    }
    int across = fx_abs(u) == w ? v : u;
    for (int k = 0; k < top; ++k){
      int type = corner ? BLOCK_OLD_PILLAR : k % 7 == 6 ? BLOCK_VERDIGRIS : BLOCK_HOLLOWBRICK;
      /* Two high slits side by side in every storey, light behind some of them. */
      if (!corner && k % 7 > 1 && k % 7 < 5 && k > 6 && fx_abs(across) == (w > 4 ? 2 : 1)){
        unsigned d = place_dice(l->cx * 64 + (fx_abs(u) == w ? 1 : 0) + (u + v > 0 ? 2 : 0) + k / 7 * 4, l->cz, 282);
        type = (d & 15) < 5 ? BLOCK_OLD_WINDOW : BLOCK_AIR;
      }
      put(X, y + k, Z, type);
    }
  }
  /* Its door, the stairs, a floor for every deck and the platform on top. */
  for (int k = 0; k < 4; ++k) for (u = -1; u <= 1; ++u) if (k < 3 || !u) put(l->X + u, y + k, l->Z + w, BLOCK_AIR);
  int last = l->broken ? high - w * 2 - 2 : high;
  for (int k = 0; k < last; ++k){
    round_way(k, w - 1, &u, &v);
    put(l->X + u, y + k, l->Z + v, k % 6 == 5 ? BLOCK_VERDIGRIS : BLOCK_OLD_SLAB);
  }
  for (int f = DECK; f < last - 5; f += DECK) storey(l, f);
  if (l->broken){
    put(l->X, y, l->Z - w + 2, BLOCK_CHEST);
    return;
  }
  storey(l, high);
  put(l->X + 1, y + high, l->Z + 1, (l->dice >> 18 & 1) ? BLOCK_CHEST : BLOCK_URN);
  /* A light on it, and over some a spire. */
  for (int i = 0; i < 4; ++i) for (int k = 0; k < 4; ++k) put(l->X + (i & 1 ? w : -w), y + high + k, l->Z + (i & 2 ? w : -w), BLOCK_OLD_PILLAR);
  if (l->dice >> 19 & 1){
    for (int k = 0; k <= w; ++k){
      int r = w - k;
      for (v = -r; v <= r; ++v) for (u = -r; u <= r; ++u) if (fx_max(fx_abs(u), fx_abs(v)) == r) for (int t = 0; t < 1 + (k > 1); ++t) put(l->X + u, y + high + 4 + k + (k > 1 ? k - 2 + t : 0), l->Z + v, BLOCK_VERDIGRIS);
    }
  }
  put(l->X, y + high, l->Z, BLOCK_OLD_CARVED);
  put(l->X, y + high + 1, l->Z, BLOCK_LAMP_BLUE);
}

/* One that has been built downwards from the roof. */
static void hanging_tower(struct Lot* l){
  int w = l->half;
  int down = fx_min(16 + (int)(l->dice >> 12 & 31), l->roof - l->y - 12);
  int low = l->roof - down;
  for (int v = -w; v <= w; ++v) for (int u = -w; u <= w; ++u){
    int X = l->X + u;
    int Z = l->Z + v;
    int rim = fx_abs(u) == w || fx_abs(v) == w;
    int corner = fx_abs(u) == w && fx_abs(v) == w;
    if (!draws_near(X, Z, 0)) continue;
    int top = fx_max(roof_at(X, Z), l->roof) + 2;
    for (int k = low; k < top; ++k){
      int n = k - low;
      int type = corner ? BLOCK_OLD_PILLAR : n % 7 == 0 ? BLOCK_VERDIGRIS : BLOCK_HOLLOWBRICK;
      int across = fx_abs(u) == w ? v : u;
      if (!rim) type = n % 7 == 0 && n < down - 3 ? BLOCK_OLD_TILE : BLOCK_AIR;
      else if (!corner && n % 7 > 1 && n % 7 < 5 && fx_abs(across) == (w > 4 ? 2 : 1)){
        unsigned d = place_dice(l->cx * 64 + (fx_abs(u) == w ? 1 : 0) + (u + v > 0 ? 2 : 0) + n / 7 * 4, l->cz, 283);
        type = (d & 15) < 6 ? BLOCK_OLD_WINDOW : BLOCK_AIR;
      }
      put(X, k, Z, type);
    }
  }
  /* It ends in a point with a lamp. */
  for (int k = 1; k < w * 2; ++k){
    int r = w - (k + 1) / 2;
    for (int v = -r; v <= r; ++v) for (int u = -r; u <= r; ++u) put(l->X + u, low - k, l->Z + v, BLOCK_VERDIGRIS);
  }
  put(l->X, low - w * 2, l->Z, BLOCK_LAMP_BLUE);
  put(l->X + 1, low + 1, l->Z + 1, BLOCK_CHEST);
  put(l->X - 1, low + 1, l->Z, BLOCK_URN);
}

/* Rows of pillars on a floor of steps, and what is left of the roof they carried. */
static void pillar_hall(struct Lot* l){
  int y = l->y + 2;
  int tall = 8 + (int)(l->dice >> 12 & 3);
  for (int v = -PLOT_HALF; v <= PLOT_HALF; ++v) for (int u = -PLOT_HALF; u <= PLOT_HALF; ++u){
    int X = l->X + u;
    int Z = l->Z + v;
    int out = PLOT_HALF - fx_max(fx_abs(u), fx_abs(v));
    if (!draws_near(X, Z, 0)) continue;
    int floor = y - (out == 0) - (out < 2);
    footing(X, floor, Z, out > 1 && ((u ^ v) & 2) ? BLOCK_OLD_TILE : BLOCK_HOLLOWBRICK);
    for (int k = floor; k < y + tall + 4; ++k) put(X, k, Z, BLOCK_AIR);
    int left = NOISE_A(X, Z, WAVE(9), 181) > -30;
    int post = fx_abs(u) % 4 == 0 && fx_abs(v) == 8 || fx_abs(v) % 4 == 0 && fx_abs(u) == 8 || fx_abs(u) == 4 && fx_abs(v) == 4;
    if (post) for (int k = 0; k < (left ? tall : 2 + (int)(place_dice(X, Z, 284) & 3)); ++k) put(X, y + k, Z, k == 0 || k == tall - 1 ? BLOCK_OLD_CARVED : BLOCK_OLD_PILLAR);
    if (out > 0 && out < 7 && left) put(X, y + tall, Z, out == 1 ? BLOCK_VERDIGRIS : BLOCK_HOLLOWBRICK);
  }
  for (int i = 0; i < 9; ++i) put(l->X + i % 3 - 1, y, l->Z + i / 3 - 1, BLOCK_OLD_SLAB);
  put(l->X, y + 1, l->Z, BLOCK_CHEST);
  for (int i = 0; i < 4; ++i) put(l->X + (i & 1 ? 3 : -3), y, l->Z + (i & 2 ? 3 : -3), i & 1 ? BLOCK_LAMP_BLUE : BLOCK_URN);
}

/* A needle of stone on a round of steps, light in rings around it. */
static void needle(struct Lot* l){
  int high = 12 + (int)(l->dice >> 12 & 7);
  for (int v = -6; v <= 6; ++v) for (int u = -6; u <= 6; ++u){
    int d = u * u + v * v;
    int X = l->X + u;
    int Z = l->Z + v;
    if (d > 40 || !draws_near(X, Z, 0)) continue;
    int up = d < 6 ? 3 : d < 17 ? 2 : 1;
    footing(X, l->y + up, Z, d < 6 ? BLOCK_OLD_CARVED : BLOCK_HOLLOWBRICK);
    for (int k = l->y + up; k < l->y + 8; ++k) put(X, k, Z, BLOCK_AIR);
  }
  for (int k = 3; k < high; ++k) for (int i = 0; i < 9; ++i) if (k < high - 4 && (i & 1) || i == 4) put(l->X + i % 3 - 1, l->y + k, l->Z + i / 3 - 1, k % 5 == 4 && i != 4 ? BLOCK_LAMP_BLUE : BLOCK_VERDIGRIS);
  put(l->X, l->y + high, l->Z, BLOCK_LAMP_WHITE);
}

/* Walls that have fallen in. */
static void ruin(struct Lot* l){
  int wu = 5 + (int)(l->dice >> 12 & 3);
  int wv = 5 + (int)(l->dice >> 14 & 3);
  for (int v = -wv; v <= wv; ++v) for (int u = -wu; u <= wu; ++u){
    int X = l->X + u;
    int Z = l->Z + v;
    if (fx_abs(u) != wu && fx_abs(v) != wv && u != 1 || !draws_near(X, Z, 0)) continue;
    int left = 5 - ((NOISE_A(X, Z, WAVE(10), 181) + 100) >> 5);
    int g = map_height(X, Z);
    for (int k = -1; k < left; ++k) put(X, g + k, Z, BLOCK_HOLLOWBRICK);
  }
  put(l->X - 2, map_height(l->X - 2, l->Z), l->Z, l->dice >> 16 & 1 ? BLOCK_NEST : BLOCK_URN);
}

/* A way from one tower to the next, if both reach so high. */
static void deck(struct Lot* a, struct Lot* b, int along_x){
  int low = fx_min(a->y, b->y) + DECK;
  if (a->kind != LOT_TOWER || b->kind != LOT_TOWER || a->broken || b->broken || a->y != b->y) return;
  if (a->high < DECK + 6 || b->high < DECK + 6) return;
  for (int t = a->half; t <= PLOT_NET - b->half; ++t) for (int s = -2; s <= 2; ++s){
    int X = a->X + (along_x ? t : s);
    int Z = a->Z + (along_x ? s : t);
    if (!draws_near(X, Z, 0)) continue;
    int end = t == a->half || t == PLOT_NET - b->half;
    int rail = fx_abs(s) == 2;
    int middle = PLOT_NET / 2;
    if (end && rail) continue;
    put(X, low - 1, Z, rail ? BLOCK_HOLLOWBRICK : BLOCK_OLD_TILE);
    /* An arch below. */
    int under = fx_abs(t - middle) - 3;
    for (int k = 2; k < 2 + under * under / 14 && under > 0; ++k) if (!end) put(X, low - k, Z, BLOCK_HOLLOWBRICK);
    for (int k = 0; k < 4; ++k) put(X, low + k, Z, BLOCK_AIR);
    if (rail) put(X, low, Z, t % 4 == 0 ? BLOCK_OLD_CARVED : BLOCK_HOLLOWBRICK);
    if (rail && t == middle && s < 0) put(X, low + 1, Z, BLOCK_LANTERN);
  }
}

void city_grow(int X0, int Z0){
  int from_x = floor_div(X0 - PLOT_HALF - 1, PLOT_NET) - 1;
  int from_z = floor_div(Z0 - PLOT_HALF - 1, PLOT_NET) - 1;
  int to_x = floor_div(X0 + TILE_CELLS + PLOT_HALF, PLOT_NET);
  int to_z = floor_div(Z0 + TILE_CELLS + PLOT_HALF, PLOT_NET);
  for (int cz = from_z; cz <= to_z; ++cz) for (int cx = from_x; cx <= to_x; ++cx){
    struct Lot l = *lot_at(cx, cz);
    if (l.kind == LOT_NONE) continue;
    if (draws_near(l.X, l.Z, PLOT_HALF)){
      if (l.kind == LOT_TOWER) tower(&l);
      else if (l.kind == LOT_HANGS) hanging_tower(&l);
      else if (l.kind == LOT_HALL) pillar_hall(&l);
      else if (l.kind == LOT_NEEDLE) needle(&l);
      else ruin(&l);
    }
    /* A lamp at the crossing before it. */
    int X = l.X - PLOT_NET / 2;
    int Z = l.Z - PLOT_NET / 2;
    if ((l.dice >> 20 & 3) && draws_near(X, Z, 0) && !hollow_pillar(X, Z, 3) && terra_biome(X, Z) == BIOME_OLD_CITY){
      int y = map_height(X, Z);
      if (roof_at(X, Z) > y + 6){
        put(X, y - 1, Z, BLOCK_OLD_CARVED);
        put(X, y, Z, BLOCK_LAMP_POST);
      }
    }
  }
  /* The decks last, through whatever walls there are. */
  for (int cz = from_z; cz <= to_z; ++cz) for (int cx = from_x; cx <= to_x; ++cx){
    struct Lot l = *lot_at(cx, cz);
    if (l.kind != LOT_TOWER || l.broken) continue;
    struct Lot right = *lot_at(cx + 1, cz);
    struct Lot front = *lot_at(cx, cz + 1);
    deck(&l, &right, 1);
    deck(&l, &front, 0);
  }
}

int city_place(int X, int Z){
  if (terra_realm != SB_HOLLOW) return 0;
  struct Lot* l = lot_at(floor_div(X, PLOT_NET), floor_div(Z, PLOT_NET));
  return l->kind != LOT_NONE && fx_max(fx_abs(X - l->X), fx_abs(Z - l->Z)) <= PLOT_HALF;
}
