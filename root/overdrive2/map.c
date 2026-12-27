/* The road map. Each road has eight bits in the save, one for each eighth of its length that has been
 * driven; things have a bit that says they have been seen. When the map is opened the lines are drawn
 * once into the sheet that lies over the picture (flat.c), the marks are icons. */
#include "map.h"
#include "stretch.h"
#include "hud.h"
#include "icons.h"
#include "things.h"
#include "thing.h"
#include "rival.h"

#define SEEN 4                       /* of st.thing: it is on the map */
#define INK_ROAD 1                   /* of flat.c's inks */
#define INK_STUB 2
#define INK_SECRET 3
#define INK_DEEP 9
#define PAPER_MARGIN 15              /* leave the printed border uncovered */
#define LEFT 26
#define RIGHT (VIEW_W - 26)
#define TOP 24
#define BOTTOM (VIEW_H - 30)

static int is_open;
static int beats;
static int scale;                    /* units of the region to a point of the picture, 24.8 */
static int mid_x;                    /* units */
static int mid_y;
static int whole;                    /* the whole sheet, or what is round us, larger */
static int free_hands;               /* the keys that were held when it was opened have been let go */
#define NEAR_SCALE (UNITS_PER_M * 9 * 256)   /* nine metres to a point */

static unsigned char* driven(int edge){ return &st.driven[st.region * EDGES_MAX + edge]; }

void map_beat(void){
  struct Car* c = &me.car;
  if (c->at.edge < EDGES_MAX && !c->fall){
    int k = fx_clamp((c->at.along >> 8) * 8 / fx_max(edge_length(c->at.edge) >> 8, 1), 0, 7);
    *driven(c->at.edge) |= (unsigned char)(1 << k);
  }
  /* What stands before us within seventy metres has been seen: a few things a beat. */
  int count = fx_min(g_region.head->nthing, THINGS_MAX);
  for (int i = g_beats % 16; i < count; i += 16){
    struct Thing* t = &g_region.things[i];
    unsigned char* s = &st.thing[st.region * THINGS_MAX + i];
    if (*s & SEEN || (t->kind != THING_SIGN && t->kind != THING_PICK && t->kind != THING_STATION && t->kind != THING_FILM && t->kind != THING_RIVAL)) continue;
    int far = t->kind == THING_FILM ? 200 : 70;
    if (fx_near_hypot(FROM_UNITS(t->x) - c->lie.x, FROM_UNITS(t->y) - c->lie.y) < M(far) && fx_abs(FROM_UNITS(t->z) - c->lie.z) < M(40)) *s |= SEEN;
  }
}

/* ---- Drawing the sheet ---- */

static int sheet_x(int x){ return VIEW_W / 2 + fx_muldiv(x - mid_x, 256, scale); }
static int sheet_y(int y){ return (TOP + BOTTOM) / 2 - fx_muldiv(y - mid_y, 256, scale); }

static void dot(int x, int y, int ink){
  if (x < LEFT / 2 || x >= VIEW_W - LEFT / 2 || y < TOP / 2 || y >= VIEW_H - TOP / 2) return;
  g_sheet[y * VIEW_W + x] = (unsigned char)ink;
}

/* A line of a pencil: a little uneven. */
static void line(int x0, int y0, int x1, int y1, int ink, int thick){
  int n = fx_max(fx_max(fx_abs(x1 - x0), fx_abs(y1 - y0)), 1);
  for (int i = 0; i <= n; ++i){
    int x = x0 + (x1 - x0) * i / n;
    int y = y0 + (y1 - y0) * i / n;
    dot(x, y, ink);
    if (thick){
      dot(x + 1, y, ink);
      dot(x, y + 1, ink);
    }
  }
}

