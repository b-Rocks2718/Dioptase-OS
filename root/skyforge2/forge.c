/* What explosions do to the land: a bomb leaves a crater, a torpedo that runs on under the ground tears a trench whose bed
 * falls a little, so that water follows it. Sand that has been thrown out lies loose and slides. */
#include "forge.h"
#include "water.h"
#include "stamp.h"
#include "plat.h"
#include "game.h"

/* Cells that are still coming up. */
#define GROW_MAX 6000
struct Growing {
  int at;
  short x;
  short y;
  short goal;                        /* height, 1/32 m */
  short rate;                        /* a beat */
};
static struct Growing* grow;
static int ngrow;

int forge_init(void){
  grow = (struct Growing*)plat_alloc(GROW_MAX * sizeof(struct Growing));
  return grow ? 0 : -1;
}

void forge_open(void){
  ngrow = 0;
}

/* The profile of a cut: how much higher than its bed it is, 1/32 m, at a distance of d quarter metres. Its sides are as
 * steep as dry sand can stand, so that hardly anything slides back in however deep one goes. */
static int profile(int d){
  int over = d - BED_HALF * 4;
  return over <= 0 ? 0 : over * 5;
}

/* Take the ground of a cell down to a height. What was taken. */
static int take(int at, int to){
  int g = g_ground[at];
  if (g <= to) return 0;
  g_ground[at] = (unsigned short)to;
  g_loose[at] = (unsigned short)fx_max(0, g_loose[at] - (g - to));
  stamp_gone(at);
  if (g_from[at] == FROM_SEA || (g_water[at] && to < g_sea && g_from[at] == FROM_SEA)) g_water[at] = (unsigned short)(g_sea - to);
  /* What lies under dry sand is damp. */
  int cover = g_cover[at];
  if (g - to > 12 && (cover == COVER_SAND || cover == COVER_SHELLS || cover == COVER_PEBBLES || cover == COVER_STONE_WHITE || cover == COVER_STONE_BLACK || cover == COVER_BUILT ||
      cover == COVER_ROAD || cover == COVER_GRASS || cover == COVER_FOAM)) g_cover[at] = COVER_DAMP;
  return g - to;
}

/* Put so much ground on a cell. */
static void put(int at, int much){
  g_ground[at] = (unsigned short)fx_min(g_ground[at] + much, 65000);
  if (g_cover[at] != COVER_DAMP) g_cover[at] = COVER_SAND;
  g_loose[at] = (unsigned short)fx_min(g_loose[at] + much, 65000);
  stamp_gone(at);
}

/* Everybody who keeps something of the land is told, and sand and water there look at it again. Cells, cut to the land.
 * */
static void woken(int x0, int y0, int x1, int y1){
  x0 = fx_clamp(x0, 0, LAND_LAST);
  y0 = fx_clamp(y0, 0, LAND_LAST);
  x1 = fx_clamp(x1, 0, LAND_LAST);
  y1 = fx_clamp(y1, 0, LAND_LAST);
  land_changed(x0, y0, x1, y1);
  land_dirty(x0, y0, x1, y1);
  sand_wake(x0, y0, x1, y1);
  water_wake(x0, y0, x1, y1);
}

/* How far the middle of cell x, y is from a place, in quarter metres. */
static int distance(int cx, int cy, int x, int y){
  int dx = (cx * 16 + 8) - (x >> 14), dy = (cy * 16 + 8) - (y >> 14);
  return (int)fx_isqrt((unsigned)(dx * dx + dy * dy));
}

/* ---- Trenches ---- */

#define SPAN_MOST 12                 /* cells to each side */
#define BED_FALLS 34                 /* a trench's bed: 1 in 60, height units a quarter metre, times 256 */

