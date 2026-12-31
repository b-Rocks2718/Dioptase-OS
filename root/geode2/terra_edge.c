/* The Edge, where the world stops (terra_in.h): twelve pieces torn out of all the lands hang in a
 * wide ring in the black, round a level disc of voidstone over which the dark star stands.
 *
 * One comes in on the outermost, before whose gate the whole of it lies. From piece to piece go
 * stones, close enough for a jump, and from three of the others stones go on to the disc: who can
 * glide goes straight across, who cannot sees them all. Only the order of the pieces and what is
 * small about them come from the seed. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

#define PIECES 12
#define RING 84                      /* from the middle of the disc to the middle of a piece */
#define DISC 28
#define DISC_Y EDGE_Y                /* the first air over it; its middle is at 0, EDGE_Z */
#define STONES 4                     /* blocks from one stone to the next */

#define TORN_GATE 0
#define TORN_MEADOW 1
#define TORN_WOOD 2
#define TORN_DUNES 3
#define TORN_CROWN 4
#define TORN_STEPS 5                 /* this one has tipped over */
#define TORN_CAPS 6
#define TORN_BLOSSOM 7
#define TORN_SHARDS 8
#define TORN_ASH 9
#define TORN_GLOW 10
#define TORN_BELL 11
struct Torn {
  int kind;
  int X;
  int y;                             /* the first air over its middle, but for hills on it */
  int Z;
  int r;
  int out_x;                         /* the way out from the middle of the Edge, 256ths */
  int out_z;
};
static struct Torn torn[PIECES];
static unsigned char order[PIECES];  /* TORN_* round the ring */

/* What each is made of: its top, what is under it, and the rock below. */
static unsigned char soil[36] = {
  BLOCK_GRASS, BLOCK_DIRT, BLOCK_STONE, BLOCK_MEADOW, BLOCK_DIRT, BLOCK_STONE, BLOCK_MOSS, BLOCK_LOAM, BLOCK_MOSSROCK,
  BLOCK_DUNE, BLOCK_DUNE, BLOCK_SANDSTONE, BLOCK_SNOW, BLOCK_SNOW, BLOCK_CLIFF, BLOCK_AMBERGRASS, BLOCK_REDROCK, BLOCK_REDROCK,
  BLOCK_HUMUS, BLOCK_LOAM, BLOCK_MOSSROCK, BLOCK_PETALGRASS, BLOCK_LOAM, BLOCK_CLOUDSTONE, BLOCK_VIOLETROCK, BLOCK_VIOLETROCK, BLOCK_NIGHTGLASS,
  BLOCK_SOOT, BLOCK_BASALT, BLOCK_BASALT, BLOCK_HOLLOWMOSS, BLOCK_HOLLOWROCK, BLOCK_HOLLOWROCK, BLOCK_BELLSTONE, BLOCK_BELLSTONE, BLOCK_VIOLETROCK};

void edge_begin(void){
  if (terra_realm != SB_EDGE) return;
  for (int i = 0; i < PIECES; ++i) order[i] = (unsigned char)i;
  for (int i = PIECES - 1; i > 1; --i){
    int k = 1 + (int)(place_dice(i, 0, 290) % (unsigned)i);
    int was = order[i];
    order[i] = order[k];
    order[k] = (unsigned char)was;
  }
  for (int i = 0; i < PIECES; ++i){
    struct Torn* t = &torn[i];
    unsigned d = place_dice(i, 1, 291);
    /* The first lies towards the north: whoever comes out of its gate looks at the star. */
    int a = 3072 + i * 4096 / PIECES + (i ? (int)(d & 127) - 64 : 0);
    int far = RING + (i ? (int)(d >> 7 & 15) - 8 : 0);
    t->kind = order[i];
    t->out_x = fx_cos(a) >> 8;
    t->out_z = fx_sin(a) >> 8;
    t->X = t->out_x * far >> 8;
    t->Z = EDGE_Z + (t->out_z * far >> 8);
    t->r = 12 + (int)(d >> 11 & 3) + (i == 0);
    /* Never more than three apart from the next: the stones between them go up a block at a time. */
    t->y = 64 + (i & 1) * 2 + (int)(d >> 13 & 1);
  }
}

