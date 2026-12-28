/* The pages of the Grand Prix (gp_page.h): what to drive, with which car, how fast; the pause; who has come in how, what
 * that makes in the cup, and the trophy at its end. From the title to the countdown it takes four times the same key.
 *
 * Behind every page stands the world: before a race the car that is chosen, with the eye going round it, after a race the
 * same car rolling out. The pages lie over it as dark glass with thin lit edges, like the display of a car radio. */
#include "../crt/string.h"
#include "gp_page.h"
#include "panel.h"
#include "figures.h"
#include "menu.h"
#include "save.h"

#define MODE_CUP 0
#define MODE_RACE 1
#define MODE_CLOCK 2
#define MODE_LAST 3
#define MODES 4

static int page;
static int beats;                    /* since it was opened */
static int mode;
static int cup;                      /* 0..3, */
static int line;                     /* and which of its tracks; in the last lamp: which way */
static int car_;                     /* which of g_drivers */
static int class;
static int at;                       /* the line of the pause */
static int round_;                   /* of the cup, 0..3 */
static int moved;                    /* beats since something was chosen: it jumps a little */
static int way_;                     /* and to which side */

/* A race as it stands on the page. */
struct Row {
  int who;
  int time;                          /* beats, 0: it is not in yet and nobody knows */
  int gets;                          /* points for this race */
  int had;                           /* and what it had before it */
  int y;                             /* where the row is on the page, 1/16 of a point */
};
static struct Row rows[RACERS];
static int many;                     /* rows */
static int totals[DRIVERS];          /* in this cup, by driver */
static int last_place;               /* ours in the race before */
static int record;                   /* the last run was the best */
static int trophy_place;
static int opened = NONE;            /* the car that the last cup has unlocked */
static short points[RACERS] = {15, 12, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};

/* The two ways of the last lamp: a lap on each of five tracks, by their numbers. */
char g_tours[2][5] = {{0, 1, 3, 8, 12}, {4, 5, 6, 9, 14}};
static char* tour_names[2] = {"The Coast to the Tide", "The City to the Light"};

/* PRIX_*; PRIX_NONE while one drives. */
int prix_page(void){ return page; }

int prix_shows(void){ return page == PRIX_CAR || page == PRIX_CLASS || page == PRIX_HOME ? car_ : -1; }

/* The small sounds of the pages, all equally loud. */
static void sound(int which){ audio_effect(which, 150); }

/* Another page, from its beginning. */
static void turn_to(int next){
  page = next;
  beats = 0;
  moved = 100;
}

void prix_open(void){
  prix_save_read();
  mode = MODE_CUP;
  cup = fx_clamp(g_prix_save.cup, 0, CUPS - 1);
  car_ = prix_has(fx_clamp(g_prix_save.car, 0, DRIVERS - 1)) ? fx_clamp(g_prix_save.car, 0, DRIVERS - 1) : 0;
  class = fx_clamp(g_prix_save.class, 0, CLASSES - 1);
  line = 0;
  me.scene = 3;
  audio_music(MUSIC_GP_MENU);
  audio_layers(31);
  turn_to(PRIX_HOME);
}

/* Back to the title, and to the night as it was. */
static void leave(void){
  gp_stop();
  page = PRIX_NONE;
  if (save_read()) save_new();
  me.burning = (1 << st.lamps) - 1;
  me.car.magnets = me.car.skirt = me.car.wing = me.car.hold = me.car.fastest = me.car.floats = 0;
  me.car.grip = 256;
  me.car.v = 0;
  game_enter(st.station ? st.station_region : REGION_COAST, st.station ? -1 : 0);
  menu_open(PAGE_TITLE);
}

/* ---- Races ---- */

static int track_now(void){ return mode == MODE_CUP ? cup * 4 + round_ : mode == MODE_LAST ? g_tours[line][0] : cup * 4 + line; }

/* A track that has no file yet is driven on the one for trying things out. */
static void race(int track, int grid){
  if (gp_start(track, class, grid, mode == MODE_CLOCK, car_) && gp_start(TRACKS - 1, class, grid, mode == MODE_CLOCK, car_)){
    leave();
    return;
  }
  if (mode == MODE_LAST) gp_tour(g_tours[line], 5);
  if (mode == MODE_CLOCK) ghosts_open();
  record = 0;
  page = PRIX_NONE;
  beats = 0;
}

/* The first race of whatever has been chosen; from now on that is what the pages propose. */
static void begin(void){
  g_prix_save.car = car_;
  g_prix_save.class = class;
  g_prix_save.cup = cup;
  round_ = 0;
  last_place = 10;
  for (int i = 0; i < DRIVERS; ++i) totals[i] = 0;
  race(track_now(), last_place);
}

void prix_watch(int track){
  prix_open();
  mode = MODE_CUP;
  class = 1;
  cup = track / 4;
  round_ = track % 4;
  last_place = 10;
  for (int i = 0; i < DRIVERS; ++i) totals[i] = 0;
  race(track_now(), last_place);
  g_prix.shown = 1;
}

