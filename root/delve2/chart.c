/* The map in the book. It draws itself: way.c knows how far every place of the net of ways is
 * from the player, and whatever has once been a few steps away stays known.
 *
 * The page is made when the book is opened there. Every known place is stamped on a sheet of
 * bytes, those of other storeys first and then those as high as the player, and chalk goes
 * round the outside of either. Where the net goes on into what nobody has seen yet there is no
 * chalk but a few dots, so that an open end looks like one.
 *
 * In the shaft the page shows the whole of it from the side: the fold of the book is the well,
 * and the places open to the left and the right of it. */
#include "game.h"
#include "nightmare.h"
#include "chart.h"
#include "icons.h"
#include "plat.h"

struct Chart g_chart;
unsigned char* g_chart_here;

/* What is on the sheet: SHEET_* of frame.h. */
#define WIDE 288                     /* points that the map may take */
#define HIGH 196
#define FOLD 10                      /* half of what lies between the two leaves of the book */
#define MIDDLE 120                   /* row */
#define LEFT 8
#define RIGHT 312
#define SCALE_MOST 700               /* 65536ths of a point to a unit: 2.7 points a metre */
#define STEP_LEAST 40                /* units: 16 cm to the next place make a stair */
#define STOREY 640                   /* units: higher or lower than this is another floor */

static int nodes;
static int flip;                     /* north lies to the right */
static int mid_u;
static int mid_v;
static int scale;

void chart_region(void){
  nodes = fx_min(g_region.head->nnav, CHART_BYTES * 8);
  /* Do not clear, count or explore any real sheet while dreaming.
   * A blank page also keeps map navigation inside this visit. */
  if (g_harder){
    static unsigned char blank[CHART_BYTES];
    g_chart_here = blank;
    return;
  }
  g_chart_here = g_chart.known + st.region * CHART_BYTES;
  if (g_chart.nodes[st.region] == nodes) return;
  g_chart.nodes[st.region] = nodes;
  for (int i = 0; i < CHART_BYTES; ++i) g_chart_here[i] = 0;
}

static int level;                    /* the floor of the storey that is drawn bright, units */

/* The storeys that are known, from below: where the net has many places at one height. */
#define LADDER_ROOM 26               /* points that they take at the right edge, from the side */
#define STOREYS 10
#define STOREY_LEAST 26              /* places that make one */
#define METRES 64
static int storey_z[STOREYS];
static int storey_many[STOREYS];
static int storeys;
static int shown;                    /* the bright one of them */

/* Whether a place belongs on the page that is shown. The House has two: the valley, which is as
 * long as everything behind the red door together, and the rooms. */
static int on_page(int y){ return st.region != REGION_HOUSE || (y < 0) == (pl.m.y < 0); }

/* Whether nav node n has been visited and belongs on the currently shown page. */
static int known(int n){ return (g_chart_here[n >> 3] >> (n & 7) & 1) && on_page(g_region.nav[n].y); }

int chart_many(void){
  int many = 0;
  for (int i = 0; i < (nodes + 7) >> 3; ++i) for (int b = g_chart_here[i]; b; b &= b - 1) many += 1;
  return many;
}

int chart_any(void){
  for (int i = 0; i < (nodes + 7) >> 3; ++i) if (g_chart_here[i]) return 1;
  return 0;
}

/* A place of the region on the plan, to the right and down, in units. */
static void plan(int x, int y, int z, int* u, int* v){
  (void)z;
  if (flip){
    *u = y;
    *v = x;
  } else {
    *u = x;
    *v = -y;
  }
}

/* And on the page. */
static int page_x(int u){ return VIEW_W / 2 - (storeys > 1 ? LADDER_ROOM / 2 : 0) + ((u - mid_u) * scale >> 16); }

/* Convert a plan-space v coordinate (units) into a screen row on the map page. */
static int page_y(int v){ return MIDDLE + ((v - mid_v) * scale >> 16); }

/* Find the scale at which all that is known fits. A region that is longer from south to north
 * than from west to east is laid on its side, as one would turn the sheet. */