/* Whether somebody who has driven what is driven must have seen the mouth of this end of a road. */
static int mouth_seen(int edge, int end){
  struct EdgeLink* l = g_region.edges[edge].link[end];
  for (int k = 0; k < LINKS; ++k) if (l[k].edge >= 0 && l[k].edge < EDGES_MAX && *driven(l[k].edge) & (l[k].into ? 0xC0 : 0x03)) return 1;
  return 0;
}

static void draw_roads(void){
  for (int e = 0; e < g_region.head->nedge && e < EDGES_MAX; ++e){
    struct Edge* edge = &g_region.edges[e];
    int bits = *driven(e);
    int begin = mouth_seen(e, 0) && !(edge->flags & EDGE_SECRET);
    int end = mouth_seen(e, 1) && !(edge->flags & EDGE_SECRET);
    if (!bits && !begin && !end) continue;
    struct Sample* s = &g_region.samples[edge->first];
    int x0 = sheet_x(s->x);
    int y0 = sheet_y(s->y);
    int thick = fx_min(s->left, s->right) > UNITS_PER_M * 5 || edge->flags & EDGE_WIDE;
    for (int i = 4; i < edge->count + 3; i += 4){
      int k = fx_min(i, edge->count - 1);
      struct Sample* b = s + k;
      int x1 = sheet_x(b->x);
      int y1 = sheet_y(b->y);
      /* What lies under water runs beside what lies on it, in blue. */
      int deep = b->z < -UNITS_PER_M * 3 && st.region == REGION_TIDE;
      if (deep && bits >> fx_min(k * 8 / edge->count, 7) & 1) line(x0 + 3, y0 + 3, x1 + 3, y1 + 3, INK_DEEP, 0);
      else if (bits >> fx_min(k * 8 / edge->count, 7) & 1) line(x0, y0, x1, y1, edge->flags & EDGE_SECRET ? INK_SECRET : INK_ROAD, thick);
      else if ((begin && k * SAMPLE_M < 90) || (end && (edge->count - k) * SAMPLE_M < 90)) line(x0, y0, x1, y1, INK_STUB, 0);
      x0 = x1;
      y0 = y1;
    }
  }
}

/* Sample the map once per opening or pan, below all pencil lines. The
 * origin is the lower left corner, so sheet rows run backwards in Y.
 * Cache the column index to keep divisions out of the inner loop. */
static void draw_land(void){
  struct RoadHeader* h = g_region.head;
  if (h->bytes < (int)sizeof(struct RoadHeader) || !h->at_map) return;
  if (h->map_w < 1 || h->map_w > ROAD_MAP_LIMIT || h->map_h < 1 || h->map_h > ROAD_MAP_LIMIT ||
      h->map_step < 1 || h->map_step > ROAD_MAP_MAX_STEP || h->at_map < (int)sizeof(struct RoadHeader) ||
      h->at_map > h->bytes - h->map_w*h->map_h) return;
  unsigned char* cells = (unsigned char*)h + h->at_map;
  int cell = h->map_step * UNITS_PER_M;
  static int col[VIEW_W];
  /* The blue wash, sand, four hillside shades and pencil hatch use
   * the existing map palette in flat.c. Leave the printed grid visible. */
  static unsigned char inks[8] = {0,4,8,6,5,7,7,INK_STUB};
  for (int x = PAPER_MARGIN; x < VIEW_W-PAPER_MARGIN; ++x){
    int at = mid_x + fx_muldiv(x-VIEW_W/2,scale,256) - h->map_x;
    col[x] = at < 0 ? -1 : at / cell;
  }
  for (int y = TOP/2; y < BOTTOM+4; ++y){
    int at = mid_y + fx_muldiv((TOP+BOTTOM)/2-y,scale,256) - h->map_y;
    if (at < 0 || at >= h->map_h*cell) continue;
    unsigned char* row = cells + (at / cell)*h->map_w;
    for (int x = PAPER_MARGIN; x < VIEW_W-PAPER_MARGIN; ++x){
      if ((unsigned)col[x] >= (unsigned)h->map_w) continue;
      int k = row[col[x]];
      if (!k || k > 7 || (((x+y)&1) && k != 1 && k != 6)) continue;
      g_sheet[y*VIEW_W+x] = inks[k];
    }
  }
}