/* What has come of it, once for all: whoever is still on his way gets the time that he would need. */
static void take_down(void){
  struct Racer* us = &g_racers[0];
  many = g_prix.many;
  for (int i = 0; i < many; ++i){
    struct Racer* r = g_order[i];
    struct Row* w = &rows[i];
    int whole = g_lap.length / 256 * g_prix.laps;
    w->who = r->who;
    w->time = r->done ? r->done : r->gone > 0 ? fx_muldiv(g_prix.time, whole, fx_max(r->gone, 1)) : 0;
    w->gets = mode == MODE_CUP ? points[i] : 0;
    w->had = totals[r->who];
    w->y = i * 16;
    totals[r->who] += w->gets;
  }
  last_place = us->place;
  int t = g_lap.track;
  record = 0;
  if (us->lap_best && (!g_prix_save.lap[t] || us->lap_best < g_prix_save.lap[t])) g_prix_save.lap[t] = us->lap_best;
  if (mode == MODE_CLOCK && us->done && (!g_prix_save.total[t] || us->done < g_prix_save.total[t])){
    g_prix_save.total[t] = us->done;
    record = 1;
  }
  if (mode == MODE_CLOCK && us->done) ghosts_done(us->done, record);
  if (mode == MODE_LAST && (!g_prix_save.out[line] || g_prix.place < g_prix_save.out[line])) g_prix_save.out[line] = g_prix.place;
  g_prix_save.races += 1;
  prix_save_write();
  audio_music(MUSIC_GP_RESULTS);
  audio_layers(31);
  int place = mode == MODE_LAST ? g_prix.place : us->place;
  audio_effect(record ? SFX_GP_RECORD : place == 1 ? SFX_GP_WIN : place < 4 ? SFX_GP_PODIUM : SFX_GP_BACK, 235);
}

/* Our place by the points of the cup; whoever has as many as we stands behind us. */
static int cup_place(void){
  int p = 1;
  for (int i = 0; i < DRIVERS; ++i) if (i != car_ && totals[i] > totals[car_]) ++p;
  return p;
}

/* On from the results: the table, the next race, the trophy, the home page. */
static void go_on(void){
  if (page == PRIX_RESULT && mode == MODE_CUP){
    turn_to(PRIX_TABLE);
    return;
  }
  if (page == PRIX_TABLE){
    if (round_ < 3){
      ++round_;
      race(track_now(), last_place);
      return;
    }
    trophy_place = cup_place();
    int had = 0;
    for (int i = 0; i < DRIVERS; ++i) had |= prix_has(i) << i;
    int* best = &g_prix_save.trophy[class * CUPS + cup];
    if (!*best || trophy_place < *best) *best = trophy_place;
    opened = NONE;
    for (int i = 0; i < DRIVERS; ++i) if (prix_has(i) && !(had >> i & 1)) opened = i;
    prix_save_write();
    audio_effect(trophy_place < 4 ? SFX_GP_CUP_WIN : SFX_GP_BACK, 245);
    turn_to(PRIX_TROPHY);
    return;
  }
  gp_stop();
  me.scene = 3;
  audio_music(MUSIC_GP_MENU);
  audio_layers(31);
  turn_to(PRIX_HOME);
}

/* A beat of the race, with the pages waiting behind it: the pause, and the results some seconds after we are in, or sooner with
 * the key that says yes. */
void prix_race(struct Input* in){
  if (in->pressed & IN_MENU && g_prix.phase != GP_OVER){
    turn_to(PRIX_PAUSE);
    at = 0;
    sound(SFX_MENU_PICK);
    return;
  }
  game_beat(in);
  if (mode == MODE_CLOCK && g_prix.phase == GP_RACE) ghosts_beat();
  if (g_prix.phase == GP_OVER && (g_prix.beats > 190 || (g_prix.beats > 60 && in->pressed & IN_OK))){
    take_down();
    turn_to(PRIX_RESULT);
  }
}

/* ---- A beat of a page ---- */

static void step(int* what, int by, int most){
  *what = (*what + by + most) % most;
  moved = 0;
  way_ = by;
  sound(SFX_MENU_MOVE);
}

/* What to drive. `at` says to the pictures whether the upper row is meant. */
static void home(struct Input* in, int dx, int dy){
  /* The upper row says what to drive: with the keys for a jump aside from anywhere, or going up to it. */
  static int row = 1;
  if (beats < 2) row = 1;
  if (in->pressed & (IN_SHUNT_L | IN_SHUNT_R)){
    step(&mode, in->pressed & IN_SHUNT_L ? -1 : 1, MODES);
    line = 0;
  } else if (row == 0){
    if (dx){
      step(&mode, dx, MODES);
      line = 0;
    }
    if (dy > 0) row = 1, sound(SFX_MENU_MOVE);
  } else if (mode == MODE_LAST){
    if (dx) step(&line, dx, 2);
    if (dy < 0) row = 0, sound(SFX_MENU_MOVE);
  } else {
    if (dx) step(&cup, dx, CUPS);
    if (dy < 0 && (mode == MODE_CUP || line == 0)) row = 0, sound(SFX_MENU_MOVE);
    else if (dy && mode != MODE_CUP) line = fx_clamp(line + dy, 0, 3), moved = 0, sound(SFX_MENU_MOVE);
  }
  at = row;
  if (in->pressed & IN_OK && beats > 6){
    sound(SFX_MENU_PICK);
    turn_to(PRIX_CAR);
  } else if (in->pressed & IN_MENU){
    sound(SFX_MENU_BACK);
    leave();
  }
}

