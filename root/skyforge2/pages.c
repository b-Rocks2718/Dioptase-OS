/* How the pages look (menu.h, pages.h). The land behind them is drawn by the game; here panes of glass, lettering and
 * signs are laid over it, a map is painted, and planes are put before the eye. Everything moves in with a purpose: panes
 * unfold, the light behind a chosen row glides to it, numbers count, a medal falls into its place. */
#include "pages.h"
#include "ui.h"
#include "blast.h"
#include "hangar.h"
#include "hud.h"
#include "land_load.h"
#include "mission.h"
#include "save.h"
#include "photo.h"
#include "plat.h"
#include "spark.h"
#include "figures.h"
#include "figure_format.h"
#include "course.h"

int day_wave_num(void);
int day_last_rank(void);

/* Pixels of the shared sheet beyond the race's own map (hud.c). */
#define SHEET_LAND 4096
#define SHEET_COURSE 16384
#define PHOTO_LAND (PHOTO_SLOTS - 2)
#define PHOTO_COURSE (PHOTO_SLOTS - 3)

#define ALL_CUT (GLASS_TL | GLASS_TR | GLASS_BR | GLASS_BL)
#define PAGE_CUT (GLASS_TL | GLASS_BR | GLASS_CUT(8) | GLASS_DEEP)

static char* front_names[6] = {"EMERALD BASIN", "THE CITADEL", "THE SHALLOWS", "THE CALDERA", "CRYO SPIRES", "THE TAKEN LAND"};
static char* arm_names[ARMS] = {"MISSILES", "BOMBS", "SWARM", "LANCE", "TORPEDO"};
static char* arm_words[ARMS] = {"LOCK, FIRE, FORGET", "A CRATER BELOW US", "EIGHT AT FOUR TARGETS", "A RAY THAT MELTS", "TEARS A TRENCH"};
static short arm_icons[ARMS] = {ICON_ARM_MISSILES, ICON_ARM_BOMBS, ICON_ARM_SWARM, ICON_ARM_LANCE, ICON_ARM_TORPEDO};
static char* medal_names[5] = {"", "WON", "BRONZE", "SILVER", "GOLD"};
static short medal_inks[5] = {UI_SOFT, UI_CYAN, 0x5AF, UI_WHITE, UI_GOAL};
static char* skills[3] = {"EASY", "NORMAL", "HARD"};
static char* classes[3] = {"LIGHT", "OPEN", "ACE"};

/* ---- Common things ---- */

/* The light behind the chosen row runs after the choice. `where` tells pages and lists apart. */
static int glide(int where, int y){
  static int was, at, seen;
  if (where != was || g_beats - seen > 12) at = y * 16;
  was = where;
  for (int n = fx_min(g_beats - seen, 12); n > 0; --n) at += (y * 16 - at) / 3 + (y * 16 > at) - (y * 16 < at);
  if (fx_abs(at - y * 16) < 8) at = y * 16;
  seen = g_beats;
  return at >> 4;
}

/* A chosen row: a lit pane, a pointer that breathes. A locked choice shakes its head. */
static int row_light(struct Frame* f, int where, int x, int y, int w, int h){
  int shake = pg.refused ? (pg.refused & 2) * 2 - 2 : 0;
  y = glide(where, y);
  ui_pane(f, x + shake, y, w, h, GLASS_TL | GLASS_BR | GLASS_CUT(5) | (pg.refused ? GLASS_RED : GLASS_LIT), pg.refused ? UI_FOE : UI_CYAN);
  hud_tinted(f, ICON_POINTER, x + 5 + (fx_sin(g_beats * 900) >> 13), y + h / 2 - 4, UI_WHITE, 0);
  return shake;
}

/* A key and a word at the foot of a page, from the right to the left; returns the new right end. */
static int hint(struct Frame* f, int right, int cap, char* word){
  int x = right - hud_width(ICON_SMALL, word);
  hud_text(f, ICON_SMALL, x, 221, word, UI_SOFT, 0);
  x -= icon_width(cap) + 4;
  hud_icon(f, cap, x, 216, 0);
  return x - 10;
}

/* A headline, between two arrows where the keys to the sides lead to another page of the kind (`arrows`). */
static void headline(struct Frame* f, char* text, int arrows, int ink){
  int slide = 256 - ui_ease(pg.beats, 14), nudge = g_beats >> 4 & 1;
  int face = hud_width(ICON_NAME, text) > 270 ? ICON_HEAD : ICON_NAME, w = hud_width(face, text);
  ui_pane(f, 0, 6 - (slide >> 3), VIEW_W, 28, GLASS_DEEP, 0);
  hud_box(f, 0, 33 - (slide >> 3), VIEW_W, 1, UI_CYAN, 0);
  int x = 160 - w / 2 + (slide >> 1);
  hud_text(f, face, x, (face == ICON_NAME ? 10 : 14) - (slide >> 3), text, ink, 0);
  if (!arrows || slide) return;
  hud_tinted(f, ICON_ARROW_LEFT, x - 18 - nudge, 16, UI_GOAL, 0);
  hud_tinted(f, ICON_ARROW_RIGHT, x + w + 10 + nudge, 16, UI_GOAL, 0);
}

/* A list of rows in the middle face, the chosen one lit. */
static void rows_draw(struct Frame* f, int x, int y, int w, int step, char** text, int n){
  int from = pg.beats - UNFOLD_BEATS;
  row_light(f, pg.page * 8, x, y + pg.at * step, w, step - 1);
  for (int i = 0; i < n; ++i) if (from > i * 2) hud_text(f, ICON_HEAD, x + 18, y + (step - 13) / 2 + i * step, text[i], i == pg.at ? UI_WHITE : UI_SOFT, 0);
}

/* How something is got that is still locked, round a middle. */
static void how_draw(struct Frame* f, int x, int y, char* text){
  int w = hud_width(ICON_SMALL, text);
  ui_pane(f, x - w / 2 - 18, y, w + 26, 15, GLASS_TL | GLASS_BR | GLASS_CUT(5), UI_GOAL);
  hud_tinted(f, ICON_SIGN_LOCKED, x - w / 2 - 13, y + 3, UI_GOAL, 0);
  hud_text(f, ICON_SMALL, x - w / 2, y + 4, text, UI_WHITE, 0);
}

/* A line of quiet words on glass, from the left. */
static void note(struct Frame* f, int x, int y, char* text){
  ui_pane(f, x, y, hud_width(ICON_SMALL, text) + 13, 13, GLASS_TL | GLASS_BR | GLASS_CUT(5), 0);
  hud_text(f, ICON_SMALL, x + 6, y + 3, text, UI_PALE, 0);
}

/* The weapon that a row shows: the one on board, or one that is only looked at. */
static int arm_shown(int slot, int here){ return here && pg.looks != NONE ? pg.looks : st.arm[slot]; }

/* What is to be said about it: what it does, or which mission brings it. */
static void arm_note(struct Frame* f, int slot, int x, int y){
  int arm = arm_shown(slot, 1), m = 1;
  if (weapon_open(arm)){
    note(f, x, y, weapon_needed(slot) ? "NEEDED FOR THIS MISSION" : arm_words[arm]);
    return;
  }
  char text[24];
  while (m < MISSIONS && mission_prize(m) != 16 + arm) ++m;
  number_text(words_text(text, "WIN MISSION "), m);
  how_draw(f, x + 18 + hud_width(ICON_SMALL, text) / 2, y - 1, text);
}

/* The medal of a mission, an empty place if it is open and not won, a lock if it is not open. */
static void gem(struct Frame* f, int x, int y, int medal, int open){
  if (open || medal) hud_icon(f, ICON_GEM_NONE + medal, x, y, 0);
  else hud_tinted(f, ICON_SIGN_LOCKED, x, y, UI_DULL, 0);
}

/* ---- Things before the eye ---- */

/* We look at what stands there from a little above: its up leans towards us by this much. */
#define TILT_SIN 5063                /* of 18 degrees, 2.14 */
#define TILT_COS 15582
/* Leans a direction in the eye's axes (right, up, ahead) towards us. */
static void tilt(int* v){
  int y = (v[1] * TILT_COS + v[2] * TILT_SIN) >> 14;
  v[2] = (v[2] * TILT_COS - v[1] * TILT_SIN) >> 14;
  v[1] = y;
}

/* A figure in front of the camera: u to the right, v up, d ahead of the eye, in hundredths of a metre; turned about its own
 * axes: yaw 0 flies away from us. It is made so small or large that it reaches `reach` hundredths of a metre. */
