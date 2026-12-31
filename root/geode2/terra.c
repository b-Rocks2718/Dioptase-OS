/* The land of the sandbox (terra.h): the way in, and the dice and noise that all of it is made
 * from. The Surface is in terra_map.c (heights and lands), terra_rock.c,
 * terra_tree.c and terra_grow.c; the Hollow in terra_hollow.c, terra_deep.c and terra_city.c; the Edge in terra_edge.c. */
#include "game.h"
#include "sand.h"
#include "terra_in.h"

unsigned terra_seed;
int terra_realm;
int sea_top;
static unsigned char shuffled[512];  /* the numbers 0 .. 255 in an order that the seed gives, twice */
static short ease[257];              /* the S from 0 to 256 */
/* Sixteen directions, 181 long, so that noise reaches about 256 at most. */
static short grad_x[16] = {181, 167, 128, 69, 0, -69, -128, -167, -181, -167, -128, -69, 0, 69, 128, 167};
static short grad_z[16] = {0, 69, 128, 167, 181, 167, 128, 69, 0, -69, -128, -167, -181, -167, -128, -69};

unsigned place_dice(int X, int Z, int salt){
  unsigned h = (unsigned)X * 374761393u + (unsigned)Z * 668265263u + (unsigned)salt * 2246822519u + terra_seed;
  h = (h ^ (h >> 13)) * 1274126177u;
  h = (h ^ (h >> 15)) * 2654435761u;
  return h ^ (h >> 16);
}

int noise_uv(int u, int v){
  int x = (u >> 16) & 255;
  int z = (v >> 16) & 255;
  int fx = (u >> 8) & 255;
  int fz = (v >> 8) & 255;
  int a = shuffled[x] + z;
  int b = shuffled[x + 1] + z;
  int ga = shuffled[a] & 15;
  int gb = shuffled[b] & 15;
  int gc = shuffled[a + 1] & 15;
  int gd = shuffled[b + 1] & 15;
  int na = grad_x[ga] * fx + grad_z[ga] * fz;
  int nb = grad_x[gb] * (fx - 256) + grad_z[gb] * fz;
  int nc = grad_x[gc] * fx + grad_z[gc] * (fz - 256);
  int nd = grad_x[gd] * (fx - 256) + grad_z[gd] * (fz - 256);
  int s = ease[fx];
  int low = na + ((nb - na) >> 8) * s;
  int high = nc + ((nd - nc) >> 8) * s;
  return (low + ((high - low) >> 8) * ease[fz]) >> 7;
}

/* What a corner of the grid in space adds: one of twelve slopes along the edges of a cube. */
static int slope_space(int h, int x, int y, int z){
  int a = (h & 8) ? y : x;
  int b = (h & 12) == 0 ? y : z;
  return ((h & 1) ? -a : a) + ((h & 2) ? -b : b);
}

int noise_space(int u, int v, int w){
  int x = (u >> 16) & 255;
  int y = (v >> 16) & 255;
  int z = (w >> 16) & 255;
  int fx = (u >> 8) & 255;
  int fy = (v >> 8) & 255;
  int fz = (w >> 8) & 255;
  int a = shuffled[shuffled[x] + y] + z;
  int b = shuffled[shuffled[x + 1] + y] + z;
  int c = shuffled[shuffled[x] + y + 1] + z;
  int d = shuffled[shuffled[x + 1] + y + 1] + z;
  int sx = ease[fx];
  int sy = ease[fy];
  int out[2];
  for (int k = 0; k < 2; ++k){
    int gz = fz - k * 256;
    int na = slope_space(shuffled[a + k], fx, fy, gz);
    int nb = slope_space(shuffled[b + k], fx - 256, fy, gz);
    int nc = slope_space(shuffled[c + k], fx, fy - 256, gz);
    int nd = slope_space(shuffled[d + k], fx - 256, fy - 256, gz);
    int low = na * 256 + (nb - na) * sx;
    int high = nc * 256 + (nd - nc) * sx;
    out[k] = low + ((high - low) >> 8) * sy;
  }
  return (out[0] + ((out[1] - out[0]) >> 8) * ease[fz]) >> 8;
}

int soft(int t){ return t <= 0 ? 0 : t >= 256 ? 256 : ease[t]; }

int floor_div(int a, int b){ return (a >= 0 ? a : a - b + 1) / b; }

void terra_begin(int r, unsigned s){
  terra_realm = r;
  sea_top = r == SB_HOLLOW ? 23 : r == SB_EDGE ? 0 : TERRA_SEA;
  terra_seed = (s ^ 0x6A09E667u) * 2654435761u;
  unsigned rng = terra_seed ^ 0x3C6EF372u;
  for (int i = 0; i <= 256; ++i) ease[i] = (short)((i * i * (768 - 2 * i) + 32768) >> 16);
  for (int i = 0; i < 256; ++i) shuffled[i] = (unsigned char)i;
  for (int i = 255; i > 0; --i){
    int k = fx_random(&rng, i + 1);
    int was = shuffled[i];
    shuffled[i] = shuffled[k];
    shuffled[k] = (unsigned char)was;
  }
  for (int i = 0; i < 256; ++i) shuffled[i + 256] = shuffled[i];
  map_begin();
  rock_begin();
  grow_begin();
  cave_begin();
  geode_begin();
  site_begin();
  hollow_begin();
  deep_begin();
  city_begin();
  edge_begin();
}

void terra_part(int tx, int tz, int part){
  if (terra_realm == SB_HOLLOW) hollow_part(tx, tz, part);
  else if (terra_realm == SB_EDGE) edge_part(tx, tz, part);
  else rock_part(tx, tz, part);
}
void terra_rows(int tx, int tz, int row){
  terra_part(tx, tz, row / TERRA_ROWS * 2);
  terra_part(tx, tz, row / TERRA_ROWS * 2 + 1);
}
void terra_grow_piece(int tx, int tz, int piece){
  if (terra_realm == SB_HOLLOW) deep_grow(tx, tz, piece);
  else if (terra_realm == SB_EDGE) edge_grow(tx, tz, piece);
  else tree_grow(tx, tz, piece);
}
void terra_grow(int tx, int tz){ for (int i = 0; i < TERRA_GROWS; ++i) terra_grow_piece(tx, tz, i); }
int terra_height(int X, int Z){ return map_height(X, Z); }
int terra_far(int X, int Z){ return map_far(X, Z); }
void terra_start(int* X, int* y, int* Z, int* yaw){ map_start(X, y, Z, yaw); }

int terra_biome(int X, int Z){
  struct Quad* q = quad_at(X >> 3, Z >> 3);
  return q->biome[(X & 7) + (Z & 7) * 8];
}

int terra_nearest(int kind, int X, int Z, int most, int* out){
  if (terra_realm == SB_EDGE) return 0;
  return kind < PLACE_GATE ? geode_nearest(kind - PLACE_GEODE, X, Z, most, out) : site_nearest(kind, X, Z, most, out);
}

int terra_place_of(int X, int y, int Z){
  if (terra_realm == SB_EDGE) return PLACE_HALL;
  int colour = geode_around(X, y, Z);
  if (colour >= 0) return PLACE_GEODE + colour;
  int place = site_place(X, y, Z);
  return place < 0 && city_place(X, Z) ? PLACE_HALL : place;
}