/* Whoever begins again stands at the same place of the row as before; a tour begins again at its first track. */
static void pause(struct Input* in, int dy){
  if (dy) step(&at, dy, 3);
  if (in->pressed & IN_MENU || (in->pressed & IN_OK && at == 0)){
    sound(SFX_MENU_BACK);
    page = PRIX_NONE;
  } else if (in->pressed & IN_OK && beats > 6){
    sound(SFX_MENU_PICK);
    if (at == 1) race(g_prix.tour ? g_tours[line][0] : g_lap.track, mode == MODE_CLOCK ? 1 : last_place);
    else {
      gp_stop();
      me.scene = 3;
      audio_music(MUSIC_GP_MENU);
      audio_layers(31);
      turn_to(PRIX_HOME);
    }
  }
}

void prix_beat(struct Input* in){
  int dx = in->pressed & IN_RIGHT ? 1 : in->pressed & IN_LEFT ? -1 : 0;
  int dy = in->pressed & (IN_DOWN | IN_BRAKE) ? 1 : in->pressed & (IN_UP | IN_GAS) ? -1 : 0;
  beats += 1;
  moved += 1;
  /* Whoever says yes while a page still comes in means it: it counts as soon as the page is there. */
  static int early;
  if (beats <= 6) early = beats > 1 && early ? 1 : (in->pressed & IN_OK) != 0;
  else if (beats == 7 && early) in->pressed |= IN_OK, early = 0;
  if (page == PRIX_HOME) home(in, dx, dy);
  else if (page == PRIX_CAR){
    if (dx + dy) step(&car_, dx + dy, DRIVERS);
    if (in->pressed & IN_MENU){
      sound(SFX_MENU_BACK);
      turn_to(PRIX_HOME);
    } else if (in->pressed & IN_OK && beats > 6){
      if (prix_has(car_)){
        sound(SFX_MENU_PICK);
        /* Times can only be compared if all are driven at the same speed. */
        if (mode == MODE_CLOCK){
          class = 1;
          begin();
        } else turn_to(PRIX_CLASS);
      } else sound(SFX_OVERDRIVE_OFF);
    }
  } else if (page == PRIX_CLASS){
    if (dx + dy) step(&class, dx + dy, CLASSES);
    if (in->pressed & IN_MENU){
      sound(SFX_MENU_BACK);
      turn_to(PRIX_CAR);
    } else if (in->pressed & IN_OK && beats > 6){
      sound(SFX_STARTER);
      begin();
    }
  } else if (page == PRIX_PAUSE) pause(in, dy);
  else {
    /* The race runs out behind the results. */
    struct Input none;
    none.held = none.pressed = none.turn = 0;
    if (gp_runs()) game_beat(&none);
    if (page == PRIX_TABLE){
      if (beats > 40 && beats <= 100 && beats % 4 == 0) audio_effect(SFX_GP_POINT_TICK, 140);
      if (beats == 104) audio_effect(SFX_GP_POINTS_DONE, 200);
    }
    if (in->pressed & (IN_OK | IN_MENU) && beats > (page == PRIX_TROPHY ? 90 : 25)){
      if (page == PRIX_TABLE && beats < 130) beats = 130;       /* first let it be counted */
      else {
        sound(SFX_MENU_PICK);
        go_on();
      }
    }
  }
}

/* ---- Pictures ---- */

/* What a page is written on: dark glass, amber where it is lit. */
#define EDGE INK_AMBER
#define EDGE_FAINT 0x977

/* The keys that count on this page, at its foot: what the first does, and the way back. */
static void foot(struct Frame* f, char* what){
  pane_draw(f, 0, 215, VIEW_W, 21, 0x211, EDGE_FAINT, 0);
  hud_icon(f, beats >> 5 & 1 ? ICON_KEY_SPACE_DOWN : ICON_KEY_SPACE, 10, 219, 0);
  ink_text(f, ICON_NOTE, 52, 222, what, INK_WHITE, 0);
  hud_icon(f, ICON_KEY_P, 276, 219, 0);
  ink_text(f, ICON_NOTE, 293, 222, "Back", INK_SOFT, 0);
}

/* A headline that brakes as it comes in. */
static void headline(struct Frame* f, int icon, int x, int y){ hud_icon(f, icon, x - (256 - ease_in(beats, 14)), y, 0); }

