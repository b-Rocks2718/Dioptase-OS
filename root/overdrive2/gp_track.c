/* A closed track (gp.h). Its file is that of a region like any other; things of the kind `follow` say which edges make the
 * lap and in which order (tools/kit/race.py). From them the lap becomes a row of steps of four metres, all in the direction
 * of the race, so that nobody who races has to think about junctions or about roads that run the other way. For places on
 * roads beside the lap, the short cuts, what is counted is how far one has got from where they leave it to where they come
 * back, stretched to what the lap needs for the same: so nobody jumps over anybody at a junction. */
#include "../crt/string.h"
#include "gp.h"
#include "night.h"
#include "thing.h"
#include "things.h"
#include "traffic.h"
#include "rival.h"
#include "film.h"
#include "radio.h"
#include "save.h"
#include "plat.h"

struct Track g_tracks[TRACKS] = {
  {"gp_corniche", "Corniche", 3, HOUR_DAY, MUSIC_GP_LAMP, REGION_COAST, NULL, 0},
  {"gp_harbour", "Harbour Lights", 3, HOUR_NIGHT, MUSIC_GP_LAMP, REGION_HARBOUR, "CONTAINER", 0},
  {"gp_mile", "Neon Mile", 3, HOUR_BLUE, MUSIC_GP_LAMP, REGION_CITY, NULL, 0},
  {"gp_salt", "Salt Flat Sprint", 3, HOUR_DAWN, MUSIC_GP_LAMP, REGION_FLATS, "TANK TRUCK", 0},
  {"gp_signal", "Signal Street", 3, HOUR_NIGHT, MUSIC_GP_NEON, REGION_CITY, "TRAM", 0},
  {"gp_docks", "Upside Down Docks", 3, HOUR_DUSK, MUSIC_GP_NEON, REGION_COAST, "CONTAINER", 0},
  {"gp_ferry", "Ferry Hop", 3, HOUR_DAY, MUSIC_GP_NEON, REGION_COAST, NULL, 0},
  {"gp_rain", "Rain Ring", 3, HOUR_RAIN, MUSIC_GP_NEON, REGION_CITY, "CROSSING", 0},
  {"gp_eleven", "Eleven Bends", 3, HOUR_SNOW, MUSIC_GP_SNOW, REGION_PASS, "SNOWPLOUGH", 12},
  {"gp_gondola", "Gondola", 3, HOUR_DAY, MUSIC_GP_SNOW, REGION_PASS, NULL, 0},
  {"gp_hotel", "Grand Hotel", 3, HOUR_DUSK, MUSIC_GP_SNOW, REGION_PASS, NULL, 0},
  {"gp_ice", "Ice Tunnel", 3, HOUR_BLUE, MUSIC_GP_SNOW, REGION_PASS, "ICICLE", 0},
  {"gp_drowned", "Drowned Road", 3, HOUR_DEAD, MUSIC_GP_MIDNIGHT, REGION_TIDE, NULL, 0},
  {"gp_pipes", "Pipe Works", 3, HOUR_NIGHT, MUSIC_GP_MIDNIGHT, REGION_HARBOUR, "SHUTTER", 0},
  {"gp_spiral", "Lighthouse Spiral", 3, HOUR_DUSK, MUSIC_GP_MIDNIGHT, REGION_COAST, "WAVE", 0},
  {"gp_night", "The Whole Night", 1, HOUR_STARS, MUSIC_GP_MIDNIGHT, REGION_FLATS, "TRAM", 0},
  {"gp_test", "Cape Round", 3, HOUR_DAY, MUSIC_GP_LAMP, REGION_COAST, NULL, 0}
};

struct Lap g_lap;
struct Step g_steps[STEPS_MAX];

/* What is known of every edge of the track. */
struct Way {
  char branch;                       /* 0 on the lap, else the number of the short cut; -1: neither */
  char back;                         /* the race runs against it */
  int from;                          /* where its beginning (as one races) is along the lap, 16.16 m from the first step, */
  int long_;                         /* and how much of the lap it stands for */
  int next;                          /* on the lap: the edge after it, */
  int keep_lo;                       /* and from where to where, 16.16 m right of the middle, one gets there at its end */
  int keep_hi;
};
static struct Way ways[EDGES_MAX];

