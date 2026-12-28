/* The air over the land.
 *
 * What lifts a plane over a hill is not the hill but the wind that has to get over it: its speed times how steeply the
 * land rises in its direction. That is all the arithmetic there is here, taken from a coarse copy of the land (cells of
 * 32 m, smooth) that follows every change within seconds: so a crater or a bank counts soon after it is
 * there. Upwards the effect dies away, more slowly over high hills. */
#include "wind.h"
#include "plat.h"

struct Wind g_wind;
/* Extra vertical air speed over moving water. Absent in still air and
 * in the standalone viewers, which link only this part of the game. */
int (*g_surf_air)(int x, int y, int z);
struct Column g_column[COLUMNS_MAX];
int g_columns_up;

#define FORM_SIZE 256                /* cells of 32 m */
#define FORM_SHIFT 21                /* 16.16 m to such cells */
static unsigned short* form;         /* heights, 1/32 m */
static unsigned char* warm;          /* how much the ground there warms the air, 0..255 */
static int next_piece;               /* of a row: PIECE cells of it are looked at anew with every beat */
#define PIECE 32

int wind_init(void){
  form = (unsigned short*)plat_shared_pages(FORM_SIZE * FORM_SIZE * 2);
  warm = (unsigned char*)plat_shared_pages(FORM_SIZE * FORM_SIZE);
  return form && warm ? 0 : -1;
}

/* Some cells of a row: the mean of sixteen places in each. */
static void take(int y, int from, int to){
  for (int x = from; x < to; ++x){
    int h = 0, w = 0;
    for (int j = 1; j < 8; j += 2) for (int i = 1; i < 8; i += 2){
      int at = LAND_AT(x * 8 + i, y * 8 + j);
      h += g_ground[at] + g_water[at];
      if (!g_water[at]) w += g_covers[g_cover[at]].warm;
    }
    form[y * FORM_SIZE + x] = (unsigned short)(h >> 4);
    warm[y * FORM_SIZE + x] = (unsigned char)(w >> 4);
  }
}

void wind_open(void){
  for (int y = 0; y < FORM_SIZE; ++y) take(y, 0, FORM_SIZE);
}

/* All of it once in half a minute: hills do not come and go. */
void wind_beat(void){
  int x = next_piece % (FORM_SIZE / PIECE) * PIECE;
  take(next_piece / (FORM_SIZE / PIECE), x, x + PIECE);
  next_piece = (next_piece + 1) % (FORM_SIZE * (FORM_SIZE / PIECE));
}

/* Smooth between the cells: a height in 1/32 m, times 256. */
static int form_at(int x, int y){
  x -= 1 << (FORM_SHIFT - 1);
  y -= 1 << (FORM_SHIFT - 1);
  int cx = x >> FORM_SHIFT, cy = y >> FORM_SHIFT;
  int f = x >> (FORM_SHIFT - 8) & 255, g = y >> (FORM_SHIFT - 8) & 255;
  int x0 = fx_clamp(cx, 0, FORM_SIZE - 1), x1 = fx_clamp(cx + 1, 0, FORM_SIZE - 1);
  int y0 = fx_clamp(cy, 0, FORM_SIZE - 1) * FORM_SIZE, y1 = fx_clamp(cy + 1, 0, FORM_SIZE - 1) * FORM_SIZE;
  int a = form[y0 + x0] * (256 - f) + form[y0 + x1] * f;
  int b = form[y1 + x0] * (256 - f) + form[y1 + x1] * f;
  return a + ((b - a) >> 8) * g;
}

/* How fast the air rises in a column at a place, so many metres over the ground. */
static int risen(struct Column* c, int x, int y, int above){
  int dx = (c->x - x) >> 16, dy = (c->y - y) >> 16;
  if (dx > c->reach || dx < -c->reach || dy > c->reach || dy < -c->reach || above >= c->top || above < c->bottom) return 0;
  int q = (dx * dx + dy * dy) * 256 / (c->reach * c->reach);
  if (q >= 256) return 0;
  int strength = 256 - q, high = c->top - c->bottom;
  if (c->top - above < high >> 2) strength = strength * (c->top - above) * 4 / high;
  return (c->up >> 8) * strength;
}

void wind_at(int x, int y, int z, int* out){
  int wx = BYDIR(g_wind.speed, fx_cos(g_wind.yaw)), wy = BYDIR(g_wind.speed, fx_sin(g_wind.yaw));
  int here = form_at(x, y) * 8;
  int above = fx_max(z - here, 0) >> 16;       /* metres */
  /* How the land rises in the direction of the wind, over 80 m: 256 for 45 degrees. */
  int d = 40;
  int ox = d * fx_cos(g_wind.yaw) * 4, oy = d * fx_sin(g_wind.yaw) * 4;
  int rise = (form_at(x + ox, y + oy) - form_at(x - ox, y - oy)) / (2 * d * 32);
  /* A little upwind counts as well: over the crest the air still climbs. */
  int before = (form_at(x, y) - form_at(x - 2 * ox, y - 2 * oy)) / (2 * d * 32);
  if (before > rise) rise = (rise + before) >> 1;
  int fade = 160 * 160 * 256 / (160 * 160 + above * above);
  int up = (FXMUL(g_wind.speed, rise * 256) >> 8) * fade;
  up += up >> 1;                     /* kinder than nature */
  if (up < 0) up = up * 5 >> 3;
  /* Warm ground. */
  int cx = fx_clamp(x >> FORM_SHIFT, 0, FORM_SIZE - 1), cy = fx_clamp(y >> FORM_SHIFT, 0, FORM_SIZE - 1);
  int heat = warm[cy * FORM_SIZE + cx] - 150;
  if (heat > 0 && above < 500) up += heat * g_wind.sun * (above < 60 ? above : 60) * (500 - above) / 500 >> 2;
  for (int i = 0; i < g_columns_up; ++i) up = fx_max(up, risen(&g_column[i], x, y, above));
  out[0] = wx;
  out[1] = wy;
  out[2] = g_surf_air ? up + g_surf_air(x,y,z) : up;
}