/* The picture for the best place in a cup; none from the fourth on. */
static int trophy(int place){ return place == 1 ? ICON_TROPHY_GOLD : place == 2 ? ICON_TROPHY_SILVER : place == 3 ? ICON_TROPHY_BRONZE : ICON_TROPHY_NONE; }

/* Gold, silver, bronze, and a quiet one for all others. */
static int place_ink(int place){ return place == 1 ? 0x5DF : place == 2 ? 0xFEE : place == 3 ? 0x6AF : INK_SOFT; }

/* The four ways to race, and a light that glides under the one that is meant. */
static void tabs(struct Frame* f){
  static short word[MODES] = {ICON_SAY_CUPS, ICON_SAY_RACES, ICON_SAY_CLOCK, ICON_SAY_LAST};
  static int lit, seen;
  int all = 0, x = 0, goal = 0;
  for (int i = 0; i < MODES; ++i) all += icon_width(word[i]);
  int gap = (VIEW_W - 28 - all) / (MODES - 1);
  for (int i = 0; i < mode; ++i) goal += icon_width(word[i]) + gap;
  goal = (goal + 14) * 16;
  if (beats < 3 || g_beats - seen > 12) lit = goal;
  for (int n = fx_min(g_beats - seen, 12); n > 0; --n) lit += (goal - lit) / 3 + (goal > lit) - (goal < lit);
  if (fx_abs(goal - lit) < 8) lit = goal;
  seen = g_beats;
  pane_draw(f, 0, 38, VIEW_W, 20, GLASS_DUSK, EDGE_FAINT, 0);
  pane_draw(f, (lit >> 4) - 6, 38, icon_width(word[mode]) + 10, 20, at == 0 ? 0x347 : GLASS_WARM, at == 0 && beats >> 3 & 1 ? INK_WHITE : EDGE, 1);
  x = 14;
  for (int i = 0; i < MODES; ++i){
    if (i == mode) hud_icon(f, word[i], x, 42, 0);
    else hud_tinted(f, word[i], x, 42, 0x978, 0);
    x += icon_width(word[i]) + gap;
  }
}

/* The cups as cassettes. The one that is meant is lifted out, and its reels turn. */
static void cassettes(struct Frame* f){
  for (int i = 0; i < CUPS; ++i){
    int x = 14 + i * 75, lit = i == cup, since = beats - i * 3;
    int y = 72 - (lit ? 5 + (moved < 8 ? (8 - moved) / 2 : 0) : 0) + (256 - ease_in(since, 12)) / 3;
    hud_icon(f, ICON_CUP_LAMP + i * 2 + lit, x, y, 0);
    if (lit) for (int k = 0; k < 2; ++k) hud_icon(f, ICON_REEL_0 + (beats >> 2 & 3), x + 10 + k * 32, y + 10, 0);
    else hud_dim(f, x, y, 66, 44, 8);
    if (mode == MODE_CUP) for (int c = 0; c < CLASSES; ++c) hud_icon(f, trophy(g_prix_save.trophy[c * CUPS + i]), x + 8 + c * 18, 117, lit ? 0 : 6);
  }
}

/* A view of a track in a bright frame, its plan in the corner. A new one is pushed in from the side. */
static void card(struct Frame* f, int track, int x, int y, int fresh){
  hud_box(f, x - 2, y - 2, 100, 64, fresh < 6 ? INK_WHITE : 0x9CF, 0);
  hud_icon(f, ICON_TRACK_CORNICHE + track, x, y, 0);
  hud_box(f, x + 47, y + 19, 49, 41, 0x311, 5);
  hud_icon(f, ICON_PLAN_CORNICHE + track, x + 48, y + 20, 0);
}

/* The last lamp: two ways through five regions. Under each stretch stands how many begin it; between them are the pumps at
 * which two have to stay. */
static void ways_draw(struct Frame* f){
  for (int i = 0; i < 2; ++i){
    int y = 66 + i * 74, lit = i == line;
    if (!pane_opens(f, 10, y, 300, 68, lit ? GLASS_WARM : GLASS_DUSK, lit ? EDGE : EDGE_FAINT, 0, beats - i * 4)) continue;
    if (lit) hud_tinted(f, ICON_SIGN_POINTER, 16 + (fx_sin(beats * 900) >> 13), y + 5, INK_WHITE, 0);
    ink_text(f, ICON_SPORT, 28, y + 3, tour_names[i], lit ? INK_GOLD : INK_SOFT, 0);
    if (g_prix_save.out[i]) hud_icon(f, trophy(g_prix_save.out[i]), 288, y + 3, 0);
    for (int k = 0; k < 5; ++k){
      int x = 14 + k * 59, on = lit && beats / 24 % 6 == k;
      if (lit) hud_icon(f, ICON_PLAN_CORNICHE + g_tours[i][k], x, y + 16, 0);
      else hud_tinted(f, ICON_PLAN_CORNICHE + g_tours[i][k], x, y + 16, 0xA99, 0);
      ink_number(f, ICON_NOTE, x + 28, y + 57, 12 - 2 * k, on ? INK_WHITE : lit ? INK_AMBER : INK_DULL);
      if (k < 4) hud_tinted(f, ICON_SIGN_PUMP, x + 47, y + 32, on ? INK_WHITE : lit ? 0x57F : INK_DULL, 0);
    }
  }
  foot(f, "At every pump the last two are out");
}

