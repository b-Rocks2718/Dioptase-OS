/* The land as everybody asks for it (land.h): the maps, and smooth heights between their cells. */
#include "land.h"
#include "plat.h"

unsigned short* g_ground;
unsigned short* g_water;
unsigned char* g_cover;
unsigned char* g_damp;
int g_sea;
unsigned char g_dirty[4096];

void land_dirty(int x0, int y0, int x1, int y1){
  x0 = fx_clamp(x0, 0, LAND_LAST);
  y0 = fx_clamp(y0, 0, LAND_LAST);
  x1 = fx_clamp(x1, 0, LAND_LAST);
  y1 = fx_clamp(y1, 0, LAND_LAST);
  for (int y = y0 >> 5; y <= y1 >> 5; ++y) for (int x = x0 >> 5; x <= x1 >> 5; ++x) g_dirty[y * 64 + x] = 1;
}

int land_init(void){
  g_ground = (unsigned short*)plat_shared_pages(LAND_CELLS * 2);
  g_water = (unsigned short*)plat_shared_pages(LAND_CELLS * 2);
  g_cover = (unsigned char*)plat_shared_pages(LAND_CELLS);
  g_damp = (unsigned char*)plat_shared_pages(LAND_CELLS);
  return g_ground && g_water && g_cover && g_damp ? 0 : -1;
}

int land_at(int cx, int cy){
  cx = fx_clamp(cx, 0, LAND_LAST);
  cy = fx_clamp(cy, 0, LAND_LAST);
  return LAND_AT(cx, cy);
}

/* The heights round a place, weighted so that the surface has no edges (a quadratic spline through the middle
 * of the cells): `out` gets the height in 1/2048 m, and the rise to the east and to the north, 256 for 45 degrees. */
static void spline(int x, int y, int water, int* out){
  int bx = x >> CELL_SHIFT;
  int by = y >> CELL_SHIFT;
  int f = x >> (CELL_SHIFT - 8) & 255;
  int g = y >> (CELL_SHIFT - 8) & 255;
  int wx[3], wy[3], dx[3], dy[3];
  int h = 0, east = 0, north = 0;
  wx[0] = (256 - f) * (256 - f) >> 7;
  wx[2] = f * f >> 7;
  wx[1] = 1024 - wx[0] - wx[2];
  wy[0] = (256 - g) * (256 - g) >> 7;
  wy[2] = g * g >> 7;
  wy[1] = 1024 - wy[0] - wy[2];
  dx[0] = f - 256;
  dx[1] = 256 - 2 * f;
  dx[2] = f;
  dy[0] = g - 256;
  dy[1] = 256 - 2 * g;
  dy[2] = g;
  for (int j = 0; j < 3; ++j){
    int row = 0, rise = 0;
    for (int i = 0; i < 3; ++i){
      int at = land_at(bx + i - 1, by + j - 1);
      int v = g_ground[at] + (water ? g_water[at] : 0);
      row += wx[i] * v;
      rise += dx[i] * v;
    }
    row >>= 4;                       /* 1/2048 m */
    h += wy[j] * (row >> 2) >> 8;
    east += wy[j] * (rise >> 4) >> 6;
    north += dy[j] * (row >> 6);
  }
  out[0] = h;
  out[1] = east >> 7;
  out[2] = north >> 7;
}

int land_ground(int x, int y){
  int s[3];
  spline(x, y, 0, s);
  return s[0] * 32;
}

int land_surface(int x, int y){
  int s[3];
  spline(x, y, 1, s);
  return s[0] * 32;
}

void land_slope(int x, int y, int* east, int* north){
  int s[3];
  spline(x, y, 0, s);
  *east = s[1];
  *north = s[2];
}

int land_cover(int x, int y){ return g_cover[land_at(x >> CELL_SHIFT, y >> CELL_SHIFT)]; }