/* What the i-th piece from the gate on is torn from: TORN_*. */
int edge_kind(int i){ return torn[i].kind; }

/* Is a place on a piece? The first air over it there, and how deep it goes. */
static int torn_shape(struct Torn* t, int X, int Z, int* top, int* deep){
  int dx = X - t->X;
  int dz = Z - t->Z;
  int d = dx * dx + dz * dz;
  if (d > (t->r + 4) * (t->r + 4)) return 0;
  int rough = NOISE_A(X, Z, WAVE(12), 249);
  int most = t->r * t->r;
  d += rough * t->r >> 5;
  if (d >= most) return 0;
  int in = 256 - d * 256 / most;     /* 256 in the middle, 0 at the rim */
  int y = t->y - (in < 24);
  if (t->kind == TORN_CROWN) y += in > 60 ? (in - 60) * (in - 30) * 15 / 44296 + ((rough + 128) * (in - 60) >> 13) : 0;
  else if (t->kind == TORN_DUNES) y += in > 40 ? (fx_sin((dx * 3 + dz * 2) * 70 + rough & 4095) + FIX_ONE >> 6) * fx_min(in - 40, 100) / 51200 : 0;
  else if (t->kind == TORN_ASH) y += in > 60 ? in > 190 ? 4 : (in - 60) / 20 : 0;
  else if (t->kind == TORN_STEPS) y += (dx * t->out_x + dz * t->out_z) * 5 / 2560;
  *top = y;
  *deep = 2 + (in * t->r * 7 >> 10) + (in * in >> 8) * (t->r + (NOISE_B(X, Z, WAVE(6), 248) >> 4)) / 360;
  return 1;
}

static struct Torn* torn_at(int X, int Z, int* top, int* deep){
  for (int i = 0; i < PIECES; ++i) if (torn_shape(&torn[i], X, Z, top, deep)) return &torn[i];
  return 0;
}

static int on_disc(int X, int Z){ return X * X + (Z - EDGE_Z) * (Z - EDGE_Z) <= DISC * DISC + DISC; }

void edge_quad(struct Quad* q){
  q->coast = 1 << 14;
  q->river = 3000;
  q->cleft = 0;
  q->count = 0;
  for (int at = 0; at < 64; ++at){
    int X = q->gx * 8 + (at & 7);
    int Z = q->gz * 8 + (at >> 3);
    int top = 2;
    int deep;
    int on = ON_BARE;
    if (torn_at(X, Z, &top, &deep)) on = ON_SOIL;
    else if (on_disc(X, Z)) top = DISC_Y;
    q->high[at] = (unsigned char)top;
    q->roof[at] = 127;
    q->biome[at] = BIOME_EDGE;
    q->what[at] = (unsigned char)on;
  }
}

/* The layers of the piece that has tipped lie aslant, too. */
static unsigned char layers[8] = {BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_OCHRE, BLOCK_REDROCK, BLOCK_CHALK, BLOCK_REDROCK, BLOCK_REDROCK, BLOCK_SANDSTONE};