static struct FigureDraw* pose(struct Frame* f, int fig, int movement, int u, int v, int d, int reach, int yaw, int pitch, int roll){
  struct Camera* c = &f->cam;
  struct FigHeader* h = figure_file(fig);
  if (!h) return NULL;
  int place[3];
  int* p = &c->x;
  for (int i = 0; i < 3; ++i) place[i] = p[i] + BYDIR(CM(u), c->right[i]) + BYDIR(CM(v), c->up[i]) + BYDIR(CM(d), c->ahead[i]);
  struct FigureDraw* t = figure_add(f, fig, movement, place[0], place[1], place[2]);
  /* The body's axes in the eye's: right, up, ahead. */
  int cy = fx_cos(yaw), sy = fx_sin(yaw), cp = fx_cos(pitch), sp = fx_sin(pitch), cr = fx_cos(roll), sr = fx_sin(roll);
  int a[3], r[3], o[3], up[3];
  a[0] = sy * cp >> 14;
  a[1] = sp;
  a[2] = cy * cp >> 14;
  r[0] = cy;
  r[1] = 0;
  r[2] = -sy;
  up[0] = -(sy * sp >> 14);
  up[1] = cp;
  up[2] = -(cy * sp >> 14);
  for (int i = 0; i < 3; ++i){
    o[i] = (up[i] * cr + r[i] * sr) >> 14;
    r[i] = (r[i] * cr - up[i] * sr) >> 14;
  }
  tilt(a);
  tilt(r);
  tilt(o);
  for (int i = 0; i < 3; ++i){
    t->ahead[i] = (short)((c->right[i] * a[0] + c->up[i] * a[1] + c->ahead[i] * a[2]) >> 14);
    t->right[i] = (short)((c->right[i] * r[0] + c->up[i] * r[1] + c->ahead[i] * r[2]) >> 14);
    t->up[i] = (short)((c->right[i] * o[0] + c->up[i] * o[1] + c->ahead[i] * o[2]) >> 14);
  }
  if (reach){
    t->scale = (short)fx_clamp(reach * 256 * 256 / 100 / fx_max(h->reach, 1), 4, 4000);
    /* What stands on the ground begins at its feet, what flies has its origin inside: bring its middle before us. */
    int half = (h->org[2] + h->height / 2) * t->scale;
    t->x -= BYDIR(half, t->up[0]);
    t->y -= BYDIR(half, t->up[1]);
    t->z -= BYDIR(half, t->up[2]);
  }
  t->casts = 0;
  t->look = LOOK_NEAR;
  return t;
}

/* Rings of light on which something stands, and rays that rise from their edge. */
static void pad(struct Frame* f, int u, int v, int d, int wide, int ink){
  struct Camera* c = &f->cam;
  int* p = &c->x;
  int last[2][3];
  for (int k = 0; k <= 24; ++k){
    int cs = fx_cos(k * 2731), sn = fx_sin(k * 2731);
    for (int ring = 0; ring < 2; ++ring){
      int w = ring ? wide * 5 / 8 : wide, at[3], on[3];
      on[0] = cs;
      on[1] = 0;
      on[2] = sn;
      tilt(on);
      for (int i = 0; i < 3; ++i) at[i] = p[i] + BYDIR(CM(u) + BYDIR(CM(w), on[0]), c->right[i]) + BYDIR(CM(v) + BYDIR(CM(w), on[1]), c->up[i]) + BYDIR(CM(d) + BYDIR(CM(w), on[2]), c->ahead[i]);
      /* The outer ring has gaps that run round. */
      if (k && (ring || (k + (g_beats >> 3)) % 6)) stroke_add(f, last[ring], at, ring ? 10 : 20, ring ? 10 : 20, ink, STROKE_LIGHT | STROKE_OVER);
      if (!ring && k < 24 && k % 4 == (g_beats >> 4) % 4){
        int top[3];
        for (int i = 0; i < 3; ++i) top[i] = at[i] + BYDIR(CM(wide / 3), c->up[i]);
        stroke_add(f, at, top, 8, 0, ink, STROKE_LIGHT | STROKE_OVER);
      }
      for (int i = 0; i < 3; ++i) last[ring][i] = at[i];
    }
  }
}

/* A plane of ours with its engines alight. */
static void plane(struct Frame* f, int fig, int u, int v, int d, int reach, int yaw, int pitch, int roll, int paint, int burns){
  int anim = roll > DEGREES(4) ? BIRD_BANK_R : roll < -DEGREES(4) ? BIRD_BANK_L : BIRD_GLIDE;
  struct FigureDraw* t = pose(f, fig, figure_first(fig, BIRD_GLIDE), u, v, d, reach, yaw, pitch, roll);
  if (!t) return;
  t->pose2 = (short)figure_first(fig, anim);
  t->mix = (short)fx_min(fx_abs(roll) >> 5, 128);
  t->paint = (short)paint;
  t->shine = 256;
  if (burns) fx_jet(f, t, burns > 1);
}

/* ---- The map of the war ---- */

#define MAP_SIDE 104
#define MAP_X 6
#define MAP_Y 124
#define MAP_ROWS 6                   /* painted with every picture */
#define MAP_STEP HEIGHT(50)          /* between two lines of equal height */
static int map_done;                 /* rows that are painted; what the map shows depends on what has been won */
static int map_state = NONE;

/* The land as a hologram: heights as light from the upper left, lines of equal height, the sea dark and even. */
static void map_row(int j){
  unsigned short* row = g_sheet + SHEET_LAND + j * MAP_SIDE;
  int cell = LAND_SIZE / MAP_SIDE, cy = LAND_LAST - (j * LAND_SIZE + LAND_SIZE / 2) / MAP_SIDE;
  for (int i = 0; i < MAP_SIDE; ++i){
    int cx = (i * LAND_SIZE + LAND_SIZE / 2) / MAP_SIDE;
    int at = land_at(cx, cy), z = g_ground[at], step = z / MAP_STEP;
    int slope = z - g_ground[land_at(cx + cell / 2, cy - cell / 2)];
    int light = fx_clamp(5 + (z - g_sea) / HEIGHT(34) + slope / HEIGHT(9), 2, 12);
    int line = step != g_ground[land_at(cx + cell, cy)] / MAP_STEP || step != g_ground[land_at(cx, cy - cell)] / MAP_STEP;
    if (g_water[at] > HEIGHT(1)) row[i] = (unsigned short)((i + j) & 1 ? 0x521 : 0x632);
    else {
      if (line) light = fx_min(light + 3, 15);
      row[i] = (unsigned short)(fx_min(light + 1, 15) << 8 | (light * 3 >> 2) << 4 | light >> 2);
    }
  }
}

/* Where a mission lies on the map. */
static void map_spot(int m, int* x, int* y){
  *x = MAP_X + g_missions[m].x * MAP_SIDE / 8192;
  *y = MAP_Y + MAP_SIDE - 1 - g_missions[m].y * MAP_SIDE / 8192;
}

/* The map on the left of the page of the war: painted a few rows a picture and uncovered from above, then the cross and
 * a sign for every mission. */
static void map_draw(struct Frame* f){
  if (!g_sheet) return;
  if (map_state == NONE){
    map_state = 0;
    map_done = 0;
  }
  if (map_done < MAP_SIDE){
    for (int n = 0; n < MAP_ROWS && map_done < MAP_SIDE; ++n) map_row(map_done++);
    photo_set(PHOTO_LAND, g_sheet + SHEET_LAND, MAP_SIDE, map_done);
  }
  int seen = fx_min(map_done, pg.beats * 6);
  hud_box(f, MAP_X - 1, MAP_Y - 1, MAP_SIDE + 2, MAP_SIDE + 2, UI_RIM, 0);
  hud_box(f, MAP_X, MAP_Y, MAP_SIDE, MAP_SIDE, UI_DARK, 0);
  hud_photo(f, PHOTO_LAND, MAP_X, MAP_Y, 1, 0);
  if (seen < MAP_SIDE){
    hud_box(f, MAP_X, MAP_Y + seen, MAP_SIDE, MAP_SIDE - seen, UI_DARK, 0);
    hud_box(f, MAP_X, MAP_Y + seen, MAP_SIDE, 1, UI_WHITE, 0);
    return;
  }
  int x, y, px = 0, py = 0;
  map_spot(pg.chosen, &x, &y);
  /* The cross runs to the chosen place. */
  static int cx, cy, then;
  for (int n = fx_min(g_beats - then, 20); n > 0; --n){
    cx += (x * 16 - cx) / 4 + (x * 16 > cx) - (x * 16 < cx);
    cy += (y * 16 - cy) / 4 + (y * 16 > cy) - (y * 16 < cy);
  }
  if (g_beats - then > 20){
    cx = x * 16;
    cy = y * 16;
  }
  then = g_beats;
  px = fx_clamp(cx >> 4, MAP_X, MAP_X + MAP_SIDE - 1);
  py = fx_clamp(cy >> 4, MAP_Y, MAP_Y + MAP_SIDE - 1);
  hud_box(f, MAP_X, py, MAP_SIDE, 1, UI_FAINT, 0);
  hud_box(f, px, MAP_Y, 1, MAP_SIDE, UI_FAINT, 0);
  for (int m = 1; m <= MISSIONS; ++m){
    map_spot(m, &x, &y);
    int ink = st.medal[m] ? UI_READY : mission_open(m) ? UI_GOAL : UI_DULL, here = (m - 1) / 4 == pg.front;
    if (m != pg.chosen && here && st.medal[m]) hud_tinted(f, ICON_SIGN_DONE, x - 3, y - 3, ink, 0);
    else if (m != pg.chosen) hud_tinted(f, here ? ICON_BLIP_BIG : ICON_BLIP, x, y, ink, 0);
  }
  hud_tinted(f, ICON_BEACON, px, py, g_beats & 16 ? UI_WHITE : UI_GOAL, 0);
}

/* All medals of the war at a glance: six groups of four. Those that open the chosen mission are underlined, and as long as
 * they are not won the line blinks. */