int lap_wrap(int at){
  while (at < 0) at += g_lap.length;
  while (at >= g_lap.length) at -= g_lap.length;
  return at;
}

struct Step* lap_step(int at){ return &g_steps[lap_wrap(at + g_lap.line) / M(STEP_M)]; }

void lap_spot(struct Spot* s, int at, int side){
  int raw = lap_wrap(at + g_lap.line);
  struct Step* step = &g_steps[raw / M(STEP_M)];
  struct Way* w = &ways[step->edge];
  int along = raw - w->from;
  s->edge = step->edge;
  s->along = step->back ? edge_length(step->edge) - along : along;
  s->across = step->back ? -side : side;
  s->over = 0;
  s->yaw = step->back ? ANGLE_HALF : 0;
}

int lap_of(struct Spot* s, int* branch){
  struct Way* w = &ways[s->edge];
  *branch = w->branch;
  if (w->branch < 0) return -1;
  int length = edge_length(s->edge);
  int along = fx_clamp(w->back ? length - s->along : s->along, 0, length);
  /* A short cut counts for as much of the lap as it saves one from driving. */
  if (w->branch) along = fx_mul(fx_div(along, length), w->long_);
  return lap_wrap(w->from + along - g_lap.line);
}

int lap_back(struct Spot* s){ return ways[s->edge].branch < 0 ? fx_cos(s->yaw) < 0 : ways[s->edge].back; }

int lap_side(struct Spot* s){ return lap_back(s) ? -s->across : s->across; }

int lap_keep(int at, int side){
  int raw = lap_wrap(at + g_lap.line);
  struct Way* w = &ways[g_steps[raw / M(STEP_M)].edge];
  if (w->from + w->long_ - raw > M(70)) return side;
  return fx_clamp(side, w->keep_lo, w->keep_hi);
}

/* ---- Opening ---- */

/* The edge to which somebody gets who drives off the end of another one at this side of the road, and whether the way
 * goes on against its direction. */
static int leads(int edge, int back, int side, int* turned){
  struct Spot s;
  s.edge = edge;
  s.along = back ? -M(1) / 4 : edge_length(edge) + M(1) / 4;
  s.across = back ? -side : side;
  s.over = 0;
  s.yaw = back ? ANGLE_HALF : 0;
  if (road_cross(&s) < 1) return NONE;
  *turned = fx_cos(s.yaw) < 0;
  return s.edge;
}

/* From where to where on the road, at the end of a leg, one stays on the lap. */
static void keep(struct Way* w, int edge){
  struct Step* last = &g_steps[(w->from + w->long_) / M(STEP_M) - 1];
  int turned;
  int lo = 0, hi = 0, best = 0;
  int left = -CM(last->left), right = CM(last->right);
  w->keep_lo = left;
  w->keep_hi = right;
  /* The widest piece from which the link leads to the next leg. */
  for (int side = left + CM(20); side < right; side += CM(50)){
    if (leads(edge, w->back, side, &turned) != w->next){ lo = side + CM(50); continue; }
    if (!best) lo = fx_min(lo, side);
    hi = side;
    if (hi - lo >= best){
      best = fx_max(hi - lo, 1);
      w->keep_lo = lo + CM(130);
      w->keep_hi = hi - CM(130);
    }
  }
  if (w->keep_lo > w->keep_hi) w->keep_lo = w->keep_hi = (w->keep_lo + w->keep_hi) / 2;
}