static void edge_column(unsigned char* col, int X, int Z){
  int top;
  int deep;
  for (int y = 0; y < WORLD_H; y += 4) *(unsigned*)(col + y) = 0;
  struct Torn* t = torn_at(X, Z, &top, &deep);
  unsigned d = place_dice(X, Z, 294);
  if (t){
    int low = t->y - deep;
    for (int y = low; y < top; ++y){
      int type = y >= top - 1 ? soil[t->kind * 3] : y >= top - 3 ? soil[t->kind * 3 + 1] : soil[t->kind * 3 + 2];
      if (t->kind == TORN_STEPS && y < top - 1) type = layers[(top - y) & 7];
      if (t->kind == TORN_ASH && y > t->y - 6 && y < top - 1 && (d & 31) == 0) type = BLOCK_EMBERCRUST;
      col[y] = (unsigned char)type;
    }
    if (t->kind == TORN_CROWN && top > t->y + 5) col[top - 2] = BLOCK_BLUE_ICE;
    if (t->kind == TORN_DUNES && (d & 7) == 0) col[low] = BLOCK_DUNE;
    /* Below, roots and what else was in the ground when it broke. */
    if ((d >> 5 & 15) == 0 && deep < 9 && (t->kind == TORN_WOOD || t->kind == TORN_MEADOW || t->kind == TORN_BLOSSOM || t->kind == TORN_CAPS))
      for (int y = low - 2 - (int)(d >> 9 & 7); y < low; ++y) col[y] = BLOCK_VINE;
    if ((d >> 12 & 31) == 0) col[low + 1] = (unsigned char)((d >> 17 & 1) ? BLOCK_LUMEN_ORE : BLOCK_IRON_ORE);
    return;
  }
  if (on_disc(X, Z)){
    int dx = X;
    int dz = Z - EDGE_Z;
    int in = 256 - (dx * dx + dz * dz) * 256 / (DISC * DISC + DISC);
    int low = DISC_Y - 3 - (in * in >> 8) * 22 / 256 - (int)(d & 1);
    for (int y = low; y < DISC_Y; ++y) col[y] = BLOCK_VOIDSTONE;
    /* Rings of dust, and eight rays between the two outer ones. */
    int away = (int)fx_isqrt((unsigned)(dx * dx + dz * dz) * 4);
    int ray = fx_atan2(dz, dx) + 24 & 511;
    /* And small lights in its rim, so that one sees from the gate where it ends. */
    if (away >= 54 && (fx_atan2(dz, dx) & 127) < 76) col[DISC_Y - 1] = BLOCK_LAMP_WHITE;
    else if (away == 10 || away == 32 || away == 53 || ray < 48 && away > 32 && away < 53) col[DISC_Y - 1] = BLOCK_STARDUST;
  }
}

void edge_part(int tx, int tz, int part){
  int row = (part >> 1) * TERRA_ROWS;
  int from = (part & 1) * TERRA_PART_WIDE;
  for (int z = row; z < row + TERRA_ROWS; ++z) for (int x = from; x < from + TERRA_PART_WIDE; ++x)
    edge_column(win_column(tx, tz, x, z), tx * TILE_CELLS + x, tz * TILE_CELLS + z);
}

/* ---- the ways ---- */

static void stone(int X, int y, int Z, unsigned d){
  static short kinds[4] = {BLOCK_VOIDSTONE, BLOCK_CLOUDSTONE, BLOCK_VOIDSTONE, BLOCK_SLATE};
  int type = kinds[d & 3];
  if (!draws_near(X, Z, 1)) return;
  for (int i = 0; i < 9; ++i){
    int corner = i % 3 != 1 && i / 3 != 1;
    if (corner && (d >> (4 + i) & 1)) continue;
    draw_run(X + i % 3 - 1, Z + i / 3 - 1, y - 1, y, i == 4 ? BLOCK_STARDUST : type);
    if (!corner) draw_run(X + i % 3 - 1, Z + i / 3 - 1, y - 2 - (i == 4), y - 1, type);
  }
}

/* Stones from one place to another, a step of one up or down between two of them at most. */
static void way(int X, int y, int Z, int to_X, int to_y, int to_Z, int salt){
  int len = (int)fx_isqrt((unsigned)((to_X - X) * (to_X - X) + (to_Z - Z) * (to_Z - Z)));
  int count = fx_max((len + STONES - 1) / STONES, 1);
  for (int i = 0; i <= count; ++i) {
    int sx = X + (to_X - X) * i / count;
    int sy = y + (to_y - y) * i / count;
    int sz = Z + (to_Z - Z) * i / count;
    stone(sx, sy, sz, place_dice(i, salt, 295));
    /* The three ways to the disc are lit. */
    if (salt >= 20 && i & 1 && i < count) draw_set(sx, sy - 1, sz, BLOCK_LAMP_WHITE);
  }
}