static void medals_line(struct Frame* f, int y){
  struct Gate gate;
  mission_gate(pg.chosen, &gate);
  int shut = !mission_open(pg.chosen);
  for (int g = 0; g < 6; ++g){
    int x = 7 + g * 52;
    if (g == pg.front) ui_pane(f, x - 3, y - 2, 52, 15, ALL_CUT | GLASS_CUT(3) | GLASS_LIT, UI_CYAN);
    for (int k = 0; k < 4; ++k){
      int m = g * 4 + k + 1;
      if (shut && m >= gate.from && m <= gate.to && (st.medal[m] || g_beats & 16)) hud_box(f, x + 1 + k * 12, y + 11, 10, 2, st.medal[m] ? UI_READY : UI_GOAL, 0);
      if (m == pg.chosen && g_beats & 8) continue;
      if (st.medal[m] || mission_open(m)) hud_icon(f, ICON_GEM_NONE + st.medal[m], x + 1 + k * 12, y, 0);
      else hud_tinted(f, ICON_GEM_NONE, x + 1 + k * 12, y, UI_FAINT, 0);
    }
  }
}

/* What a locked mission waits for, as a picture: as many places as have to be filled, medals in some of them, and the lock.
 * A place with a horned head is for the boss. */
static void gate_draw(struct Frame* f, int x, int y){
  struct Gate g;
  int won = mission_gate(pg.chosen, &g), boss = g.must && st.medal[g.must], filled = won - (boss != 0), m = g.from;
  for (int i = 0; i < g.want; ++i){
    int head = g.must && i == g.want - 1, full = head ? boss : i < filled, at = x + i * 24;
    ui_pane(f, at, y, 21, 21, ALL_CUT | GLASS_CUT(4) | (full ? GLASS_LIT : 0), full ? UI_READY : g_beats & 16 ? UI_GOAL : UI_DULL);
    if (full){
      if (head) m = g.must;
      else while (!st.medal[m] || m == g.must) ++m;
      hud_icon(f, ICON_GEM_NONE + st.medal[m], at + 5, y + 5, 0);
      ++m;
    } else if (head) hud_tinted(f, ICON_SIGN_BOSS, at + 5, y + 6, UI_FOE, 0);
  }
  x += g.want * 24;
  hud_tinted(f, ICON_ARROW_RIGHT, x + 1 + (g_beats >> 4 & 1), y + 8, UI_GOAL, 0);
  hud_tinted(f, ICON_SIGN_LOCKED, x + 13, y + 6, UI_GOAL, 0);
  char text[8];
  char* p = number_text(text, won);
  *p++ = '/';
  number_text(p, g.want);
  hud_text(f, ICON_HEAD, x + 29, y - 1, text, UI_WHITE, 0);
  hud_text(f, ICON_SMALL, x + 29, y + 13, front_names[(g.from - 1) / 4], UI_SOFT, 0);
}

/* The page of the war: a front, its four missions, and below them what the chosen one is about or what it waits for. */
static void war_draw(struct Frame* f){
  int x = 116, w = 200, b = pg.beats, won = 0;
  headline(f, front_names[pg.front], 1, UI_WHITE);
  for (int m = 1; m <= MISSIONS; ++m) won += st.medal[m] > 0;
  ui_pane(f, 0, 34, VIEW_W, 17, GLASS_DEEP, 0);
  medals_line(f, 37);
  map_draw(f);
  if (!ui_unfold(f, x, MAP_Y - 1, w, 106, PAGE_CUT, UI_RIM, b)) return;
  int row = (pg.chosen - 1) & 3, shake = row_light(f, PAGE_WAR * 8, x + 2, MAP_Y + 1 + row * 16, w - 4, 15);
  for (int i = 0; i < 4; ++i){
    int m = pg.front * 4 + i + 1, y = MAP_Y + 1 + i * 16, open = mission_open(m), here = m == pg.chosen;
    int ink = here ? UI_WHITE : open ? UI_PALE : UI_DULL, s = here ? shake : 0;
    gem(f, x + 17 + s, y + 2 + (!open), st.medal[m], open);
    int end = hud_text(f, ICON_HEAD, x + 31 + s, y + 1, g_missions[m].name, ink, 0);
    if (g_missions[m].boss) hud_tinted(f, ICON_SIGN_BOSS, end + 6, y + 2, open ? UI_FOE : UI_DULL, 0);
    if (st.best[m]) ui_number(f, ICON_SMALL, x + w - 9, y + 5, st.best[m], here ? UI_GOAL : UI_SOFT, 0);
    if (!open){
      struct Gate g;
      char text[8];
      char* p = number_text(text, mission_gate(m, &g));
      *p++ = '/';
      number_text(p, g.want);
      ui_right(f, ICON_SMALL, x + w - 9, y + 5, text, here ? UI_GOAL : UI_DULL, 0);
    }
  }
  hud_box(f, x + 8, MAP_Y + 68, w - 16, 1, UI_FAINT, 0);
  if (!mission_open(pg.chosen)) gate_draw(f, x + 10, MAP_Y + 75);
  else ui_words(f, x + 12, MAP_Y + 74, w - 20, 10, g_missions[pg.chosen].brief, pg.moved * 4 + 1, 0, UI_PALE, 0);
}

/* ---- Briefing ---- */

/* Who waits there: figures and their names, up to three a mission. */
struct Foe {
  short fig;
  char* name;
};
#define FOES 3
static struct Foe foes[25][FOES] = {
  {{0, NULL}, {0, NULL}, {0, NULL}},
  {{FIG_SPARROW, "THORNLING"}, {FIG_KETTLE, "BLOOM"}, {0, NULL}},
  {{FIG_TANK, "CRAWLER"}, {FIG_TRUCK, "CARRIER"}, {FIG_FLAK, "SPIRE"}},
  {{FIG_SPARROW, "RUNNER"}, {FIG_MINE, "MINE"}, {FIG_DART, "NEEDLE"}},
  {{FIG_SPARROW, "RAZOR"}, {FIG_DEPOT, "CLUTCH"}, {FIG_SPARROW, "THORNLING"}},
  {{FIG_KETTLE, "BLOOM"}, {FIG_SPARROW, "THORNLING"}, {FIG_DART, "NEEDLE"}},
  {{FIG_FLAK, "SPIRE"}, {FIG_TANK, "CRAWLER"}, {FIG_SPARROW, "THORNLING"}},
  {{FIG_AIRSHIP, "HIVE SHIP"}, {FIG_SPARROW, "THORNLING"}, {0, NULL}},
  {{FIG_TOWER, "THE STRIDER"}, {FIG_KETTLE, "BLOOM"}, {0, NULL}},
  {{FIG_ENGINE, "CENTIPEDE"}, {FIG_FLAK, "SPIRE"}, {FIG_SPARROW, "THORNLING"}},
  {{FIG_SHIP_C, "MANTA"}, {FIG_DART, "NEEDLE"}, {0, NULL}},
  {{FIG_ACE_TWIN, "THE SHARDS"}, {FIG_RUNNER_BODY, "STILTS"}, {FIG_SPARROW, "THORNLING"}},
  {{FIG_ACE_TWIN, "THE SHARDS"}, {FIG_DART, "NEEDLE"}, {0, NULL}},
  {{FIG_DISH, "EYE"}, {FIG_SITE, "POD"}, {FIG_FLAK, "SPIRE"}},
  {{FIG_DART, "NEEDLE"}, {FIG_KETTLE, "BLOOM"}, {FIG_SPARROW, "THORNLING"}},
  {{FIG_FLAK, "SPIRE"}, {FIG_SPARROW, "THORNLING"}, {0, NULL}},
  {{FIG_MOUTH, "THE MAW"}, {FIG_SPARROW, "THORNLING"}, {0, NULL}},
  {{FIG_STRIPED, "DRONE"}, {FIG_KETTLE, "BLOOM"}, {FIG_SPARROW, "THORNLING"}},
  {{FIG_DEPOT, "CLUTCH"}, {FIG_FLAK, "SPIRE"}, {FIG_SPARROW, "THORNLING"}},
  {{FIG_GREAT_KITE, "THE CROWN"}, {FIG_TURRET, "TURRET"}, {FIG_DART, "NEEDLE"}},
  {{FIG_QUEEN, "THE QUEEN"}, {FIG_STRIPED, "DRONE"}, {0, NULL}},
  {{FIG_TRUCK, "CARRIER"}, {FIG_LIGHT, "WATCHER"}, {FIG_TANK, "CRAWLER"}},
  {{FIG_SITE, "POD"}, {FIG_FLAK, "SPIRE"}, {FIG_DART, "NEEDLE"}},
  {{FIG_ACE_KING, "THE WARDEN"}, {FIG_ACE_PEWTER, "NOCTURNE"}, {0, NULL}},
  {{0, "SIGNAL UNKNOWN"}, {FIG_KETTLE, "BLOOM"}, {FIG_SPARROW, "THORNLING"}}
};
#define FOE_BEATS 190                /* each is shown so long */