/* The legs one after the other. */
static int gather_steps(void){
  int legs = 0;
  int first = NONE, last = NONE;
  g_lap.steps = 0;
  for (int order = 1; order < 100; ++order){
    struct Thing* t = NULL;
    for (int i = 0; i < g_region.head->nthing && !t; ++i)
      if (g_region.things[i].kind == THING_FOLLOW && g_region.things[i].p[0] == order) t = &g_region.things[i];
    if (!t) break;
    struct Edge* e = &g_region.edges[t->edge];
    struct Way* w = &ways[t->edge];
    int back = t->p[1];
    if (g_lap.steps + e->count > STEPS_MAX) return -1;
    w->branch = 0;
    w->back = (char)back;
    w->from = M(g_lap.steps * STEP_M);
    w->long_ = edge_length(t->edge);
    if (last >= 0) ways[last].next = t->edge;
    else first = t->edge;
    last = t->edge;
    int scale = e->flags & EDGE_WIDE ? WIDE_PER_M : UNITS_PER_M;
    for (int i = 0; i < e->count - 1; ++i){
      struct Step* s = &g_steps[g_lap.steps++];
      int k = e->first + (back ? e->count - 1 - i : i);
      struct Sample* p = &g_region.samples[k];
      int left = fx_min(p->left * 100 / scale, 30000), right = fx_min(p->right * 100 / scale, 30000);
      s->sample = k;
      s->edge = t->edge;
      s->back = (short)back;
      s->bend = (short)(back ? -p->bend : p->bend);
      s->left = (short)(back ? right : left);
      s->right = (short)(back ? left : right);
      s->ground = p->ground;
      s->fall = (unsigned char)(p->ground == GROUND_NOTHING || p->side_left == SIDE_DROP || p->side_left == SIDE_WATER || p->side_right == SIDE_DROP || p->side_right == SIDE_WATER);
      s->line = 0;
    }
    ++legs;
  }
  if (!legs || g_lap.steps < 50) return -1;
  ways[last].next = first;
  g_lap.length = M(g_lap.steps * STEP_M);
  return 0;
}

/* Where a good driver is: outside before a bend, inside in its middle, outside after it. That is what the difference of a
 * short and a long mean of the bends says. */
static void gather_line(void){
  int n = g_lap.steps;
  int near = 0, wide = 0;
  static short raw[STEPS_MAX];
  for (int i = -7; i <= 7; ++i) near += g_steps[(i + n) % n].bend;
  for (int i = -30; i <= 30; ++i) wide += g_steps[(i + n) % n].bend;
  for (int i = 0; i < n; ++i){
    raw[i] = (short)fx_clamp((near / 15 - wide / 61) * 5, -3000, 3000);
    near += g_steps[(i + 8) % n].bend - g_steps[(i - 7 + n) % n].bend;
    wide += g_steps[(i + 31) % n].bend - g_steps[(i - 30 + n) % n].bend;
  }
  for (int i = 0; i < n; ++i){
    int sum = 0;
    struct Step* s = &g_steps[i];
    for (int k = -4; k <= 4; ++k) sum += raw[(i + k + n) % n];
    s->line = (short)fx_clamp(sum / 9, -fx_max(s->left - 190, 0), fx_max(s->right - 190, 0));
  }
}

/* Follow a road that leaves the lap until it is back on it, and give what it is worth to every edge of it. */
static void gather_cut(struct Thing* t, int number){
  struct Cut* c = &g_lap.cut[number - 1];
  int edge = t->p[0] - 1;
  int hops[8];
  char backs[8];
  int n = 0, whole = 0, turned = 0;
  struct Way* w = &ways[t->edge];
  if (edge < 0 || edge >= g_region.head->nedge || w->branch) return;
  /* On which side of the road, and does it begin with its beginning? */
  int lo = 0, hi = 0, found = 0;
  struct Step* last = &g_steps[(w->from + w->long_) / M(STEP_M) - 1];
  for (int side = -CM(last->left); side < CM(last->right); side += CM(50)){
    int at;
    if (leads(t->edge, w->back, side, &at) != edge) continue;
    if (!found) lo = side;
    hi = side;
    found = 1;
    turned = at;
  }
  if (!found) return;
  while (n < 8 && ways[edge].branch < 0){
    hops[n] = edge;
    backs[n++] = (char)turned;
    whole += edge_length(edge);
    int next = leads(edge, turned, 0, &turned);
    if (next < 0) return;
    edge = next;
  }
  if (ways[edge].branch) return;
  c->edge = hops[0];
  c->side = (lo + hi) / 2;
  c->from = lap_wrap(w->from + w->long_ - g_lap.line);
  c->to = lap_wrap(ways[edge].from - g_lap.line);
  c->often = t->p[1];
  c->push = t->p[2];
  int saves = lap_wrap(c->to - c->from);
  int gone = 0;
  for (int i = 0; i < n; ++i){
    struct Way* v = &ways[hops[i]];
    int part = fx_mul(fx_div(edge_length(hops[i]), whole), saves);
    v->branch = (char)number;
    v->back = backs[i];
    v->from = lap_wrap(w->from + w->long_ + gone);
    v->long_ = part;
    v->next = NONE;
    gone += part;
  }
  g_lap.cuts = number;
}