static void fit(void){
  int lo[2];
  int hi[2];
  flip = g_region.head->hi[1] - g_region.head->lo[1] > (g_region.head->hi[0] - g_region.head->lo[0]) * 5 / 4;
  lo[0] = lo[1] = 100000;
  hi[0] = hi[1] = -100000;
  for (int i = 0; i < nodes; ++i){
    int u;
    int v;
    if (!g_chart_here[i >> 3]){
      i |= 7;
      continue;
    }
    if (!known(i)) continue;
    plan(g_region.nav[i].x, g_region.nav[i].y, g_region.nav[i].z, &u, &v);
    lo[0] = fx_min(lo[0], u);
    hi[0] = fx_max(hi[0], u);
    lo[1] = fx_min(lo[1], v);
    hi[1] = fx_max(hi[1], v);
  }
  if (hi[0] < lo[0]) lo[0] = hi[0] = lo[1] = hi[1] = 0;
  mid_u = (lo[0] + hi[0]) / 2;
  mid_v = (lo[1] + hi[1]) / 2;
  scale = fx_min(SCALE_MOST, (WIDE - 8 - (storeys > 1 ? LADDER_ROOM : 0)) * 65536 / (hi[0] - lo[0] + 512));
  /* The rooms of the House fill the corners of the page, and there its name stands. */
  scale = fx_min(scale, (st.region == REGION_HOUSE ? HIGH - 38 : HIGH - 8) * 65536 / (hi[1] - lo[1] + 512));
}

/* Put one place on the sheet. over: only where this is there already. */
static void stamp(int n, int what, int over){
  struct Nav* p = &g_region.nav[n];
  int u;
  int v;
  int wide = (NAV_UNITS * scale >> 16) + 2;
  plan(p->x, p->y, p->z, &u, &v);
  int x0 = page_x(u - NAV_UNITS / 2);
  int y0 = page_y(v - NAV_UNITS / 2);
  for (int y = y0; y < y0 + wide; ++y){
    unsigned char* row = g_sheet + y * VIEW_W;
    if (y < 8 || y >= VIEW_H - 8) continue;
    for (int x = fx_max(x0, LEFT); x < fx_min(x0 + wide, RIGHT); ++x) if (!over || row[x] == over) row[x] = (unsigned char)what;
  }
}

/* Chalk round everything that is `floor`, over nothing or what lies deeper. */
static void outline(int floor, int chalk){
  for (int y = 9; y < VIEW_H - 9; ++y){
    unsigned char* row = g_sheet + y * VIEW_W;
    for (int x = LEFT + 1; x < RIGHT - 1; ++x){
      if (row[x] == floor || row[x] == chalk || (row[x] >= SHEET_FLOOR && floor >= SHEET_FLOOR)) continue;
      if (row[x - 1] != floor && row[x + 1] != floor && row[x - VIEW_W] != floor && row[x + VIEW_W] != floor) continue;
      row[x] = (unsigned char)chalk;
    }
  }
}

/* Whether one goes up or down at a place: a step to a neighbour. */
static int stair(struct Nav* v){
  for (int k = 0; k < v->nlink; ++k){
    struct NavLink* l = &g_region.links[v->link + k];
    if (l->how == LINK_WALK && fx_abs(g_region.nav[l->to].z - v->z) >= STEP_LEAST) return 1;
  }
  return 0;
}

/* Whether a nav node lies within one STOREY vertically of the active bright floor level. */
static int same_floor(struct Nav* v){ return fx_abs(v->z - level) < STOREY; }

/* Whoever walks on the ceiling is between the walls of the room whose floor is over their
 * head: the net of ways has no places up there. */
static void find_level(void){ level = pl.over && pl.zone >= 0 ? g_region.zones[pl.zone].lo[2] : player_low() >> 8; }

/* ---- Crystals, a bead each ---- */

void chart_count(void){
  if (g_harder) return;
  int have = 0;
  int all = 0;
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_CRYSTAL && t->kind != THING_CHEST) continue;
    int worth = t->kind == THING_CRYSTAL ? fx_max(t->p[0], 1) : t->p[0];
    all += worth;
    if (items[i].state == 1) have += worth;
  }
  g_chart.have[st.region] = (short)have;
  g_chart.all[st.region] = (short)all;
}

#define BEADS 15                     /* in a row */
static void beads(int region, int x, int y){
  for (int i = 0; i < g_chart.all[region]; ++i){
    int what = i < g_chart.have[region] ? SHEET_GREEN : SHEET_FAINT;
    unsigned char* at = g_sheet + (y + i / BEADS * 4) * VIEW_W + x + i % BEADS * 4;
    at[0] = at[1] = at[VIEW_W] = at[VIEW_W + 1] = (unsigned char)what;
  }
}

/* ---- The well from the side ---- */