/* The enemy turns on a ring of his own colour on the left; by and by the next one grows out of the light. */
static void foe_draw(struct Frame* f){
  int many = 0;
  while (many < FOES && foes[pg.chosen][many].name) ++many;
  int k = pg.beats / FOE_BEATS % fx_max(many, 1), since = pg.beats % FOE_BEATS, grown = ui_ease(since, 14);
  struct Foe* e = &foes[pg.chosen][k];
  pad(f, -870, -330, 2600, 620, 0x23A);
  if (e->fig || k){
    struct FigureDraw* t = pose(f, e->fig, figure_wave(e->fig, 0, g_beats / 4), -870, 110, 2600, 60 + 580 * grown / 256, g_beats * 130, -DEGREES(9), 0);
    if (t){
      t->shine = 160;
      t->lamps = 0xFFFFFFFF;
      if (since < 14){
        t->look = LOOK_TINTED;
        t->tint = 0xAAF;
        t->much = (unsigned char)(255 - grown / 2);
      }
    }
  } else if (g_beats & 32) ui_middle(f, ICON_NAME, 91, 86, "?", UI_FOE, 0);
  int w = hud_width(ICON_SMALL, e->name) + 22;
  if (since > 6){
    ui_pane(f, 91 - w / 2, 140, w, 13, GLASS_TL | GLASS_BR | GLASS_CUT(5) | GLASS_RED, 0);
    ui_middle(f, ICON_SMALL, 91, 143, e->name, UI_WHITE, 0);
  }
}

/* One of the two places for a special weapon: picture, name, whether it is locked or lent; the upper one has the key F. */
static void arm_row(struct Frame* f, int slot, int x, int y, int w, int here){
  int arm = arm_shown(slot, here), open = weapon_open(arm);
  if (here) row_light(f, pg.page * 8, x, y, w, 21);
  else ui_pane(f, x, y, w, 21, GLASS_TL | GLASS_BR | GLASS_CUT(5), 0);
  if (!slot) hud_icon(f, ICON_KEY_F, x + 16, y + 2, 0);
  hud_tinted(f, arm_icons[arm], x + 37, y + 3, !open ? UI_DULL : here ? UI_WHITE : UI_PALE, 0);
  int end = hud_text(f, ICON_HEAD, x + 79, y + 4, arm_names[arm], !open ? UI_DULL : here ? UI_WHITE : UI_PALE, 0);
  if (!open) hud_tinted(f, ICON_SIGN_LOCKED, x + w - 18, y + 7, UI_GOAL, 0);
  if (open == 2){
    ui_pane(f, x + w - 41, y + 4, 32, 13, ALL_CUT | GLASS_CUT(3), UI_GOAL);
    hud_text(f, ICON_SMALL, x + w - 37, y + 7, "LOAN", UI_GOAL, 0);
  }
  /* The arrows are there in both rows: one can change it, unless the mission needs it. */
  if (weapon_needed(slot)) return;
  int nudge = here ? g_beats >> 4 & 1 : 0;
  hud_tinted(f, ICON_ARROW_LEFT, x + 69 - nudge, y + 7, here ? UI_GOAL : UI_DULL, 0);
  hud_tinted(f, ICON_ARROW_RIGHT, end + 3 + nudge, y + 7, here ? UI_GOAL : UI_DULL, 0);
}

/* Both places for a weapon under each other. F fires the upper one; R stands between the two, for it makes them change
 * places. */
#define ARM_STEP 23
static void arms_draw(struct Frame* f, int y){
  for (int k = 0; k < 2; ++k) arm_row(f, k, 6, y + k * ARM_STEP, 200, pg.at == k);
  int middle = y + ARM_STEP - 1, out = g_beats >> 4 & 1;
  hud_tinted(f, ICON_ARROW_UP, 213, middle - 15 - out, UI_GOAL, 0);
  hud_icon(f, ICON_KEY_R, 209, middle - 9, 0);
  hud_tinted(f, ICON_ARROW_DOWN, 213, middle + 10 + out, UI_GOAL, 0);
}

/* The large button that starts something. */
static void fly_row(struct Frame* f, int x, int y, int w, char* text, int here){
  int lit = here && g_beats & 16;
  ui_pane(f, x, y, w, 24, GLASS_TL | GLASS_BR | GLASS_CUT(8) | (here ? GLASS_LIT : 0), here ? lit ? UI_WHITE : UI_READY : UI_RIM);
  ui_middle(f, ICON_NAME, x + w / 2, y + 1, text, here ? UI_READY : UI_SOFT, 0);
}

/* The page before a mission: who waits, what it is about, the points for the medals, the weapons. */
static void brief_draw(struct Frame* f){
  struct MissionInfo* m = &g_missions[pg.chosen];
  int b = pg.beats;
  foe_draw(f);
  headline(f, m->name, 0, m->boss ? UI_FOE : UI_WHITE);
  char text[24];
  number_text(words_text(text, "MISSION "), pg.chosen);
  hud_text(f, ICON_SMALL, 8, 38, text, UI_SOFT, 0);
  if (m->boss) hud_tinted(f, ICON_SIGN_BOSS, 14 + hud_width(ICON_SMALL, text), 37, UI_FOE, 0);
  /* What it is about; the points for the medals beside our own; the bonus goal with its star. */
  if (ui_unfold(f, 164, 38, 150, 125, PAGE_CUT, UI_RIM, b)){
    ui_words(f, 173, 45, 136, 11, m->brief, (b - UNFOLD_BEATS) * 2 + 1, 0, UI_PALE, 0);
    hud_box(f, 172, 90, 134, 1, UI_FAINT, 0);
    for (int i = 0; i < 3; ++i){
      int y = 94 + i * 12, need = (i ? i == 1 ? m->silver : m->bronze : m->gold) * 100;
      if (b < 20 + i * 5) break;
      hud_icon(f, ICON_GEM_GOLD - i, 174, y, 0);
      ui_number(f, ICON_SMALL, 221, y + 2, need, st.best[pg.chosen] >= need ? UI_READY : UI_SOFT, 0);
      if (st.best[pg.chosen] >= need) hud_tinted(f, ICON_SIGN_DONE, 225, y + 2, UI_READY, 0);
    }
    if (b > 34){
      ui_right(f, ICON_SMALL, 306, 96, "YOUR BEST", UI_SOFT, 0);
      if (st.best[pg.chosen]) ui_number(f, ICON_HEAD, 306, 107, st.best[pg.chosen], UI_WHITE, 0);
      else ui_right(f, ICON_SMALL, 306, 108, "NONE YET", UI_DULL, 0);
    }
    if (b > 40 && *m->dare){
      hud_box(f, 172, 132, 134, 1, UI_FAINT, 0);
      hud_text(f, ICON_SMALL, 174, 136, "BONUS GOAL", UI_SOFT, 0);
      ui_right(f, ICON_SMALL, 306, 136, "+2000", UI_READY, 0);
      hud_tinted(f, ICON_SIGN_STAR, 171, 147, b < 60 && b & 4 ? UI_WHITE : UI_GOAL, 0);
      hud_text(f, ICON_SMALL, 181, 147, m->dare, UI_WHITE, 0);
    }
  }
  if (b < 8) return;
  arms_draw(f, 166);
  if (pg.at < 2) arm_note(f, pg.at, 6, 214);
  fly_row(f, 230, 176, 84, "FLY", pg.at == 2);
  hint(f, 312, ICON_KEY_P, "BACK");
}

/* ---- After a mission ---- */

/* A number that counts up, with a tick now and then. */
static int counts(int n, int since){
  if (since <= 0) return 0;
  if (since >= 24) return n;
  static int ticked;
  if (n && g_beats - ticked > 4){
    ticked = g_beats;
    audio_effect(SFX_STONE_TICK, 90);
  }
  return n / 24 * since + n % 24 * since / 24;
}

/* It falls from above, strikes a ring of light, and shines. */
static void medal_lands(struct Frame* f, int x, int y, int medal, int since){
  static int struck;
  if (since < 0) return;
  int up = since < 10 ? (10 - since) * (10 - since) * 2 : 0;
  if (!up && since < 14 && g_beats - struck > 60){
    struck = g_beats;
    audio_effect(SFX_BLAST_SMALL, 150);
  }
  for (int k = 0; k < 8 && since >= 10 && since < 30; ++k){
    int far = 18 + (since - 10) * 2, a = k * 8192 + 4096;
    hud_tinted(f, ICON_BLIP_GOAL, x + (fx_cos(a) * far >> 14), y + (fx_sin(a) * far >> 14), since < 20 ? UI_WHITE : medal_inks[medal], 0);
  }
  int icon = ICON_MEDAL_WON + medal - 1;
  if (since >= 10 && since < 14) hud_tinted(f, icon, x, y, UI_WHITE | FLAT_FULL, 0);
  else hud_icon(f, icon, x, y - up, 0);
}

/* What the victory has opened: a front, or up to two missions by their names. */
static void opened_draw(struct Frame* f, int since){
  int now_open = 0, front = NONE;
  char* names[2];
  if (since < 0 || !pg.open_before) return;
  for (int m = 1; m <= MISSIONS; ++m){
    if (pg.open_before >> m & 1 || !mission_open(m)) continue;
    if ((m - 1) / 4 > (mission.number - 1) / 4) front = (m - 1) / 4;
    if (now_open < 2) names[now_open++] = g_missions[m].name;
  }
  if (!now_open) return;
  if (front != NONE){
    names[0] = front_names[front];
    now_open = 1;
  }
  int high = 21 + now_open * 14;
  if (!ui_unfold(f, 156, 222 - high, 156, high, PAGE_CUT, UI_READY, since)) return;
  hud_tinted(f, ICON_SIGN_OPEN, 167, 227 - high, UI_READY, 0);
  hud_text(f, ICON_SMALL, 182, 227 - high, "NOW OPEN", UI_READY, 0);
  for (int i = 0; i < now_open; ++i) hud_text(f, ICON_HEAD, 167, 239 - high + i * 14, names[i], UI_WHITE, 0);
}