static void ways(void){
  for (int i = 0; i < PIECES; ++i){
    struct Torn* a = &torn[i];
    struct Torn* b = &torn[(i + 1) % PIECES];
    int dx = b->X - a->X;
    int dz = b->Z - a->Z;
    int len = (int)fx_isqrt((unsigned)(dx * dx + dz * dz));
    int from = a->r / 2;               /* well inside, however ragged its rim is */
    int to = len - b->r / 2;
    way(a->X + dx * from / len, a->y, a->Z + dz * from / len, a->X + dx * to / len, b->y, a->Z + dz * to / len, i);
    if (i % 3 || !i) continue;
    from = a->r / 2;
    way(a->X - (a->out_x * from >> 8), a->y, a->Z - (a->out_z * from >> 8), a->out_x * (DISC - 1) >> 8, DISC_Y, EDGE_Z + (a->out_z * (DISC - 1) >> 8), i + 20);
  }
}

/* ---- what stands on them ---- */

static void put(int X, int y, int Z, int type){ draw_set(X, y, Z, type); }

/* A house in which somebody seems to have left a light on. */
static void house(int X, int y, int Z){
  for (int v = -3; v <= 3; ++v) for (int u = -4; u <= 4; ++u){
    int wall = fx_abs(u) == 4 || fx_abs(v) == 3;
    int post = fx_abs(u) == 4 && fx_abs(v) == 3;
    put(X + u, y - 1, Z + v, BLOCK_PLANKS);
    for (int k = 0; k < 4; ++k){
      int window = k == 1 && (fx_abs(v) == 3 && fx_abs(u) == 2 || fx_abs(u) == 4 && v == 0);
      int type = !wall ? BLOCK_AIR : post ? BLOCK_LOG : window ? BLOCK_GLASS : BLOCK_PLASTER;
      put(X + u, y + k, Z + v, type);
    }
  }
  for (int v = -4; v <= 4; ++v) for (int u = -5; u <= 5; ++u) for (int k = 0; k < 2; ++k){
    int up = y + 4 + 4 - fx_abs(v) - k;
    if (up >= y + 4 || fx_abs(u) == 5) put(X + u, up, Z + v, BLOCK_THATCH);
    if (!k && fx_abs(u) == 4) for (int w = y + 4; w < up - 1; ++w) put(X + u, w, Z + v, BLOCK_PLANKS);
  }
  put(X, y, Z + 3, BLOCK_AIR);
  put(X, y + 1, Z + 3, BLOCK_AIR);
  put(X - 2, y + 3, Z, BLOCK_BEAM);
  put(X - 2, y + 2, Z, BLOCK_LANTERN);
  put(X + 3, y, Z - 2, BLOCK_CHEST);
  put(X - 3, y, Z - 2, BLOCK_BENCH);
  for (int k = 0; k < 7; ++k) put(X + 3, y + 3 + k, Z + 1, BLOCK_STONEBRICK);
}

/* A door of old stone and broken pillars, where one comes in. */
static void threshold(struct Torn* t){
  for (int v = -4; v <= 9; ++v) for (int u = -4; u <= 4; ++u) if ((place_dice(t->X + u, t->Z + v, 296) & 7) > (unsigned)fx_max(fx_abs(u) - 1, 0)){
    if (map_height(t->X + u, t->Z + v) == t->y) put(t->X + u, t->y - 1, t->Z + v, fx_abs(u) == 4 ? BLOCK_OLD_CARVED : BLOCK_OLD_SLAB);
  }
  for (int i = 0; i < 6; ++i){
    int high = 3 + roll(5);
    int X = t->X + (i & 1 ? 5 : -5);
    int Z = t->Z - 3 + i / 2 * 5;
    for (int k = 0; k < high; ++k) put(X, map_height(X, Z) + k, Z, BLOCK_OLD_PILLAR);
  }
  put(t->X - 7, map_height(t->X - 7, t->Z), t->Z, BLOCK_URN);
  put(t->X + 7, map_height(t->X + 7, t->Z + 1), t->Z + 1, BLOCK_LAMP_POST);
}