#define STOPS 5
#define WELL_TOP 24                  /* row of the winding house's floor */
#define ROOM_WIDE 24
#define ROOM_HIGH 13
static char stop_region[STOPS] = {REGION_MINE, REGION_HALLS, REGION_SEA, REGION_WOOD, REGION_HOUSE};
static short stop_depth[STOPS] = {26, 50, 74, 74, 98};
static char stop_right[STOPS] = {0, 1, 0, 1, 0};
static char stop_x[STOPS] = {0, 0, -10, 10, 0};    /* a place on its landing, metres */
static char stop_y[STOPS] = {-10, 10, 0, 0, -10};
static char* names[CHART_REGIONS] = {"", "", "Workings", "Halls", "The Sea", "The Wood", "The House", ""};

/* So deep in metres on the page. */
static int depth_y(int metres){ return WELL_TOP + metres * 7 / 4; }

/* A line of chalk along a row or a column. */
static void chalk(int x, int y, int w, int h, int what){
  for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) g_sheet[j * VIEW_W + i] = (unsigned char)what;
}

/* 2: one has been in a place; 1: at least before its gate; 0. */
static int stop_met(int k){
  if (st.been >> stop_region[k] & 1) return 2;
  int n = way_node(M(stop_x[k]), M(stop_y[k]), M(-stop_depth[k]));
  return n >= 0 && known(n);
}

/* Stamp side-elevation shaft landings and crystal beads onto g_sheet for stops reached or approached. */
static void well_make(void){
  for (int k = 0; k < STOPS; ++k){
    int y = depth_y(stop_depth[k]);
    int right = stop_right[k];
    int x = right ? VIEW_W / 2 + FOLD : VIEW_W / 2 - FOLD - ROOM_WIDE;
    int met = stop_met(k);
    if (!met) continue;
    int line = met == 2 ? SHEET_CHALK : SHEET_DOTS;
    /* A room that opens to the well; of one that is shut nobody knows more than that. */
    chalk(x, y - ROOM_HIGH, ROOM_WIDE, 1, line);
    chalk(x, y, ROOM_WIDE, 1, line);
    chalk(right ? x + ROOM_WIDE - 1 : x, y - ROOM_HIGH, 1, ROOM_HIGH, line);
    if (met != 2) continue;
    chalk(right ? x : x + 1, y - ROOM_HIGH + 1, ROOM_WIDE - 1, ROOM_HIGH - 1, SHEET_FLOOR);
    beads(stop_region[k], right ? x + ROOM_WIDE + 8 : x - 8 - 4 * BEADS, y - 2);
  }
}

/* Overlay landing names, red shut-gate bars, and the pulsing player depth marker on the shaft side view. */
static void well_draw(struct Frame* f, int beat, int dy){
  for (int k = 0; k < STOPS; ++k){
    int met = stop_met(k);
    char* name = names[(int)stop_region[k]];
    int y = depth_y(stop_depth[k]) + dy;
    if (met == 1) hud_box(f, stop_right[k] ? VIEW_W / 2 + FOLD : VIEW_W / 2 - FOLD - 2, y - ROOM_HIGH + 2, 2, ROOM_HIGH - 3, 0x33E, 0);
    if (met == 2) hud_text(f, stop_right[k] ? VIEW_W / 2 + FOLD + ROOM_WIDE + 8 : VIEW_W / 2 - FOLD - ROOM_WIDE - 8 - hud_width(name), y - 6, name, 2);
  }
  int y = depth_y(fx_clamp(-(pl.m.z >> 16), 0, 112)) + dy;
  int glow = 5 + (beat >> 3 & 7);
  hud_box(f, VIEW_W / 2 - 4, y - 5, 9, 7, 0x5F8, glow);
  hud_box(f, VIEW_W / 2 - 1, y - 3, 3, 3, 0xFFF, 0);
}

/* ---- Storeys ---- */

/* Count the known places by metres of height, and take the fullest metre with its neighbours for
 * a storey until none is left that is worth it. */