/* Lay the sheet so that `x`, `y` are in the middle, or all of it. */
static void lay(int x, int y){
  int* lo = g_region.head->lo;
  int* hi = g_region.head->hi;
  int all = fx_max((hi[0] - lo[0]) / (RIGHT - LEFT) + 1, (hi[1] - lo[1]) / (BOTTOM - TOP) + 1) * 256;
  scale = whole ? all : fx_min(all, NEAR_SCALE);
  if (scale == all){
    x = (lo[0] + hi[0]) / 2;
    y = (lo[1] + hi[1]) / 2;
  }
  mid_x = fx_clamp(x, lo[0], hi[0]);
  mid_y = fx_clamp(y, lo[1], hi[1]);
  for (int i = 0; i < VIEW_W * VIEW_H; ++i) g_sheet[i] = 0;
  draw_land();
  draw_roads();
}

void map_open(void){
  if (!g_sheet) return;
  is_open = 1;
  beats = free_hands = 0;
  audio_effect(SFX_MAP_OPEN, 200);
  lay(TO_UNITS(me.car.lie.x), TO_UNITS(me.car.lie.y));
}

void map_shut(void){
  if (is_open) audio_effect(SFX_MAP_CLOSE, 200);
  is_open = 0;
}

int map_is_open(void){ return is_open; }

void map_turn(struct Input* in){
  int ways = in->held & (IN_LEFT | IN_RIGHT | IN_GAS | IN_BRAKE | IN_UP | IN_DOWN);
  beats += 1;
  if (!ways) free_hands = 1;
  if (in->pressed & (IN_MAP | IN_MENU)) map_shut();
  else if (in->pressed & IN_OK){
    whole = !whole;
    audio_effect(SFX_MENU_MOVE, 120);
    lay(TO_UNITS(me.car.lie.x), TO_UNITS(me.car.lie.y));
  } else if (!whole && ways && free_hands && (beats % 3 == 0 || in->pressed & ways)){
    int step = UNITS_PER_M * 60 * (in->pressed & ways ? 3 : 1);
    int x = in->held & IN_RIGHT ? step : in->held & IN_LEFT ? -step : 0;
    int y = in->held & (IN_GAS | IN_UP) ? step : in->held & (IN_BRAKE | IN_DOWN) ? -step : 0;
    lay(mid_x + x, mid_y + y);
  }
}

/* ---- The marks on it ---- */

static void mark(struct Frame* f, int icon, struct Thing* t){
  int x = sheet_x(t->x);
  int y = sheet_y(t->y);
  if (x > 8 && x < VIEW_W - 8 && y > 8 && y < VIEW_H - 24) hud_icon(f, icon, x, y, 0);
}

/* Whether we have ever been in a region. */
static int been(int region){
  for (int e = 0; e < EDGES_MAX; ++e) if (st.driven[region * EDGES_MAX + e]) return 1;
  return 0;
}

/* The names of the places to which the roads lead, printed where they leave the sheet or at its edge in that
 * direction. The two that were closed long ago are on no map: a question mark, until we have been there. On the
 * old ring only the way we came is known. */