/* A pool, and a brook out of it that falls until there is nothing left of it. */
static void lost_fall(struct Torn* t){
  int gx = t->out_x;                 /* outwards, where no way goes */
  int gz = t->out_z;
  if (fx_abs(gx) > fx_abs(gz)){ gx = gx < 0 ? -1 : 1; gz = 0; }
  else { gz = gz < 0 ? -1 : 1; gx = 0; }
  int top;
  int deep;
  for (int z = -4; z <= 4; ++z) for (int x = -4; x <= 4; ++x) if (x * x + z * z < 15){
    int hold = x * x + z * z < 9;
    put(t->X + x, t->y - 3, t->Z + z, BLOCK_CLOUDSTONE);
    put(t->X + x, t->y - 2, t->Z + z, hold ? BLOCK_WATER : BLOCK_LOAM);
    put(t->X + x, t->y - 1, t->Z + z, hold || x * gx + z * gz == 3 && fx_abs(x * gz + z * gx) < 2 ? BLOCK_WATER : BLOCK_PETALGRASS);
  }
  int i = 3;
  while (i < t->r + 4 && torn_shape(t, t->X + gx * i, t->Z + gz * i, &top, &deep)){
    for (int s = -2; s <= 2; ++s){
      int X = t->X + gx * i + gz * s;
      int Z = t->Z + gz * i + gx * s;
      put(X, t->y - 2, Z, BLOCK_CLOUDSTONE);
      put(X, t->y - 1, Z, fx_abs(s) < 2 ? BLOCK_WATER : BLOCK_PETALGRASS);
      put(X, t->y, Z, BLOCK_AIR);
    }
    i += 1;
  }
  for (int s = -1; s <= 1; ++s) draw_run(t->X + gx * i + gz * s, t->Z + gz * i + gx * s, 18 + fx_abs(s) * 9, t->y, BLOCK_FALL);
  put(t->X, t->y - 2, t->Z, BLOCK_CHEST);
}