static void storeys_find(void){
  static int many[METRES];
  int lo = 100000;
  for (int i = 0; i < METRES; ++i) many[i] = 0;
  storeys = 0;
  for (int i = 0; i < nodes; ++i) if (known(i)) lo = fx_min(lo, g_region.nav[i].z);
  for (int i = 0; i < nodes; ++i) if (known(i)) many[fx_clamp((g_region.nav[i].z - lo) >> 8, 0, METRES - 1)] += 1;
  while (storeys < STOREYS){
    int best = 0;
    for (int i = 1; i < METRES; ++i) if (many[i] > many[best]) best = i;
    if (many[best] < STOREY_LEAST) break;
    int at = storeys++;
    /* In order of height. */
    while (at > 0 && storey_z[at - 1] > lo + best * 256){
      storey_z[at] = storey_z[at - 1];
      storey_many[at] = storey_many[at - 1];
      at -= 1;
    }
    storey_z[at] = lo + best * 256;
    storey_many[at] = many[best];
    for (int i = fx_max(best - 2, 0); i < fx_min(best + 3, METRES); ++i) many[i] = 0;
  }
}

/* The storey that is nearest to a height. */
static int storey_of(int z){
  int best = 0;
  for (int i = 1; i < storeys; ++i) if (fx_abs(storey_z[i] - z) < fx_abs(storey_z[best] - z)) best = i;
  return best;
}

#define LADDER_X 304
#define LADDER_TOP 52
#define LADDER_HIGH 76

/* The row of a height on the ladder. */
static int ladder_y(int z){
  int all = fx_max(storey_z[storeys - 1] - storey_z[0], 1);
  return LADDER_TOP + LADDER_HIGH - fx_clamp((z - storey_z[0]) * LADDER_HIGH / all, 0, LADDER_HIGH);
}

/* All storeys from the side, at the edge of the page: a line for each, the longer the more there
 * is on it. */
static void ladder_make(void){
  if (storeys < 2) return;
  chalk(LADDER_X, LADDER_TOP - 2, 1, LADDER_HIGH + 5, SHEET_FAINT);
  for (int i = 0; i < storeys; ++i){
    int wide = 5 + fx_min(storey_many[i] >> 6, 13);
    chalk(LADDER_X - wide, ladder_y(storey_z[i]), wide, i == shown ? 2 : 1, i == shown ? SHEET_CHALK : SHEET_FAINT);
  }
}

/* ---- The sheet ---- */

/* Stamp, outline and mark everything for the storey that is shown. */
static void sheet_make(void){
  fill_words((unsigned*)g_sheet, 0, VIEW_W * VIEW_H / 4);
  for (int pass = 0; pass < 2; ++pass){
    for (int i = 0; i < nodes; ++i){
      if (!g_chart_here[i >> 3]){
        i |= 7;
        continue;
      }
      if (!known(i) || same_floor(&g_region.nav[i]) != pass) continue;
      stamp(i, !pass ? SHEET_DEEP : g_region.nav[i].flags & NAV_WATER ? SHEET_WATER : stair(&g_region.nav[i]) ? SHEET_STAIR : SHEET_FLOOR, 0);
    }
    if (pass){
      outline(SHEET_WATER, SHEET_CHALK);
      outline(SHEET_STAIR, SHEET_CHALK);
      outline(SHEET_FLOOR, SHEET_CHALK);
    } else outline(SHEET_DEEP, SHEET_FAINT);
  }
  /* Rub the chalk out where it goes on. */
  for (int i = 0; i < nodes; ++i){
    if (!known(i)) continue;
    struct Nav* v = &g_region.nav[i];
    if (!same_floor(v)) continue;
    for (int k = 0; k < v->nlink; ++k){
      int to = g_region.links[v->link + k].to;
      if (to < nodes && !known(to)) stamp(to, SHEET_DOTS, SHEET_CHALK);
    }
  }
  if (g_chart.all[st.region]) beads(st.region, RIGHT - 14 - 4 * BEADS, VIEW_H - 18 - g_chart.all[st.region] / BEADS * 4);
  ladder_make();
}

void chart_make(void){
  if (!g_sheet) return;
  g_chart.opened = 1;
  chart_count();
  storeys = 0;
  if (st.region == REGION_SHAFT){
    fill_words((unsigned*)g_sheet, 0, VIEW_W * VIEW_H / 4);
    well_make();
    return;
  }
  storeys_find();
  fit();
  find_level();
  shown = storey_of(level);
  sheet_make();
}

int chart_storey(int by){
  if (shown + by < 0 || shown + by >= storeys) return 0;
  shown += by;
  level = storey_z[shown] + 40;
  sheet_make();
  return 1;
}