static void home_draw(struct Frame* f){
  hud_dim(f, 0, 0, VIEW_W, VIEW_H, 7);
  headline(f, ICON_SAY_GRAND_PRIX, 12, 8);
  tabs(f);
  if (mode == MODE_LAST){
    ways_draw(f);
    return;
  }
  cassettes(f);
  if (pane_opens(f, 8, 136, 304, 77, GLASS_DUSK, EDGE, 0, beats - 6)){
    int shown = mode == MODE_CUP ? beats / 70 % 4 : line, fresh = mode == MODE_CUP ? beats % 70 : moved;
    /* In a cup nobody chooses a row: a small head runs down the list and says which view that is, it is no bar. */
    if (mode == MODE_CUP) hud_tinted(f, ICON_SIGN_RIGHT, 13, 151 + shown * 16, INK_GOLD, 0);
    else row_light(f, 100 + mode, 11, 146 + shown * 16, 190, 15, GLASS_WARM, at ? EDGE : EDGE_FAINT);
    for (int i = 0; i < 4; ++i){
      int t = cup * 4 + i, lit = i == shown;
      ink_number(f, ICON_NOTE, 28, 151 + i * 16, i + 1, lit ? INK_GOLD : INK_DULL);
      ink_name(f, 33, 147 + i * 16, 164, g_tracks[t].name, lit || mode == MODE_CUP ? INK_WHITE : INK_SOFT);
    }
    int t = cup * 4 + shown, best = mode == MODE_CLOCK ? g_prix_save.total[t] : g_prix_save.lap[t];
    card(f, t, 209, 141, fresh);
    /* Under the picture: our best run, or the best lap that we have ever driven here. */
    char text[16];
    ink_text(f, ICON_NOTE, 209, 204, mode == MODE_CLOCK ? "BEST" : "LAP", INK_COOL, 0);
    if (best) time_text(text, best);
    else words_text(text, "-:--.--");
    if (mode == MODE_CLOCK && best) ink_right(f, ICON_SPORT, 307, 200, text, INK_GOOD);
    else ink_right(f, ICON_NOTE, 305, 204, text, best ? INK_GOOD : INK_DULL);
  }
  headline(f, ICON_SAY_LAMP_CUP + cup, 14, 127);
  foot(f, mode == MODE_CLOCK ? "Alone, with three pushes" : mode == MODE_CUP ? "Four races, one trophy" : "One race");
}

/* What a car can do, in one bar; the bar runs to its new length. */
static void quality(struct Frame* f, int y, char* what, int k, int n, int ink){
  static int shown[3];
  int goal = fx_clamp(n, 1, 9) * 256 / 9, d = goal - shown[k];
  shown[k] += d / 5 + (d > 0) - (d < 0);
  ink_right(f, ICON_NOTE, 222, y, what, INK_COOL);
  gauge_draw(f, 227, y, 80, 7, shown[k], 0, ink, 9);
}

/* Which car: its driver's name in large letters, a line about them, three bars, and while it is locked the cup that opens
 * it. */
static void car_draw_page(struct Frame* f){
  static char* prizes[5] = {"", "For whoever wins the Lamp Cup.", "For whoever wins the Neon Cup.", "For whoever wins the Snow Cup.", "For whoever wins the Midnight Cup."};
  static char* says[DRIVERS] = {"Knows no fear yet.", "Never spills a drop.", "Has the right of way.", "Six wheels, one heart.", "Two on one saddle.", "The post must get through.",
                                "Would rather be at sea.", "Has been here before.", "Leaves on the hour.", "Tows you, if need be.", "Good boy.", "And now, the traffic."};
  struct Driver* w = &g_drivers[car_];
  int has = prix_has(car_), slide = moved < 8 ? (8 - moved) * 6 * way_ : 0;
  pane_draw(f, 0, 0, VIEW_W, 30, GLASS_DUSK, 0, 0);
  hud_box(f, 0, 30, VIEW_W, 1, EDGE, 0);
  headline(f, ICON_SAY_YOUR_CAR, 12, 8);
  /* What it is for. */
  static char* cups[4] = {"for the Lamp Cup", "for the Neon Cup", "for the Snow Cup", "for the Midnight Cup"};
  ink_text(f, ICON_NOTE, 14, 36, mode == MODE_CUP ? cups[cup] : mode == MODE_LAST ? "for the Last Lamp" : g_tracks[track_now()].name, INK_AMBER, 0);
  /* Twelve plates in the colours of their drivers; the chosen one is taller. */
  for (int i = 0; i < DRIVERS; ++i){
    int here = i == car_, x = 164 + i * 12;
    if (here) hud_box(f, x - 1, 5, 10, 20, beats >> 3 & 1 ? INK_WHITE : INK_AMBER, 0);
    hud_box(f, x, here ? 6 : 10, 8, here ? 18 : 10, 0x211, 0);
    hud_box(f, x + 1, here ? 7 : 11, 6, here ? 16 : 8, prix_has(i) ? g_drivers[i].ink : 0x322, 0);
    if (!prix_has(i)) hud_tinted(f, ICON_SIGN_LOCKED, x, 10, INK_AMBER, here ? 0 : 3);
  }
  pane_draw(f, 0, 166, VIEW_W, 49, GLASS_DUSK, w->ink, 0);
  hud_tinted(f, ICON_NAME_0 + car_, 14 + slide, 172, has ? w->ink : 0x988, 0);
  if (!has) hud_tinted(f, ICON_SIGN_LOCKED, 24 + icon_width(ICON_NAME_0 + car_), 177, INK_AMBER, 0);
  ink_lines(f, 16, 197, 164, has ? says[car_] : prizes[w->prize], has ? INK_PALE : INK_GOLD);
  quality(f, 173, "PACE", 0, 5 + w->pace, w->ink);
  quality(f, 187, "BENDS", 1, 5 + w->holds, w->ink);
  quality(f, 201, "WEIGHT", 2, w->heavy / 70 + 1, w->ink);
  int push = beats >> 4 & 1;
  hud_icon(f, ICON_KEY_LEFT, 10 - push, 92, 0);
  hud_icon(f, ICON_KEY_RIGHT, 298 + push, 92, 0);
  foot(f, has ? "This one" : "Not yet");
}