static void dress(struct Torn* t){
  int X = t->X;
  int y = t->y;
  int Z = t->Z;
  roll_from(place_dice(t->kind, 2, 297));
  if (t->kind == TORN_GATE) threshold(t);
  else if (t->kind == TORN_MEADOW){
    house(X, y, Z - 2);
    tree_broad(X - 7, map_height(X - 7, Z + 4), Z + 4, 1, BLOCK_LEAVES);
  } else if (t->kind == TORN_WOOD){
    tree_broad(X, y, Z, 2, BLOCK_AMBER_LEAVES);
    put(X + 1, map_height(X + 1, Z + 5), Z + 5, BLOCK_CHEST);
  } else if (t->kind == TORN_DUNES){
    rock_spike(X - 4, map_height(X - 4, Z - 4), Z - 4, 15, 2, 20, BLOCK_SANDSTONE, BLOCK_SANDSTONE);
    for (int i = 0; i < 3; ++i) draw_run(X + 3 + i, Z + 2 - i, map_height(X + 3 + i, Z + 2 - i), y + 4 + i * 2, BLOCK_SPIKEPILLAR);
    put(X + 3, map_height(X + 3, Z - 3) - 1, Z - 3, BLOCK_CHEST);
  } else if (t->kind == TORN_CROWN){
    /* A hollow in the ice, open towards the star. */
    for (int i = 0; i < 9; ++i) for (int s = -1; s <= 1; ++s) for (int k = 0; k < 3; ++k) put(X - (t->out_x * i >> 8) + s, y + k, Z - (t->out_z * i >> 8), BLOCK_AIR);
    put(X, y, Z, BLOCK_CHEST);
    put(X, y + 3, Z, BLOCK_CRYSTAL_BLUE);
  } else if (t->kind == TORN_STEPS){
    int hx = X + (t->out_x * 7 >> 8);
    int hz = Z + (t->out_z * 7 >> 8);
    tree_amber(hx, map_height(hx, hz), hz, 1);
    for (int i = 0; i < 12; ++i){
      int cx = X - 6 + roll(13);
      int cz = Z - 6 + roll(13);
      draw_ore(cx, map_height(cx, cz) - 1 - roll(3), cz, BLOCK_COPPER_ORE);
    }
    hx = X + (t->out_x * 9 >> 8);
    hz = Z + (t->out_z * 9 >> 8);
    put(hx, map_height(hx, hz), hz, BLOCK_CHEST);
  } else if (t->kind == TORN_CAPS){
    tree_cap(X, y, Z - 2, 2);
    tree_cap(X + 7, map_height(X + 7, Z + 4), Z + 4, 0);
    for (int i = 0; i < 8; ++i){
      int cx = X + (fx_cos(i * 512) * 5 >> FIX_SHIFT);
      int cz = Z + 1 + (fx_sin(i * 512) * 5 >> FIX_SHIFT);
      draw_run(cx, cz, map_height(cx, cz), map_height(cx, cz) + 1, i & 1 ? BLOCK_GLOWCAP : BLOCK_TOADSTOOL);
    }
    put(X, map_height(X, Z + 2), Z + 2, BLOCK_DEWSTONE);
  } else if (t->kind == TORN_BLOSSOM){
    lost_fall(t);
    tree_pale(X + (t->out_x * 7 >> 8), y, Z + (t->out_z * 7 >> 8), 2);
  } else if (t->kind == TORN_SHARDS){
    rock_spike(X, y, Z, 22, 2, 50, BLOCK_CRYSTAL_VIOLET, BLOCK_CRYSTAL_BLUE);
    rock_spike(X - 6, y, Z + 3, 9, 1, 90, BLOCK_CRYSTAL_BLUE, 0);
    rock_spike(X + 5, y, Z - 5, 12, 1, 70, BLOCK_CRYSTAL_VIOLET, 0);
    put(X + 4, map_height(X + 4, Z + 5), Z + 5, BLOCK_DEWSTONE);
  } else if (t->kind == TORN_ASH){
    /* A mouth of fire; what runs over goes the way the water goes elsewhere. */
    for (int z = -3; z <= 3; ++z) for (int x = -3; x <= 3; ++x) if (x * x + z * z < 11){
      put(X + x, y + 2, Z + z, BLOCK_LAVA);
      put(X + x, y + 3, Z + z, BLOCK_AIR);
      put(X + x, y + 4, Z + z, BLOCK_AIR);
    }
    int i = 3;
    int top;
    int deep;
    while (i < t->r + 4 && torn_shape(t, X + (t->out_x * i >> 8), Z + (t->out_z * i >> 8), &top, &deep)){
      int cx = X + (t->out_x * i >> 8);
      int cz = Z + (t->out_z * i >> 8);
      for (int k = top; k > y; --k) put(cx, k, cz, BLOCK_AIR);
      put(cx, fx_min(top, y + 3) - 1, cz, BLOCK_LAVA);
      i += 1;
    }
    draw_run(X + (t->out_x * i >> 8), Z + (t->out_z * i >> 8), 24, y, BLOCK_LAVA);
    for (int k = 0; k < 5; ++k){
      int cx = X - 8 + roll(17);
      int cz = Z - 8 + roll(17);
      draw_ore(cx, map_height(cx, cz) - 1, cz, BLOCK_STAR_ORE);
    }
  } else if (t->kind == TORN_GLOW){
    tree_glow(X, y, Z, 2, BLOCK_GLOW_LEAVES);
    tree_glow(X + 6, map_height(X + 6, Z + 5), Z + 5, 0, BLOCK_ROSE_LEAVES);
    put(X - 2, map_height(X - 2, Z + 6), Z + 6, BLOCK_CHEST);
  } else {
    /* One bell under an arch. */
    for (int i = 0; i <= 32; ++i){
      int cx = X + ((fx_cos(i * 64) >> 8) * 8 >> 8);
      int up = (fx_sin(i * 64) >> 8) * 15 >> 8;
      for (int k = -3; k <= 1; ++k) draw_disc(cx, y + fx_max(up + k, 0), Z, 1, BLOCK_BELLSTONE);
    }
    draw_run(X, Z, y + 10, y + 14, BLOCK_IRON);
    bell_body(X, y + 10, Z, 3);
    put(X, y, Z, BLOCK_CHEST);
  }
}