/* The plan: as large as it can be in its corner. */
static void gather_plan(void){
  int lo_x = 0x7FFFFFFF, lo_y = 0x7FFFFFFF, hi_x = -0x7FFFFFFF, hi_y = -0x7FFFFFFF;
  for (int i = 0; i < g_lap.steps; i += 4){
    struct Sample* p = &g_region.samples[g_steps[i].sample];
    lo_x = fx_min(lo_x, p->x);
    lo_y = fx_min(lo_y, p->y);
    hi_x = fx_max(hi_x, p->x);
    hi_y = fx_max(hi_y, p->y);
  }
  g_lap.map_x = (lo_x + hi_x) / 2;
  g_lap.map_y = (lo_y + hi_y) / 2;
  g_lap.map_scale = fx_max(fx_max((hi_x - lo_x) / PLAN_W, (hi_y - lo_y) / PLAN_H), 1);
  g_lap.map_step = fx_max(g_lap.steps / 72, 1);
}

void lap_plan(int wx, int wy, int* x, int* y){
  *x = ((wx >> 8) - g_lap.map_x) / g_lap.map_scale;
  *y = (g_lap.map_y - (wy >> 8)) / g_lap.map_scale;
}

int track_open(int track){
  char path[64];
  char* s = "/overdrive2/data/";
  int n = 0;
  g_lap.ready = 0;
  while (*s) path[n++] = *s++;
  s = g_tracks[track].file;
  while (*s) path[n++] = *s++;
  s = ".road";
  while (*s) path[n++] = *s++;
  path[n] = 0;
  if (region_take(path)) return -1;
  for (int i = 0; i < EDGES_MAX; ++i){
    ways[i].branch = -1;
    ways[i].back = 0;
  }
  g_lap.track = track;
  g_lap.line = g_lap.cuts = 0;
  if (g_region.head->nedge > EDGES_MAX || gather_steps()){
    int args[1];
    args[0] = (int)path;
    plat_log("overdrive2: %s has no lap: things of the kind follow, 1, 2 ..., make it\n", args);
    return -1;
  }
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = &g_region.things[i];
    int branch;
    if (t->kind != THING_GRID || t->edge < 0) continue;
    struct Spot at;
    thing_spot(i, &at);
    g_lap.line = fx_max(lap_of(&at, &branch), 0);
  }
  gather_line();
  gather_plan();
  int cuts = 0;
  for (int i = 0; i < g_region.head->nthing && cuts < CUTS_MAX; ++i)
    if (g_region.things[i].kind == THING_CUT) gather_cut(&g_region.things[i], ++cuts);
  for (int i = 0; i < g_region.head->nedge; ++i) if (!ways[i].branch) keep(&ways[i], i);
  /* Nothing of the night is about here, and the car can do everything it learns in it. */
  int paint = st.paint;
  save_new();
  st.region = g_tracks[track].region;
  st.parts = PART_SHUNT | PART_MAGNETS | PART_SKIRT | PART_WING;
  st.paint = paint;
  for (int i = 0; i < 8; ++i) st.keys[i] = 3;
  sparks_clear();
  for (int i = 0; i < 256; ++i) g_style[i] = 16;
  for (int i = 0; i < 128; ++i) g_hidden[i] = 0;
  things_open();
  film_open();
  traffic_clear(0);
  g_rival.who = 0;
  for (int i = 0; i < HUM_COUNT; ++i) audio_hum(i, 0);
  hour_of(&g_hour, g_tracks[track].hour);
  g_lap.ready = 1;
  return 0;
}