/* How fast: three panes under each other, each with its share of the full speed and, for a cup, the trophy won in it. */
static void class_draw(struct Frame* f){
  static char* what[CLASSES] = {"All drive gently. Learn the roads.", "All drive fast, and mean it.", "All drive furiously. No mercy, no brakes."};
  static short ink[CLASSES] = {0x57F, 0xFC6, 0xE6B};
  static short share[CLASSES] = {184, 216, 256};
  hud_dim(f, 0, 0, VIEW_W, VIEW_H, 8);
  pane_draw(f, 0, 0, VIEW_W, 30, GLASS_DUSK, 0, 0);
  hud_box(f, 0, 30, VIEW_W, 1, EDGE, 0);
  headline(f, ICON_SAY_CLASS, 12, 8);
  row_light(f, 110, 26, 40 + class * 57, 268, 52, GLASS_WARM, ink[class]);
  for (int i = 0; i < CLASSES; ++i){
    int y = 40 + i * 57, lit = i == class, in = (256 - ease_in(beats - i * 4, 14)) * 2;
    if (!lit) pane_draw(f, 36 + in, y, 248, 52, GLASS_DUSK, EDGE_FAINT, 1);
    if (lit) hud_icon(f, ICON_SAY_EVENING + i, 50 + in, y + 7, 0);
    else hud_tinted(f, ICON_SAY_EVENING + i, 50 + in, y + 7, 0xA9A, 0);
    gauge_draw(f, fx_min(176 + in, 236), y + 11, 80, 9, lit ? share[i] * ease_in(moved, 16) >> 8 : share[i], 0, lit ? ink[i] : 0x977, 10);
    ink_text(f, ICON_NOTE, 52, y + 34, what[i], lit ? INK_WHITE : INK_DULL, 0);
    if (mode == MODE_CUP) hud_icon(f, trophy(g_prix_save.trophy[i * CUPS + cup]), 268, y + 31, lit ? 0 : 5);
  }
  foot(f, "Start");
}

/* Three rows over the race that stands still. */
static void pause_draw(struct Frame* f){
  static char* w[3] = {"DRIVE ON", "BEGIN AGAIN", "LEAVE THE RACE"};
  hud_dim(f, 0, 0, VIEW_W, VIEW_H, 8);
  if (!pane_opens(f, 64, 62, 180, 108, GLASS_DUSK, EDGE, 1, beats)) return;
  hud_icon(f, ICON_SAY_PAUSE, 162 - icon_width(ICON_SAY_PAUSE) / 2, 72, 0);
  row_light(f, 120, 72, 105 + at * 20, 172, 17, GLASS_WARM, EDGE);
  hud_tinted(f, ICON_SIGN_POINTER, 80 + (fx_sin(beats * 900) >> 13), 108 + at * 20, INK_WHITE, 0);
  for (int i = 0; i < 3; ++i) ink_text(f, ICON_SPORT, 95, 106 + i * 20, w[i], i == at ? INK_GOLD : INK_SOFT, 0);
}