/* The page after a mission: what the points consist of and the medal, or how far one has come. */
static void result_draw(struct Frame* f){
  char* w[ROWS_MOST];
  int b = pg.beats, won = mission.over > 0, n = page_rows(w);
  struct MissionInfo* info = &g_missions[mission.number];
  char* why = mission_why();
  headline(f, won ? info->name : why && *why ? why : "MISSION LOST", 0, won ? UI_WHITE : UI_FOE);
  if (!won){
    /* How far one has come: the phases behind us, the one that has stopped us, and those that are still to come. */
    if (ui_unfold(f, 14, 48, 200, mission.lives ? 78 : 92, PAGE_CUT, UI_RIM, b)){
      hud_text(f, ICON_HEAD, 26, 56, info->name, UI_PALE, 0);
      int all = fx_max(info->phases, mission.phase + 1), step = fx_min(30, 172 / all);
      for (int i = 0; i < all && b > 12 + i * 6; ++i){
        int x = 26 + i * step, done = i < mission.phase, here = i == mission.phase;
        if (i) hud_box(f, x - step + 19, 84, step - 19, 2, done || here ? UI_READY : UI_FAINT, 0);
        ui_pane(f, x, 75, 19, 19, ALL_CUT | GLASS_CUT(4) | (done ? GLASS_LIT : here ? GLASS_RED : 0), done ? UI_READY : here ? g_beats & 16 ? UI_WHITE : UI_FOE : UI_DULL);
        if (done) hud_tinted(f, ICON_SIGN_DONE, x + 5, 80, UI_READY, 0);
        else if (here) hud_tinted(f, ICON_SIGN_JET, x + 4, 80, UI_FOE, 0);
      }
      int y = 107;
      if (!mission.lives){
        /* And who it was that has stopped us. */
        hud_text(f, ICON_SMALL, 26, y, hud_cause(), UI_FOE, 0);
        y += 14;
      }
      hud_text(f, ICON_SMALL, 26, y, "POINTS", UI_SOFT, 0);
      ui_number(f, ICON_HEAD, 204, y - 3, counts(mission.points, b - 14), UI_WHITE, 0);
    }
  } else if (ui_unfold(f, 14, 44, 192, 104, PAGE_CUT, UI_RIM, b)){
    static char* what[4] = {"THE ENEMY", "HULL AND PLANES", "TIME", NULL};
    what[3] = info->dare;
    int much[4], sum = 0;
    much[1] = mission.hull_points;
    much[2] = mission.time_points;
    much[3] = mission.bonus_points;
    much[0] = mission.points - much[1] - much[2] - much[3];
    char took[16];
    char* to = words_text(took, "TIME ");
    time_text(to, mission.beats);
    what[2] = took;
    for (int i = 0; i < 4; ++i){
      int since = b - 12 - i * 20;
      if (since < 0) break;
      int shown = counts(much[i], since);
      sum += shown;
      int y = 53 + i * 14, star = i == 3, missed = star && !much[i];
      if (star) hud_tinted(f, ICON_SIGN_STAR, 26, y, missed ? UI_DULL : since < 30 && since & 4 ? UI_WHITE : UI_GOAL, 0);
      int end = hud_text(f, ICON_SMALL, star ? 38 : 26, y, what[i], missed ? UI_DULL : star ? UI_READY : UI_PALE, 0);
      if (missed) hud_box(f, 36, y + 3, end - 35, 1, UI_DULL, 0);
      ui_number(f, ICON_HEAD, 196, y - 3, shown, much[i] ? UI_WHITE : UI_DULL, 0);
    }
    hud_box(f, 24, 108, 172, 1, UI_RIM, 0);
    hud_text(f, ICON_SMALL, 26, 122, "TOTAL", UI_SOFT, 0);
    ui_number(f, ICON_NAME, 198, 116, sum, medal_inks[b > MEDAL_AT ? mission.medal : 0] | 0, 0);
  }
  int landed = b - MEDAL_AT;
  if (won && landed > 0){
    int x = 262;
    medal_lands(f, x, 84, mission.medal, landed);
    if (landed > 12){
      ui_middle(f, ICON_NAME, x, 110, medal_names[mission.medal], medal_inks[mission.medal], 0);
      if (mission.raised) ui_middle(f, ICON_SMALL, x, 146, "FOR A CLEAN FLIGHT", UI_PALE, 0);
      if (pg.best_before && mission.points > pg.best_before && g_beats & 16) ui_middle(f, ICON_SMALL, x, 135, "BETTER THAN EVER", UI_READY, 0);
    }
  }
  if (won && pg.fresh && landed > 34 && ui_unfold(f, 14, 154, 292, 22, GLASS_TL | GLASS_BR | GLASS_CUT(6), UI_READY, landed - 34)){
    static int told;
    if (landed < 60 && g_beats - told > 90){
      told = g_beats;
      audio_effect(SFX_JINGLE_UNLOCK, 240);
    }
    int arm = pg.fresh >= 16, x = hud_text(f, ICON_SMALL, 24, 161, arm ? "NEW WEAPON" : "NEW PLANE IN THE HANGAR", UI_READY, 0);
    if (arm) hud_tinted(f, arm_icons[pg.fresh - 16], x + 8, 158, UI_WHITE, 0);
    hud_text(f, ICON_HEAD, x + (arm ? 42 : 8), 158, arm ? arm_names[pg.fresh - 16] : g_planes[pg.fresh - 1].name, UI_WHITE, 0);
  }
  if (won) opened_draw(f, landed - 50);
  if (b > 20){
    int y = n > 3 ? 164 : 180;
    ui_pane(f, 14, y, 132, 4 + n * 16, PAGE_CUT, UI_RIM);
    rows_draw(f, 16, y + 2, 128, 16, w, n);
  }
}

/* ---- Races ---- */

/* The shape of the chosen course with somebody who flies it. Two places in the sheet take turns, so that a picture that is
 * still being drawn keeps its own. */
#define COURSE_SIDE 88
static void shape_draw(struct Frame* f, int x, int y, int race){
  static int painted = NONE, turn, route[HUD_ROUTE][2];
  static struct CourseGate gate[RACE_GATES_MAX];
  if (!g_sheet) return;
  int n = race_course_gates(race, gate, RACE_GATES_MAX);
  if (n < 3) return;
  for (int i = 0; i < n; ++i){
    route[i][0] = gate[i].x;
    route[i][1] = gate[i].y;
  }
  if (painted != race){
    painted = race;
    turn ^= 1;
    course_paint(PHOTO_COURSE - turn, g_sheet + SHEET_COURSE + turn * COURSE_SIDE * COURSE_SIDE, COURSE_SIDE, route, n, UI_CYAN);
  }
  int in = 3;
  ui_pane(f, x, y, COURSE_SIDE + 2 * in, COURSE_SIDE + 2 * in, PAGE_CUT, UI_RIM);
  if (pg.moved > 1 || pg.at > 4) hud_photo(f, PHOTO_COURSE - turn, x + in, y + in, 1, 0);
  int u, v, t = g_beats * 3 % (n * 64), i = t >> 6, j = i + 1 < n ? i + 1 : 0, k = t & 63;
  course_spot(route[i][0] + (route[j][0] - route[i][0]) * k / 64, route[i][1] + (route[j][1] - route[i][1]) * k / 64, &u, &v);
  hud_tinted(f, ICON_BLIP_BIG, x + in + u, y + in + v, UI_GOAL, 0);
  course_spot(route[0][0], route[0][1], &u, &v);
  hud_tinted(f, ICON_BLIP_GOAL, x + in + u, y + in + v, UI_WHITE, 0);
}

static short cup_inks[4] = {UI_DULL, UI_GOAL, UI_WHITE, 0x5AF};

/* A value at the right of a row, between arrows if the row is chosen. */
static void value(struct Frame* f, int right, int y, char* text, int here){
  int w = hud_width(ICON_HEAD, text), nudge = here ? g_beats >> 4 & 1 : 0;
  hud_text(f, ICON_HEAD, right - 10 - w, y, text, here ? UI_WHITE : UI_CYAN, 0);
  if (!here) return;
  hud_tinted(f, ICON_ARROW_LEFT, right - 20 - w - nudge, y + 3, UI_GOAL, 0);
  hud_tinted(f, ICON_ARROW_RIGHT, right - 8 + nudge, y + 3, UI_GOAL, 0);
}

/* The page of the races: a cup, its courses with the best laps, the class, and whether one flies against rivals or the
 * clock. */