int forge_dig(int x, int y, int bed, int yaw, int back, int ahead){
  int cx = x >> CELL_SHIFT, cy = y >> CELL_SHIFT, edge = FIX_TO_HEIGHT(bed), taken = 0;
  /* As wide as the deepest of it needs. */
  int over = (land_ground(x, y) >> 11) - edge;
  int span = fx_clamp(4 + over / (HEIGHT_PER_M * 5 / 2), 4, SPAN_MOST), wide = span * 16 + 8, box = span + 1;
  int c = fx_cos(yaw), s = fx_sin(yaw);
  for (int j = fx_max(cy - box, 0); j <= fx_min(cy + box, LAND_LAST); ++j){
    int x0 = fx_max(cx - box, 0), x1 = fx_min(cx + box, LAND_LAST);
    int dx = x0 * 16 + 8 - (x >> 14), dy = j * 16 + 8 - (y >> 14);
    int along = dx * c + dy * s, across = dx * s - dy * c;
    int first = 0, last = -1;
    for (int i = x0; i <= x1; ++i, along += c << 4, across += s << 4){
      int a = along >> 14, d = fx_abs(across >> 14);
      if (a < -back * 4 || a > ahead * 4 || d > wide) continue;
      int at = LAND_AT(i, j), to = edge - (a * BED_FALLS >> 8) + profile(d);
      if (g_ground[at] <= to + 2 || !(g_covers[g_cover[at]].ways & (CUTS | BREAKS))) continue;
      taken += take(at, fx_max(to, 0));
      if (last < 0) first = i;
      last = i;
    }
    if (last >= 0) woken(first, j, last, j);
  }
  return taken;
}

/* Let a cell come up to a height within so many beats. What it costs. */
static int lift(int x, int y, int to, int beats){
  int at = LAND_AT(x, y), g = g_ground[at];
  if (to <= g + 6 || !(g_covers[g_cover[at]].ways & CUTS)) return 0;
  /* One that is coming up already only gets a higher goal. */
  if (g_rising[at] & RISING) for (int k = ngrow - 1; k >= 0; --k) if (grow[k].at == at){
    if (to > grow[k].goal){
      grow[k].goal = (short)to;
      grow[k].rate = (short)fx_max(grow[k].rate, (to - g) / beats);
    }
    return 0;
  }
  if (ngrow >= GROW_MAX) return 0;
  struct Growing* r = &grow[ngrow++];
  r->at = at;
  r->x = (short)x;
  r->y = (short)y;
  r->goal = (short)to;
  r->rate = (short)fx_max(8, (to - g) / beats);
  g_rising[at] |= RISING;
  return to - g;
}

void forge_wall(int x, int y, int yaw, int half, int top, int beats){
  int c = fx_cos(yaw), s = fx_sin(yaw), span = half / CELL_M + 2;
  int cx = x >> CELL_SHIFT, cy = y >> CELL_SHIFT, to = FIX_TO_HEIGHT(top);
  for (int j = fx_max(cy - span, 0); j <= fx_min(cy + span, LAND_LAST); ++j) for (int i = fx_max(cx - span, 0); i <= fx_min(cx + span, LAND_LAST); ++i){
    int dx = i * 16 + 8 - (x >> 14), dy = j * 16 + 8 - (y >> 14);
    int a = (dx * c + dy * s) >> 14, d = fx_abs((dx * s - dy * c) >> 14);
    if (a < -18 || a > 18 || d > half * 4) continue;
    /* Its crest is ragged, and lower towards both ends. */
    int ragged = ((i * 7 ^ j * 13) & 7) * HEIGHT(1) / 2 + fx_max(0, d - half * 3) * 24;
    lift(i, j, fx_min(to - ragged - fx_max(0, fx_abs(a) - 10) * 30, g_ground[LAND_AT(i, j)] + HEIGHT(RISE_MOST)), beats);
  }
}

/* The cells that come up do so by turns, all of a square of four by four in the same beat, so that the picture of a
 * place changes some times a second and not sixty. */
void forge_beat(void){
  static int beat;
  int turns = ngrow > 1500 ? 8 : ngrow > 500 ? 4 : 2;
  int turn = ++beat & (turns - 1);
  int n = 0;
  int x0 = 0, y0 = 0, x1 = -1, y1 = -1;                   /* cells side by side are reported together */
  for (int i = 0; i < ngrow; ++i){
    struct Growing* r = &grow[i];
    if ((((r->x >> 2) + (r->y >> 2) * 3) & (turns - 1)) == turn){
      int step = r->goal - g_ground[r->at];
      if (step <= 0){
        g_rising[r->at] &= ~RISING;
        continue;
      }
      step = fx_min(step, r->rate * turns);
      /* It stands as it has come up: damp and firm. */
      g_ground[r->at] = (unsigned short)(g_ground[r->at] + step);
      if (g_cover[r->at] != COVER_SAND) g_cover[r->at] = COVER_DAMP;
      stamp_gone(r->at);
      if (g_from[r->at] == FROM_SEA) g_water[r->at] = (unsigned short)fx_max(0, g_sea - g_ground[r->at]);
      else if (g_water[r->at]) g_water[r->at] = (unsigned short)fx_max(0, g_water[r->at] - step);
      if (x1 < 0 || r->x < x0 - 1 || r->x > x1 + 1 || r->y < y0 - 1 || r->y > y1 + 1 || fx_max(r->x, x1) - fx_min(r->x, x0) > 3 || fx_max(r->y, y1) - fx_min(r->y, y0) > 3){
        if (x1 >= 0) woken(x0, y0, x1, y1);
        x0 = x1 = r->x;
        y0 = y1 = r->y;
      } else {
        x0 = fx_min(x0, r->x);
        x1 = fx_max(x1, r->x);
        y0 = fx_min(y0, r->y);
        y1 = fx_max(y1, r->y);
      }
    }
    grow[n++] = *r;
  }
  ngrow = n;
  if (x1 >= 0) woken(x0, y0, x1, y1);
}