/* One row of a list: place, colour, name, and what stands at its right. It comes in from the left when `since` begins. */
static void row_draw(struct Frame* f, int y, int place, int who, char* gap, char* sum, char* more, int since){
  char text[8];
  int ours = who == car_, x = 14 - (256 - ease_in(since, 10)) / 2;
  if (since < 0) return;
  if (ours) pane_draw(f, x - 6, y - 1, 208, 15, GLASS_WARM, EDGE, 1);
  number_text(text, place);
  ink_right(f, ICON_SPORT, x + 22, y, text, place_ink(place));
  hud_box(f, x + 26, y + 3, 4, 8, g_drivers[who].ink, 0);
  ink_text(f, ICON_SPORT, x + 34, y, g_drivers[who].name, ours ? INK_WHITE : 0xEDD, 0);
  if (gap) ink_right(f, ICON_NOTE, x + 152, y + 4, gap, ours ? INK_WHITE : INK_COOL);
  if (more) ink_right(f, ICON_NOTE, x + 160, y + 4, more, INK_GOOD);
  if (sum) ink_right(f, ICON_SPORT, x + 198, y, sum, ours ? INK_GOLD : INK_AMBER);
}

/* Our place, large, beside the list. */
static void place_beside(struct Frame* f, int place, int since){
  if (since < 0) return;
  int icon = ICON_TALL_1 + fx_clamp(place, 1, 12) - 1;
  hud_icon(f, icon, 268 - icon_width(icon) / 2 + (256 - ease_in(since, 12)) / 2, 160, 0);
}

/* A run against the clock: three times one under the other. */
static void clock_draw(struct Frame* f){
  int t = g_lap.track;
  char text[16];
  headline(f, record ? ICON_SAY_RECORD : ICON_SAY_CLOCK, 20, 34);
  if (!pane_opens(f, 12, 56, 200, 98, GLASS_DUSK, record ? INK_GOOD : EDGE, 1, beats)) return;
  ink_text(f, ICON_SPORT, 28, 62, g_tracks[t].name, INK_WHITE, 0);
  for (int i = 0; i < 3; ++i){
    static char* what[3] = {"THIS RUN", "BEST RUN", "BEST LAP"};
    int n = i ? i == 1 ? g_prix_save.total[t] : g_prix_save.lap[t] : g_racers[0].done, y = 84 + i * 21;
    if (beats < 14 + i * 12) break;
    /* The clock of this run counts up to where it has stopped. */
    if (!i && beats < 44) n = n / 30 * (beats - 14);
    ink_text(f, ICON_NOTE, 27, y + 4, what[i], INK_COOL, 0);
    time_text(text, n);
    ink_right(f, ICON_SPORT, 198, y, text, !i && record && beats >> 3 & 1 ? INK_GOOD : i ? INK_AMBER : INK_WHITE);
  }
  foot(f, "Next");
}

/* The end of a tour: at which pump it was over for us, or that nobody else burns any more. */
static void out_draw(struct Frame* f){
  int first = g_prix.place == 1;
  int word = first ? ICON_SAY_BIG_WINNER : ICON_SAY_BIG_OUT;
  if (first) confetti_draw(f, beats, 70);
  hud_icon(f, word, 160 - icon_width(word) / 2 + 256 - ease_in(beats, 14), 40, 0);
  if (!pane_opens(f, 70, 80, 180, 74, GLASS_DUSK, first ? INK_GOLD : INK_BAD, 1, beats - 10)) return;
  int icon = ICON_TALL_1 + fx_clamp(g_prix.place, 1, 12) - 1;
  hud_icon(f, icon, 164 - icon_width(icon) / 2, 84, 0);
  for (int k = 0; k < 5; ++k){
    /* Five pumps; those that we have got past burn. */
    int past = g_prix.place <= 10 - 2 * k;
    hud_tinted(f, ICON_SIGN_PUMP, 104 + k * 24, 138, past && beats > 20 + k * 6 ? INK_GOOD : INK_DULL, 0);
  }
  foot(f, "Next");
}

/* Who has come in how, with the time behind the first; a run against the clock and a tour have pages of their own. */
static void result_draw(struct Frame* f){
  char gap[12], gets[8];
  if (mode == MODE_CLOCK){
    clock_draw(f);
    return;
  }
  if (mode == MODE_LAST){
    out_draw(f);
    return;
  }
  if (pane_opens(f, 0, 26, 220, 189, GLASS_DUSK, EDGE, 0, beats)) for (int i = 0; i < many; ++i){
    struct Row* w = &rows[i];
    int late = i ? w->time - rows[0].time : 0;
    if (!w->time) gap[0] = 0;
    else if (!i) time_text(gap, w->time);
    else gap_text(gap, late);
    gets[0] = '+';
    number_text(gets + 1, w->gets);
    row_draw(f, 38 + i * 15 - i / 2, i + 1, w->who, gap, mode == MODE_CUP ? gets : NULL, NULL, beats - 8 - i * 4);
  }
  headline(f, ICON_SAY_RESULTS, 12, 14);
  place_beside(f, last_place, beats - 20);
  foot(f, mode == MODE_CUP ? "To the points" : "Next");
}