static void draw_names(struct Frame* f){
  static char* names[REGION_HOME] = {"Coast", "City", "Harbour", "Flats", "Pass", "Drowned Road", "Old Ring"};
  int xs[8], ys[8], wides[8];
  int n = 0;
  for (int i = 0; i < g_region.head->nthing && n < 8; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_EXIT || t->p[0] < 0 || t->p[0] >= REGION_HOME || (st.region == REGION_RING && t->p[0] == REGION_COAST)) continue;
    int start;
    int to = exit_leads(t, &start);
    char* name = to >= REGION_TIDE && !been(to) ? "?" : names[to];
    int wide = hud_width(ICON_HAND, name);
    int x = fx_clamp(sheet_x(t->x) - wide / 2, LEFT, RIGHT - wide);
    int y = fx_clamp(sheet_y(t->y) - 5, TOP + 2, BOTTOM - 14);
    for (int k = 0; k < n; ++k)
      if (fx_abs(y - ys[k]) < 11 && x < xs[k] + wides[k] + 4 && x + wide + 4 > xs[k]) y = ys[k] + (y > VIEW_H / 2 ? -11 : 11);
    hud_text(f, ICON_HAND, x, y, name, 0, 0);
    xs[n] = x;
    ys[n] = y;
    wides[n++] = wide;
  }
}

void map_draw(struct Frame* f){
  if (!is_open) return;
  int down = beats < 10 ? (10 - beats) * (10 - beats) * 2 : 0;
  f->flats = 0;
  hud_icon(f, ICON_MAP_PAPER, 0, down, 0);
  if (down) return;
  struct Flat* sheet = &f->flat[f->flats++];
  sheet->kind = FLAT_SHEET;
  sheet->y = 0;
  sheet->fade = 0;
  if (st.region <= REGION_RING) hud_icon(f, ICON_MAP_NAME_COAST + st.region, VIEW_W / 2, 14, 0);
  hud_icon(f, ICON_MAP_COFFEE, 286, 40, 0);
  int count = fx_min(g_region.head->nthing, THINGS_MAX);
  for (int i = 0; i < count; ++i){
    struct Thing* t = &g_region.things[i];
    int s = st.thing[st.region * THINGS_MAX + i];
    if (st.stage >= 9 && t->kind == THING_STRETCH && !t->p[1])
      mark(f, ICON_MAP_DAY_0 + stretch_won(t->p[0]), t);
    if (!(s & SEEN) || (t->kind == THING_RIVAL && !rival_due(t->p[0]))) continue;
    if (t->kind == THING_STATION) mark(f, t->p[1] && !(s & 1) ? ICON_MAP_STATION_OFF : ICON_MAP_STATION, t);
    else if (t->kind == THING_FILM) mark(f, ICON_MAP_FILM, t);
    else if (t->kind == THING_PICK && !(s & 1)) mark(f, ICON_MAP_CASSETTE + (t->p[0] == 0 ? 0 : t->p[0] == 3 ? 1 : t->p[0] == 1 ? 2 : t->p[0] == 2 ? 3 : 4), t);
    else if (t->kind == THING_RIVAL) mark(f, st.rivals >> t->p[0] & 1 ? ICON_MAP_DONE : ICON_MAP_RIVAL_ODETTE + t->p[0] - 1, t);
    else if (t->kind == THING_SIGN && t->p[0] >= 1 && t->p[0] <= 5 && !thing_open(region_name(t->target))) mark(f, ICON_MAP_GATE_MESH + t->p[0] - 1, t);
  }
  draw_names(f);
  /* We: an arrow in sixteen directions, the first one up. */
  int a[3];
  int r[3];
  lie_axes(&me.car.lie, me.car.at.yaw, a, r);
  int heading = (ANGLE_QUARTER - fx_atan2(a[1], a[0])) & ANGLE_MASK;
  hud_icon(f, ICON_MAP_ARROW_0 + ((heading + 2048) >> 12 & 15), sheet_x(TO_UNITS(me.car.lie.x)), sheet_y(TO_UNITS(me.car.lie.y)), g_beats >> 4 & 3 ? 0 : 7);
  /* What we have, along the lower edge. */
  int x = 30;
  for (int i = 0; i < st.lamps; ++i, x += 13) hud_icon(f, ICON_MAP_LAMP, x, 222, me.burning >> i & 1 ? 0 : 11);
  for (int i = 0; i < st.valves; ++i, x += 13) hud_icon(f, ICON_MAP_VALVE, x + 8, 222, 0);
}