static void races_draw(struct Frame* f){
  int x = 103, w = 213, b = pg.beats, y0 = 108;
  headline(f, g_courses[pg.cup * 4].cup_name, pg.at < 5, UI_WHITE);
  /* The four cups and what we have brought home in this class. */
  ui_pane(f, 0, 34, VIEW_W, 17, GLASS_DEEP, 0);
  for (int c = 0; c < RACE_CUPS; ++c){
    int cx = 20 + c * 74, place = st.cup[c * 3 + pg.speed];
    if (c == pg.cup) ui_pane(f, cx - 5, 35, 68, 15, ALL_CUT | GLASS_CUT(3) | GLASS_LIT, UI_CYAN);
    hud_tinted(f, ICON_SIGN_CROWN, cx + 2, 39, cup_inks[place > 0 && place < 4 ? place : 0], 0);
    char text[12];
    if (place) number_text(words_text(text, "PLACE "), place);
    else words_text(text, "NEW");
    hud_text(f, ICON_SMALL, cx + 17, 39, text, place ? cup_inks[place < 4 ? place : 0] : UI_SOFT, 0);
  }
  shape_draw(f, 5, 136, pg.race);
  if (!ui_unfold(f, x, y0, w, 122, PAGE_CUT, UI_RIM, b)) return;
  static short rows[7] = {2, 19, 35, 51, 67, 88, 104};
  row_light(f, PAGE_RACES * 8, x + 2, y0 + rows[pg.at], w - 4, 15);
  hud_box(f, x + 8, y0 + 85, w - 16, 1, UI_FAINT, 0);
  for (int i = 0; i < 7; ++i){
    int y = y0 + rows[i] + 1, here = i == pg.at, ink = here ? UI_WHITE : UI_PALE;
    char text[16];
    if (!i){
      hud_tinted(f, ICON_SIGN_CROWN, x + 17, y + 3, UI_GOAL, 0);
      hud_text(f, ICON_HEAD, x + 32, y, "THE WHOLE CUP", ink, 0);
    } else if (i < 5){
      number_text(text, i);
      hud_text(f, ICON_HEAD, x + 18, y, text, UI_SOFT, 0);
      hud_text(f, ICON_HEAD, x + 32, y, g_courses[pg.cup * 4 + i - 1].name, ink, 0);
      int lap = st.lap[pg.cup * 4 + i - 1];
      if (lap){
        time_text(text, lap);
        ui_right(f, ICON_SMALL, x + w - 9, y + 4, text, here ? UI_GOAL : UI_SOFT, 0);
      }
    } else {
      hud_text(f, ICON_HEAD, x + 18, y, i == 5 ? "CLASS" : "AGAINST", ink, 0);
      if (i == 5){
        /* How fast it is: arrows and a number. */
        for (int k = 0; k < 3; ++k) hud_tinted(f, ICON_SIGN_BOOST, x + 72 + k * 8, y + 3, k <= pg.speed ? UI_GOAL : UI_FAINT, 0);
        words_text(number_text(text, race_class_kmh(pg.speed)), " KM/H");
        hud_text(f, ICON_SMALL, x + 100, y + 4, text, UI_SOFT, 0);
      }
      value(f, x + w - 5, y, i == 5 ? classes[pg.speed] : pg.trial ? "CLOCK" : "RIVALS", here);
    }
  }
}

/* The name and the colour of a plane in a table: 0 is us, 1..7 the rivals. */
static char* racer_name(int who){ return who ? g_rivals[who - 1].name : "MARTIN"; }
static int racer_ink(int who){ return who ? g_rivals[who - 1].colour : UI_GOAL; }

/* The rows come in from the right one after the other. */
static void finish_draw(struct Frame* f){
  char* w[ROWS_MOST];
  char text[16];
  int b = pg.beats, n = page_rows(w), trial = pg.result.trial;
  headline(f, g_courses[pg.shown].name, 0, UI_WHITE);
  if (ui_unfold(f, 8, 42, trial ? 180 : 236, trial ? 40 : 134, PAGE_CUT, UI_RIM, b)) for (int i = 0; i < RACE_PLANES; ++i){
    int who = pg.result.order[i], since = b - 10 - i * 5;
    if ((trial && i) || since < 0) break;
    int x = 14 + (256 - ui_ease(since, 10)) / 3, y = 46 + i * 16, ink = who ? UI_PALE : UI_GOAL;
    if (!who) ui_pane(f, 10, y - 1, trial ? 176 : 232, 15, ALL_CUT | GLASS_CUT(3) | GLASS_LIT, UI_GOAL);
    ui_number(f, ICON_HEAD, x + 14, y, i + 1, i < 3 ? cup_inks[i + 1] : UI_SOFT, 0);
    hud_box(f, x + 19, y + 3, 6, 7, racer_ink(who), 0);
    hud_text(f, ICON_HEAD, x + 30, y, racer_name(who), ink, 0);
    time_text(text, pg.result.times[i]);
    hud_text(f, ICON_SMALL, x + 112, y + 3, text, ink, 0);
    if (trial) continue;
    text[0] = '+';
    number_text(text + 1, pg.result.pts[i]);
    ui_right(f, ICON_SMALL, x + 184, y + 3, text, UI_READY, 0);
    if (pg.whole) ui_number(f, ICON_HEAD, x + 218, y, pg.standing[who], ink, 0);
  }
  if (b > 60 && pg.result.best_lap > 0){
    int y = trial ? 60 : 180, left = trial ? 193 : 153;
    ui_pane(f, left, y, 312 - left, 19, GLASS_TL | GLASS_BR | GLASS_CUT(5), 0);
    hud_text(f, ICON_SMALL, trial ? 200 : 160, y + 6, "BEST LAP", UI_SOFT, 0);
    time_text(text, pg.result.best_lap);
    ui_right(f, ICON_HEAD, 306, y + 3, text, UI_WHITE, 0);
    if (pg.result.new_record && g_beats & 16) ui_right(f, ICON_HEAD, 306, y + 20, "NEW RECORD", UI_READY, 0);
  }
  if (b > 30){
    ui_pane(f, 8, 180, 134, 4 + n * 16, PAGE_CUT, UI_RIM);
    rows_draw(f, 10, 182, 130, 16, w, n);
  }
}

/* Whose totals are how high, in order. */
static int cup_rank(int rank){
  int left = 0;
  for (int k = 0; ; ++k){
    int best = NONE;
    for (int i = 0; i < RACE_PLANES; ++i) if (!(left >> i & 1) && (best == NONE || pg.standing[i] > pg.standing[best])) best = i;
    if (k == rank) return best;
    left |= 1 << best;
  }
}

/* Three pillars grow, the planes of the first three come down on them, and there is a cup if one of them is ours. */
static void cup_draw(struct Frame* f){
  static short at[3] = {160, 66, 254}, tall[3] = {84, 60, 46}, comes[3] = {70, 45, 20};
  int b = pg.beats, ours = NONE;
  headline(f, g_courses[pg.cup * 4].cup_name, 0, UI_GOAL);
  for (int k = 0; k < RACE_PLANES; ++k) if (!cup_rank(k)) ours = k;
  for (int k = 0; k < 3; ++k){
    int since = b - comes[k], who = cup_rank(k);
    if (since < 0) continue;
    int high = tall[k] * ui_ease(since, 20) >> 8, x = at[k], y = 200 - high;
    ui_pane(f, x - 42, y, 84, high, GLASS_TL | GLASS_TR | GLASS_CUT(6) | GLASS_DEEP, cup_inks[k + 1]);
    if (since < 24) continue;
    hud_tinted(f, ICON_PLACE_1 + k, x - 22, y + 4, cup_inks[k + 1], 0);
    ui_number(f, ICON_HEAD, x + 22, y + high - 15, pg.standing[who], who ? UI_PALE : UI_WHITE, 0);
    int fall = fx_max(0, 40 - since) * 12;
    plane(f, who ? FIG_RACE_PAPER + who - 1 : me.fig ? me.fig : FIG_BIRD, (x - 160) * 13, (118 - y + 14) * 13 + fall, 2700, 500, g_beats * 150 + k * 9000, DEGREES(6), 0,
          who ? g_rivals[who - 1].colour : g_paints[st.paint & 7], 0);
    ui_middle(f, ICON_SMALL, x, 204, racer_name(who), who ? UI_PALE : UI_GOAL, 0);
  }
  if (b < 110) return;
  if (ours >= 0 && ours < 3){
    int drop = fx_max(0, 122 - b);
    hud_tinted(f, ICON_CUP, 290, 74 - drop * drop, cup_inks[ours + 1], 0);
  }
  if (pg.fresh && b > 140 && ui_unfold(f, 50, 40, 220, 20, GLASS_TL | GLASS_BR | GLASS_CUT(6), UI_READY, b - 140)){
    int x = hud_text(f, ICON_SMALL, 60, 46, "NEW IN THE HANGAR", UI_READY, 0);
    hud_text(f, ICON_HEAD, x + 8, 43, g_planes[pg.fresh - 1].name, UI_WHITE, 0);
  }
  hint(f, 312, ICON_KEY_ENTER, "ON");
}

/* ---- The long day ---- */