/* Crumbs of all of it that drift about where nobody goes. */
static void crumbs(int X0, int Z0){
  static short kinds[8] = {BLOCK_STONE, BLOCK_MOSSROCK, BLOCK_REDROCK, BLOCK_VOIDSTONE, BLOCK_SANDSTONE, BLOCK_BASALT, BLOCK_CRYSTAL_VIOLET, BLOCK_CLOUDSTONE};
  for (int cz = floor_div(Z0 - 4, 26); cz <= floor_div(Z0 + 34, 26); ++cz) for (int cx = floor_div(X0 - 4, 26); cx <= floor_div(X0 + 34, 26); ++cx){
    unsigned d = place_dice(cx, cz, 289);
    int X = cx * 26 + (int)(d & 15) + 4;
    int Z = cz * 26 + (int)(d >> 4 & 15) + 4;
    int high = (int)(d >> 8 & 63);
    int away = fx_near_hypot(X, Z - EDGE_Z);
    /* Well under the ways or well over them, and none over the disc. */
    if (away > 150 || away < 40 || (d >> 14 & 3) == 0) continue;
    draw_clump(X, high < 40 ? 6 + high : 56 + high, Z, 1 + (int)(d >> 16 & 1), 1, 2, kinds[d >> 17 & 7]);
  }
}

void edge_light(int i, int* X, int* y, int* Z){
  *X = (fx_cos(i * 512 + 256) >> 8) * (DISC + 5) >> 8;
  *y = DISC_Y + 5;
  *Z = EDGE_Z + ((fx_sin(i * 512 + 256) >> 8) * (DISC + 5) >> 8);
}

void edge_piece(int i, int* X, int* y, int* Z){
  *X = torn[i].X;
  *y = torn[i].y;
  *Z = torn[i].Z;
}

/* Eight lights stand round the disc, one in the colour of each heart; and in its middle a stone
 * with an empty place for one more. */
static void eight_lights(void){
  static short lamps[8] = {BLOCK_LAMP_GREEN, BLOCK_LAMP_BLUE, BLOCK_LAMP_WHITE, BLOCK_LAMP_YELLOW, BLOCK_LAMP_VIOLET, BLOCK_LAMP_RED, BLOCK_LAMP_OPAL, BLOCK_LAMP_BLACK};
  for (int i = 0; i < 8; ++i){
    int X;
    int y;
    int Z;
    edge_light(i, &X, &y, &Z);
    for (int k = -6; k < 5; ++k) draw_disc(X, DISC_Y + k, Z, k < -3 ? 0 : k < 0 ? 1 : 0, BLOCK_VOIDSTONE);
    draw_leaf(X, y, Z, lamps[i]);
  }
  draw_leaf(EDGE_X, EDGE_Y, EDGE_Z, BLOCK_VOIDSTONE);
  draw_leaf(EDGE_X, EDGE_Y + 1, EDGE_Z, BLOCK_SOCKET);
}

void edge_grow(int tx, int tz, int piece){
  int X0 = tx * TILE_CELLS;
  int Z0 = tz * TILE_CELLS;
  draw_on_tile(tx, tz);
  if (piece == 0){
    ways();
    crumbs(X0, Z0);
    eight_lights();
  } else if (piece == 1) for (int i = 0; i < PIECES; ++i) if (draws_near(torn[i].X, torn[i].Z, 26)) dress(&torn[i]);
}