/* A gate that is shut and that one has stood before: a red bar across the way. */
static void gates_mark(struct Frame* f, int dy){
  for (int i = 0; i < g_region.head->nportal; ++i){
    struct Portal* p = &g_region.portals[i];
    int u;
    int v;
    if (p->door < 0 || p->twin < i || !g_shut[p->door]) continue;
    int x = (p->lo[0] + p->hi[0]) / 2;
    int y = (p->lo[1] + p->hi[1]) / 2;
    if (!on_page(y)) continue;
    int n = way_node(x << 8, y << 8, p->lo[2] << 8);
    if (n < 0) continue;
    int met = known(n);
    struct Nav* near = &g_region.nav[n];
    for (int k = 0; k < near->nlink && !met; ++k) met = known(g_region.links[near->link + k].to);
    if (!met) continue;
    plan(x, y, p->lo[2], &u, &v);
    int wide = fx_clamp((p->hi[0] - p->lo[0]) * scale >> 16, 1, 9);
    int high = fx_clamp((p->hi[1] - p->lo[1]) * scale >> 16, 1, 9);
    if (flip){
      int other = wide;
      wide = high;
      high = other;
    }
    wide += 2;
    high += 2;
    hud_box(f, page_x(u) - wide / 2, page_y(v) - high / 2 + dy, wide, high, 0x33E, same_floor(near) ? 0 : 9);
  }
}

/* Where one is and which way one looks; it breathes, for the eye to find it. */
static void self_mark(struct Frame* f, int beat, int dy){
  int u;
  int v;
  plan(pl.m.x >> 8, pl.m.y >> 8, player_low() >> 8, &u, &v);
  int x = page_x(u);
  int y = page_y(v) + dy;
  int ring = 3 + (beat >> 3 & 7);
  int fade = 4 + (beat >> 3 & 7) * 3 / 2;
  hud_box(f, x - ring, y - ring, 2 * ring + 1, 1, 0x5F8, fade);
  hud_box(f, x - ring, y + ring, 2 * ring + 1, 1, 0x5F8, fade);
  hud_box(f, x - ring, y - ring + 1, 1, 2 * ring - 1, 0x5F8, fade);
  hud_box(f, x + ring, y - ring + 1, 1, 2 * ring - 1, 0x5F8, fade);
  hud_box(f, x - 1, y - 1, 3, 3, 0xFFF, 0);
  int c = fx_cos(pl.yaw);
  int s = fx_sin(pl.yaw);
  for (int k = 2; k < 7; ++k) hud_box(f, x + (k * (flip ? s : c) + 8192 >> 14), y + (k * (flip ? c : -s) + 8192 >> 14), 1, 1, 0xFFF, 0);
}

void chart_draw(struct Frame* f, int beat, int dy){
  hud_sheet(f, dy);
  if (st.region == REGION_SHAFT){
    well_draw(f, beat, dy);
    return;
  }
  gates_mark(f, dy);
  hud_text(f, 20, 28 + dy, names[st.region], 3);
  for (int i = 0; i < g_region.head->nthing && i < THINGS_MAX; ++i){
    struct Thing* t = &g_region.things[i];
    int u;
    int v;
    if (t->kind != THING_BED && t->kind != THING_EXIT) continue;
    int n = way_node(FROM_UNITS(t->x), FROM_UNITS(t->y), FROM_UNITS(t->z));
    if (n < 0 || !known(n) || (t->kind == THING_BED && t->p[1] < 0)) continue;
    plan(t->x, t->y, t->z, &u, &v);
    int x = page_x(u);
    int y = page_y(v) + dy;
    int fade = fx_abs(t->z - level) < STOREY ? 0 : 9;
    if (t->kind == THING_BED) hud_icon(f, ICON_BED, x, y, fade);
    else {
      /* An arch that leads out of here. */
      hud_box(f, x - 3, y - 4, 7, 2, 0x6CF, fade);
      hud_box(f, x - 3, y - 2, 2, 6, 0x6CF, fade);
      hud_box(f, x + 2, y - 2, 2, 6, 0x6CF, fade);
    }
  }
  self_mark(f, beat, dy);
  if (storeys < 2) return;
  /* Where one stands on the ladder, and that there is more above and below what is shown. */
  hud_box(f, LADDER_X + 3, ladder_y(player_low() >> 8) - 1 + dy, 3, 3, beat >> 4 & 1 ? 0xFFF : 0x5F8, 0);
  if (shown < storeys - 1) hud_icon(f, ICON_ARROW_U, LADDER_X - 6, LADDER_TOP - 12 + dy, 4);
  if (shown > 0) hud_icon(f, ICON_ARROW_D, LADDER_X - 6, LADDER_TOP + LADDER_HIGH + 13 + dy, 4);
}