/* The page of the long day: the best five, and either the weapons before it or what the one just flown has brought. */
static void day_draw_page(struct Frame* f){
  char* w[ROWS_MOST];
  int b = pg.beats, n = page_rows(w), rank = pg.day_after ? day_last_rank() : -1;
  headline(f, "THE LONG DAY", 0, UI_WHITE);
  if (ui_unfold(f, 8, 44, 128, 104, PAGE_CUT, UI_RIM, b)) for (int i = 0; i < 5; ++i){
    int y = 50 + i * 19, mine = i == rank;
    if (b < 10 + i * 4) break;
    if (mine) ui_pane(f, 10, y - 2, 124, 17, ALL_CUT | GLASS_CUT(3) | GLASS_LIT, UI_GOAL);
    ui_number(f, ICON_HEAD, 26, y, i + 1, i ? UI_SOFT : UI_GOAL, 0);
    if (st.day[i]) ui_number(f, ICON_HEAD, 126, y, mine ? counts(st.day[i], b - 14) : st.day[i], mine ? g_beats & 8 ? UI_WHITE : UI_GOAL : UI_WHITE, 0);
    else hud_box(f, 70, y + 6, 56, 1, UI_FAINT, 0);
  }
  if (pg.day_after){
    if (ui_unfold(f, 150, 44, 162, 66, PAGE_CUT, UI_RIM, b - 6)){
      hud_text(f, ICON_SMALL, 162, 54, "WAVES HELD", UI_SOFT, 0);
      ui_number(f, ICON_NAME, 302, 50, fx_max(day_wave_num() - 1, 0), UI_WHITE, 0);
      hud_text(f, ICON_SMALL, 162, 86, "POINTS", UI_SOFT, 0);
      ui_number(f, ICON_NAME, 302, 80, counts(mission.points, b - 14), UI_GOAL, 0);
    }
    if (rank >= 0 && st.day[1] && b > 50 && g_beats & 16) ui_middle(f, ICON_HEAD, 231, 116, rank ? "ON THE TABLE" : "A NEW BEST", UI_READY, 0);
    ui_pane(f, 8, 166, 160, 4 + n * 16, PAGE_CUT, UI_RIM);
    rows_draw(f, 10, 168, 156, 16, w, n);
    return;
  }
  if (ui_unfold(f, 150, 44, 162, 56, PAGE_CUT, UI_RIM, b - 4))
    ui_words(f, 162, 54, 144, 11, "WAVE AFTER WAVE OVER THE CITADEL, FROM MORNING TO MORNING. THREE PLANES, NO SECOND TRY.", b * 2, 0, UI_PALE, 0);
  if (b < 8) return;
  arms_draw(f, 160);
  if (pg.at < 2) arm_note(f, pg.at, 6, 208);
  fly_row(f, 230, 170, 84, "FLY", pg.at == 2);
  hint(f, 312, ICON_KEY_P, "BACK");
}

/* ---- The hangar ---- */

/* A value of a plane against the others: 180 is an empty bar, 360 a full one. */
static void quality(struct Frame* f, int y, char* name, int now, int* shown, int ink){
  int goal = fx_clamp((now - 180) * 256 / 180, 12, 256);
  *shown = ui_roll(*shown, goal);
  hud_text(f, ICON_SMALL, 206, y, name, UI_SOFT, 0);
  ui_gauge(f, 254, y, 50, 7, *shown, 0, ink, 6);
}

/* The page of the hangar: the plane that is looked at, what it is good for, its colour and our two weapons. */
static void hangar_draw(struct Frame* f){
  static int bars[3];
  char* w[ROWS_MOST];
  int b = pg.beats, n = page_rows(w), open = plane_open(pg.plane);
  struct Plane* p = &g_planes[pg.plane];
  int since = pg.at ? 99 : pg.moved, in = ui_ease(fx_min(since, b), 12);
  pad(f, -560, -290, 2400, 800, 0xB72);
  plane(f, p->fig, -560, 60 + (256 - in), 2400, 860, g_beats * 110, DEGREES(3), fx_sin(g_beats * 300) >> 6, open ? g_paints[st.paint & 7] : 0x332, open);
  headline(f, open ? p->name : "???", pg.at == 0, open ? UI_WHITE : UI_DULL);
  if (ui_unfold(f, 198, 44, 116, 74, PAGE_CUT, UI_RIM, b)){
    ui_words(f, 206, 51, 100, 10, open ? p->words : "NOT OURS YET.", 0, 0, UI_PALE, 0);
    quality(f, 82, "SPEED", p->quick + (p->quick - 256), &bars[0], UI_CYAN);
    quality(f, 93, "TURNS", p->nimble + (p->nimble - 256) / 2, &bars[1], UI_CYAN);
    quality(f, 104, "HULL", (p->armour - 256) * 2 / 3 + 256, &bars[2], UI_CYAN);
  }
  if (!open) how_draw(f, 101, 134, p->how);
  if (b < 8) return;
  int y0 = 156, wide = 210;
  ui_pane(f, 4, y0 - 2, wide + 4, 3 + n * 15, PAGE_CUT, UI_RIM);
  rows_draw(f, 6, y0, wide, 15, w, n);
  if (b < UNFOLD_BEATS + n * 2) return;
  for (int i = 0; i < 4; ++i){
    int y = y0 + 1 + i * 15, here = pg.at == i;
    if (i == 0){
      char text[16];
      char* q = number_text(text, pg.plane + 1);
      *q++ = '/';
      number_text(q, PLANES);
      value(f, wide + 2, y, text, here);
    } else if (i == 1) for (int k = 0; k < PAINTS; ++k){
      int x = 104 + k * 13, c = g_paints[k] < 0 ? UI_WHITE : g_paints[k];
      if (k == (st.paint & 7)) hud_box(f, x - 1, y, 12, 12, here ? g_beats & 8 ? UI_WHITE : UI_GOAL : UI_CYAN, 0);
      hud_box(f, x, y + 1, 10, 10, UI_DARK, 0);
      hud_box(f, x + 1, y + 2, 8, 8, c, 0);
      if (g_paints[k] < 0) hud_box(f, x + 1, y + 6, 8, 2, 0x28F, 0);
    } else {
      int arm = arm_shown(i - 2, here);
      hud_tinted(f, arm_icons[arm], 91, y - 1, weapon_open(arm) ? UI_WHITE : UI_DULL, 0);
      value(f, wide + 2, y, arm_names[arm], here);
    }
  }
  if (pg.at > 1 && pg.at < 4) arm_note(f, pg.at - 2, 6, 138);
}

/* ---- Pause, settings, keys ---- */

/* The pause, over the picture of the flight. */
static void pause_draw(struct Frame* f){
  char* w[ROWS_MOST];
  int n = page_rows(w), high = 26 + n * 17;
  hud_dim(f, 0, 0, VIEW_W, VIEW_H, 8);
  if (!ui_unfold(f, 86, 112 - high / 2, 148, high, PAGE_CUT, UI_CYAN, pg.beats)) return;
  ui_middle(f, ICON_NAME, 160, 114 - high / 2, "PAUSE", UI_WHITE, 0);
  rows_draw(f, 90, 134 - high / 2, 140, 17, w, n);
}

/* The settings; those of the title have two rows more, for the land and the credits. */
static void settings_draw(struct Frame* f){
  char* w[ROWS_MOST];
  int n = page_rows(w), x = 40, y = 54, wide = 240;
  hud_dim(f, 0, 0, VIEW_W, VIEW_H, 6);
  headline(f, "SETTINGS", 0, UI_WHITE);
  if (!ui_unfold(f, x, y - 8, wide, 12 + n * 20, PAGE_CUT, UI_RIM, pg.beats)) return;
  rows_draw(f, x + 4, y - 2, wide - 8, 20, w, n);
  for (int i = 0; i < SETS; ++i){
    int s = pg.settings[i], here = pg.at == i, at = y + 1 + i * 20;
    if (i < SET_SKILL) ui_gauge(f, x + 124, at + 3, 96, 8, s * 32, 0, here ? UI_WHITE : UI_CYAN, 12);
    else value(f, x + wide - 8, at, i == SET_SKILL ? skills[s] : i == SET_INVERT ? s ? "DIVES" : "CLIMBS" : s ? "YES" : "NO", here);
  }
  if (n < SETS + 3 || pg.beats < UNFOLD_BEATS + SETS * 2) return;
  /* The craters of the free flight: there may be none. */
  int at = y + 1 + SETS * 20;
  if (pg.mends == MEND_ASKS) ui_right(f, ICON_HEAD, x + wide - 18, at, "SURE?", g_beats >> 4 & 1 ? UI_FOE : UI_WHITE, 0);
  else if (!save_land_kept()){
    if (pg.at != SETS) hud_text(f, ICON_HEAD, x + 22, at, w[SETS], UI_DULL, 0);
    ui_right(f, ICON_SMALL, x + wide - 18, at + 3, pg.mends ? "MENDED" : "NOTHING DUG", pg.mends ? UI_READY : UI_DULL, 0);
  }
}