/* The heap that a volume makes: its height over the middle at a distance, for a cone of 32 degrees. */
int forge_lump(int x, int y, int load, int speed){
  int cx = x >> CELL_SHIFT, cy = y >> CELL_SHIFT;
  int cover = land_cover(x, y);
  if (load <= 0) return cover;
  int fast = speed > DIVE * 3 / 4;
  /* A cone with a rise of 5/8: volume = pi / 3 * r^2 * h; found by trying. */
  int h = 40, r = 0;
  for (; h < 1400; h += 20){
    r = h / 5;                       /* quarter metres: 32 units a metre, 5 / 8 */
    if ((h * (r * r / 16)) / 16 * 67 / 64 > load) break;
  }
  int span = r / 16 + 1;
  if (fast && g_covers[cover].ways & CUTS) forge_bowl(x, y, fx_min(10 + load / 1600, 34), fx_min(5 + load / 4000, 16));
  for (int j = -span; j <= span; ++j) for (int i = -span; i <= span; ++i){
    if ((unsigned)(cx + i) > LAND_LAST || (unsigned)(cy + j) > LAND_LAST) continue;
    int d = distance(cx + i, cy + j, x, y);
    if (d >= r) continue;
    int at = LAND_AT(cx + i, cy + j);
    int much = h - d * 5;
    if (fast) much >>= 2;
    put(at, much);
    if (g_from[at] == FROM_SEA) g_water[at] = (unsigned short)fx_max(0, g_sea - g_ground[at]);
    else if (g_water[at]) g_water[at] = (unsigned short)fx_max(0, g_water[at] - much);
  }
  woken(cx - span - 1, cy - span - 1, cx + span + 1, cy + span + 1);
  return cover;
}

void forge_bowl(int x, int y, int radius, int depth){
  int cx = x >> CELL_SHIFT, cy = y >> CELL_SHIFT;
  int span = fx_abs(radius) * 3 / 8 + 2;
  int middle = land_ground(x, y) >> 11;
  int rr = radius * 4;
  for (int j = -span; j <= span; ++j) for (int i = -span; i <= span; ++i){
    if ((unsigned)(cx + i) > LAND_LAST || (unsigned)(cy + j) > LAND_LAST) continue;
    int d = distance(cx + i, cy + j, x, y);
    int at = LAND_AT(cx + i, cy + j);
    if (!(g_covers[g_cover[at]].ways & CUTS)) continue;
    if (d < rr) take(at, fx_max(0, middle - HEIGHT(depth) + HEIGHT(depth) * (d * d / rr) / rr));
    else if (d < rr * 3 / 2) put(at, HEIGHT(depth) * (rr * 3 / 2 - d) / (rr * 2));
  }
  woken(cx - span, cy - span, cx + span, cy + span);
}

int forge_break(int x, int y, int radius){
  int cx = x >> CELL_SHIFT, cy = y >> CELL_SHIFT;
  int span = radius / CELL_M + 1, n = 0;
  for (int j = -span; j <= span; ++j) for (int i = -span; i <= span; ++i){
    if (distance(cx + i, cy + j, x, y) > radius * 4) continue;
    int at = land_at(cx + i, cy + j);
    if (!(g_covers[g_cover[at]].ways & BREAKS)) continue;
    g_cover[at] = g_cover[at] == COVER_GLASS ? COVER_SHELLS : COVER_PEBBLES;
    ++n;
  }
  if (n) woken(cx - span, cy - span, cx + span, cy + span);
  return n;
}