/* First what everybody had, then the points of this race run in, then the rows change places. */
static void table_draw(struct Frame* f){
  static int rank[RACERS];
  int counted = fx_clamp((beats - 40) * 256 / 60, 0, 256), ours = 0;
  char now[8], gets[8];
  int open = pane_opens(f, 0, 26, 220, 189, GLASS_DUSK, INK_COOL, 0, beats);
  for (int i = 0; i < many; ++i){
    int better = 0;
    for (int k = 0; k < many; ++k){
      int a = beats < 104 ? rows[k].had : totals[rows[k].who], b = beats < 104 ? rows[i].had : totals[rows[i].who];
      if (a > b || (a == b && k < i)) ++better;
    }
    rank[i] = better;
  }
  for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < many; ++i){
    struct Row* w = &rows[i];
    /* Our row slides over the others. */
    if ((w->who == car_) != pass) continue;
    if (pass) ours = rank[i] + 1;
    if (beats <= 1) w->y = rank[i] * 16;
    else w->y += fx_clamp(rank[i] * 16 - w->y, -8, 8);
    int left = w->gets - w->gets * counted / 256;
    number_text(now, w->had + w->gets - left);
    gets[0] = '+';
    number_text(gets + 1, left);
    /* A row that is on its way covers those that it passes. */
    if (open && w->y != rank[i] * 16) hud_box(f, 6, 36 + w->y * 29 / 32, 208, 14, 0x322, 2);
    if (open) row_draw(f, 38 + w->y * 29 / 32, rank[i] + 1, w->who, NULL, now, left ? gets : NULL, beats);
  }
  headline(f, ICON_SAY_STANDINGS, 12, 14);
  /* Which race of the four it was: lamps that go on. */
  for (int k = 0; k < 4; ++k) hud_icon(f, k <= round_ ? ICON_BULB_1 : ICON_BULB_0 + 3, 236 + k * 16, 30, k <= round_ ? 0 : 9);
  if (beats > 104) place_beside(f, ours, beats - 104);
  char text[40];
  if (round_ < 3) words_text(words_text(text, "Next: "), g_tracks[cup * 4 + round_ + 1].name);
  else words_text(text, "The trophy");
  foot(f, text);
}

/* The first three of the cup, by points; of two with as many we come first, then the lower number. */
static void first_three(int* best){
  int taken = 0;
  for (int i = 0; i < 3; ++i){
    best[i] = NONE;
    for (int k = 0; k < DRIVERS; ++k){
      if (taken >> k & 1 || (best[i] >= 0 && (totals[k] < totals[best[i]] || (totals[k] == totals[best[i]] && k != car_)))) continue;
      best[i] = k;
    }
    taken |= 1 << best[i];
  }
}

/* The first three stand on the podium. The trophy of this cup turns over our car, in gold, silver or bronze, and paper falls;
 * whoever comes fourth and later sees who has won it. */
static void trophy_draw(struct Frame* f){
  int won = trophy_place < 4;
  int best[3];
  first_three(best);
  gp_podium(f, best, won ? trophy_place - 1 : 0, cup, beats);
  if (won) confetti_draw(f, beats, 90);
  int word = ICON_SAY_LAMP_CUP + cup;
  pane_draw(f, 0, 10, VIEW_W, 26, GLASS_DUSK, place_ink(trophy_place), 0);
  hud_icon(f, word, 160 - icon_width(word) / 2 + 256 - ease_in(beats, 14), 16, 0);
  if (beats > 50){
    int icon = ICON_TALL_1 + fx_clamp(trophy_place, 1, 12) - 1;
    pane_draw(f, 0, 164, VIEW_W, 50, GLASS_DUSK, place_ink(trophy_place), 0);
    hud_icon(f, icon, 24 - (256 - ease_in(beats - 50, 12)), 166, 0);
    char text[16];
    words_text(number_text(text, totals[car_]), " POINTS");
    ink_text(f, ICON_SPORT, 116, 172, text, INK_WHITE, 0);
    hud_icon(f, ICON_SAY_EVENING + class, 116, 189, 0);
    hud_tinted(f, ICON_NAME_0 + car_, 306 - icon_width(ICON_NAME_0 + car_), 178, g_drivers[car_].ink, 0);
  }
  /* A car that this cup has unlocked. */
  if (opened != NONE && beats > 130 && pane_opens(f, 4, 42, 112, 30, GLASS_WARM, INK_GOLD, 1, beats - 130)){
    ink_middle(f, ICON_NOTE, 62, 45, "UNLOCKED", INK_GOLD);
    hud_tinted(f, ICON_NAME_0 + opened, 62 - icon_width(ICON_NAME_0 + opened) / 2, 55, g_drivers[opened].ink, 0);
  }
  if (beats > 90) foot(f, "Next");
}

int prix_aims(void){ return page == PRIX_CAR ? 34 : 0; }

void prix_draw(struct Frame* f){
  if (page == PRIX_NONE) return;
  if (page == PRIX_HOME) home_draw(f);
  else if (page == PRIX_CAR) car_draw_page(f);
  else if (page == PRIX_CLASS) class_draw(f);
  else if (page == PRIX_PAUSE) pause_draw(f);
  else if (page == PRIX_RESULT) result_draw(f);
  else if (page == PRIX_TABLE) table_draw(f);
  else trophy_draw(f);
}