/* Which key does what, in two columns, and what the signs of the display mean. */
#define KEYS_ROWS 7
static void keys_draw(struct Frame* f){
  static short caps[2][KEYS_ROWS] = {{ICON_KEY_W, ICON_KEY_SPACE, ICON_KEY_F, ICON_KEY_R, ICON_KEY_E, ICON_KEY_SHIFT, ICON_KEY_C},
                                     {ICON_KEY_Q, ICON_KEY_X, ICON_KEY_T, ICON_KEY_Z, ICON_KEY_B, ICON_KEY_TAB, ICON_KEY_P}};
  static char* does[2][KEYS_ROWS] = {{"STEER", "GUNS", "SPECIAL", "SWAP", "FLARES", "BOOST", "BRAKE, DRIFT"},
                                     {"ROLL", "TURN OVER", "NEXT TARGET", "LOOK BACK", "CAMERA", "GOALS", "PAUSE"}};
  hud_dim(f, 0, 0, VIEW_W, VIEW_H, 5);
  headline(f, "KEYS", 0, UI_WHITE);
  if (!ui_unfold(f, 6, 40, 308, 148, PAGE_CUT, UI_RIM, pg.beats)) return;
  for (int c = 0; c < 2; ++c) for (int i = 0; i < KEYS_ROWS; ++i){
    int x = 14 + c * 154, y = 45 + i * 20;
    if (pg.beats < 8 + i * 2) break;
    /* One after the other is pressed, so that one sees what a key is. */
    int down = pg.beats / 14 % 14 == c * KEYS_ROWS + i;
    if (!c && !i){
      static short four[4] = {ICON_KEY_W, ICON_KEY_A, ICON_KEY_S, ICON_KEY_D};
      for (int k = 0; k < 4; ++k) hud_icon(f, four[k] + down, x + k * 18, y, 0);
      hud_text(f, ICON_HEAD, x + 78, y + 2, does[c][i], UI_WHITE, 0);
      continue;
    }
    hud_icon(f, caps[c][i] + down, x, y, 0);
    int end = hud_text(f, ICON_HEAD, x + (c ? 34 : 46), y + 2, does[c][i], down ? UI_GOAL : UI_WHITE, 0);
    if (caps[c][i] == ICON_KEY_R) hud_tinted(f, ICON_SIGN_SWAP, end + 6, y + 4, down ? UI_GOAL : UI_WHITE, 0);
  }
  static short signs[5] = {ICON_SIGN_HULL, ICON_SIGN_BOOST, ICON_SIGN_HEAT, ICON_SIGN_FLARE, ICON_SIGN_JET};
  static char* mean[5] = {"HULL", "BOOST", "HEAT", "FLARES", "PLANES"};
  ui_pane(f, 6, 191, 308, 16, GLASS_DEEP, 0);
  for (int i = 0, x = 14; i < 5; ++i){
    hud_tinted(f, signs[i], x, 195, i == 3 ? UI_GOAL : UI_CYAN, 0);
    x = hud_text(f, ICON_SMALL, x + 13, 196, mean[i], UI_PALE, 0) + 14;
  }
  hud_text(f, ICON_SMALL, 10, 216, "MOUSE: LEFT GUNS, RIGHT SPECIAL.", UI_SOFT, 0);
  hud_text(f, ICON_SMALL, 10, 226, "A A OR D D: ROLL. ARROWS STEER, TOO.", UI_SOFT, 0);
  hint(f, 312, ICON_KEY_P, "BACK");
}

/* ---- The title ---- */

/* What the chosen row leads to, in a pane beside it: a line, and how far one has come. */
static void title_words(struct Frame* f, int x, int y){
  static char* words[8] = {"24 MISSIONS. ONE PLANET.", "FOUR CUPS, SEVEN RIVALS.", "WAVE AFTER WAVE.", "NO ORDERS. ALL THE LAND.",
                           "PLANES, COLOURS, WEAPONS.", "SOUND, ENEMY, CONTROLS.", "EVERY KEY AND WHAT IT DOES.", "UNTIL TOMORROW, MARTIN."};
  ui_words(f, x, y, 144, 10, words[pg.at], pg.moved * 3 + 1, 0, UI_PALE, 0);
  y += 13;
  int n = 0;
  if (pg.at == 0){
    /* How many of the war are won, and the three medals. */
    int many[5];
    char text[12];
    for (int k = 0; k < 5; ++k) many[k] = 0;
    for (int m = 1; m <= MISSIONS; ++m) ++many[fx_clamp(st.medal[m], 0, 4)];
    hud_tinted(f, ICON_SIGN_DONE, x, y + 2, many[0] < MISSIONS ? UI_READY : UI_DULL, 0);
    char* p = number_text(text, MISSIONS - many[0]);
    *p++ = '/';
    number_text(p, MISSIONS);
    hud_text(f, ICON_HEAD, x + 11, y - 1, text, many[0] < MISSIONS ? UI_WHITE : UI_DULL, 0);
    for (int k = 4; k > 1; --k){
      hud_icon(f, ICON_GEM_NONE + k, x + 60 + (4 - k) * 30, y, 0);
      number_text(text, many[k]);
      hud_text(f, ICON_HEAD, x + 73 + (4 - k) * 30, y - 1, text, many[k] ? UI_WHITE : UI_DULL, 0);
    }
  } else if (pg.at == 1) for (int c = 0; c < RACE_CUPS; ++c){
    int best = 0;
    for (int s = 0; s < 3; ++s) if (st.cup[c * 3 + s] && (!best || st.cup[c * 3 + s] < best)) best = st.cup[c * 3 + s];
    hud_tinted(f, ICON_SIGN_CROWN, x + c * 24, y + 2, cup_inks[best > 0 && best < 4 ? best : 0], 0);
  } else if (pg.at == 2){
    hud_text(f, ICON_SMALL, x, y + 3, "BEST", UI_SOFT, 0);
    ui_number(f, ICON_HEAD, x + 140, y, st.day[0], UI_GOAL, 0);
  } else if (pg.at == 4){
    for (int i = 0; i < PLANES; ++i) n += plane_open(i) != 0;
    for (int i = 0; i < PLANES; ++i) hud_tinted(f, ICON_SIGN_JET, x + i * 13, y + 1, i < n ? UI_CYAN : UI_FAINT, 0);
  }
}

/* The title: our plane beside the rows, and a pane that says what the chosen row leads to. */
static void title_draw(struct Frame* f){
  char* w[ROWS_MOST];
  int b = pg.beats, n = page_rows(w), in = 256 - ui_ease(b, 26);
  /* Our plane flies along on the right, leaning a little this way and that. */
  int sway = fx_sin(g_beats * 170), come = 256 - ui_ease(b - 10, 50);
  plane(f, me.fig ? me.fig : FIG_BIRD, 860 + (sway >> 6) + come * 8, -90 + (fx_sin(g_beats * 263) >> 8) + come, 3000 - come * 6, 0, DEGREES(-34) + (sway >> 4), DEGREES(4), DEGREES(-14) + (sway >> 3), g_paints[st.paint & 7], 1);
  hud_icon(f, ICON_TITLE, (VIEW_W - icon_width(ICON_TITLE)) / 2 + (in >> 1), 10 - (in >> 1), 0);
  if (b < 20) return;
  if (ui_unfold(f, 8, 96, 136, 5 + n * 16, PAGE_CUT, UI_RIM, b - 20)) rows_draw(f, 10, 98, 132, 16, w, n);
  if (ui_unfold(f, 156, 178, 158, 34, GLASS_TL | GLASS_BR | GLASS_CUT(8), 0, b - 26)) title_words(f, 164, 183);
  ui_right(f, ICON_SMALL, 314, 221, "a game by Claude Opus 5.6", UI_SOFT, 0);
}

/* The open page over the land, or over the shutters while the eye goes elsewhere. */
void menu_draw(struct Frame* f){
  if (!pg.page) return;
  /* The shutters: two dark leaves with a bright edge that meet in the middle. */
  if (pg.shutter && !menu_over_flight()){
    int half = VIEW_H / 2 * pg.shutter / SHUTTER_BEATS;
    f->effort_most = 1;
    f->covered = pg.shutter == SHUTTER_BEATS;
    hud_box(f, 0, 0, VIEW_W, half, UI_DARK, 0);
    hud_box(f, 0, VIEW_H - half, VIEW_W, half, UI_DARK, 0);
    hud_box(f, 0, half - 1, VIEW_W, 1, UI_CYAN, 0);
    hud_box(f, 0, VIEW_H - half, VIEW_W, 1, UI_CYAN, 0);
    /* While they are shut a light runs to and fro: somebody is looking for the place. */
    if (pg.shutter == SHUTTER_BEATS && (pg.page == PAGE_WAR || pg.page == PAGE_RACES)){
      int run = g_beats * 3 % 240;
      run = run > 120 ? 240 - run : run;
      hud_box(f, 100, 88, 121, 1, UI_FAINT, 0);
      hud_box(f, 96 + run, 87, 9, 3, UI_CYAN, 0);
      ui_middle(f, ICON_SMALL, 160, 74, "SCANNING", UI_SOFT, 0);
    }
  }
  switch (pg.page){
    case PAGE_TITLE: title_draw(f); break;
    case PAGE_WAR: war_draw(f); break;
    case PAGE_BRIEF: brief_draw(f); break;
    case PAGE_RESULT: result_draw(f); break;
    case PAGE_RACES: races_draw(f); break;
    case PAGE_FINISH: finish_draw(f); break;
    case PAGE_CUP: cup_draw(f); break;
    case PAGE_DAY: day_draw_page(f); break;
    case PAGE_HANGAR: hangar_draw(f); break;
    case PAGE_PAUSE: pause_draw(f); break;
    case PAGE_SETTINGS: settings_draw(f); break;
    case PAGE_KEYS: keys_draw(f); break;
  }
  /* The only thing that a player has to know of the files. */
  if (save_failed() && (pg.page == PAGE_TITLE || pg.page == PAGE_PAUSE)){
    ui_pane(f, 0, 0, VIEW_W, 12, GLASS_RED, 0);
    ui_middle(f, ICON_SMALL, 160, 2, "THE DISK IS FULL: NOTHING IS SAVED.", UI_WHITE, 0);
  }
}
