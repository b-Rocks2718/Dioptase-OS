/* What happens on the pages (menu.h): which row is chosen, what follows from it, which place of the land lies behind. How
 * they look is in pages.c. */
#include "crew.h"
#include "pages.h"
#include "hangar.h"
#include "save.h"
#include "scene.h"
#include "plat.h"
#include "mission.h"
#include "course.h"

int day_score_record(int points);

struct Pages pg;

#define SETTINGS_FILE "/skyforge2/settings.dat"
#define SETTINGS_MAGIC 0x5553464B
#define SETTINGS_WORDS 6             /* the magic, then the SETS values */
static int kept[SETTINGS_WORDS] = {SETTINGS_MAGIC, 6, 6, 1, 1, 0};

static int before;                   /* the page that keys, settings and hangar go back to */
static int before_at;                /* and the row there */
static int choice;                   /* the mission or the race that is to begin */

/* ---- What is known ---- */

int menu_page(void){ return pg.page; }
int menu_choice(void){ return choice; }
int menu_speed(void){ return pg.speed; }
int menu_trial(void){ return pg.trial; }

/* Keys and settings lie over the page from which one has come. */
static int under(void){ return pg.page == PAGE_KEYS || pg.page == PAGE_SETTINGS ? before : pg.page; }

int menu_over_flight(void){ return under() == PAGE_PAUSE || pg.page == PAGE_RESULT || pg.page == PAGE_FINISH; }

/* How many of the wanted missions are won; which these are goes into `g` (pages.h). */
int mission_gate(int m, struct Gate* g){
  int row = (m - 1) & 3, first = m - row;
  g->from = first;
  g->to = m == MISSIONS ? m - 1 : first + 2;
  g->want = 2;
  g->must = m == MISSIONS ? m - 1 : 0;
  if (row < 3){
    g->from = m < 5 ? 1 : first - 4;
    g->to = m < 5 ? 1 : first - 1;
    g->want = m == 1 ? 0 : m < 5 ? 1 : 3;
  }
  /* The last front has two fights at its end: THE WARDEN waits for one of the two before him. */
  if (m == MISSIONS - 1){
    g->from = first;
    g->to = first + 1;
    g->want = 1;
  }
  int won = 0, there = !g->must || st.medal[g->must];
  for (int i = g->from; i <= g->to; ++i) won += i != g->must && st.medal[i];
  return fx_min(won, g->want - (g->must > 0)) + (g->must && there);
}

/* Whether a mission may be flown: won before, or its gate is full. */
int mission_open(int m){
  struct Gate g;
  return m >= 1 && m <= MISSIONS && (st.medal[m] || mission_gate(m, &g) >= g.want);
}

int mission_next_one(int m){
  for (int k = 1; k < MISSIONS; ++k){
    int one = (m - 1 + k) % MISSIONS + 1;
    if (!st.medal[one] && mission_open(one)) return one;
  }
  return NONE;
}

/* All that can be flown, as bits. */
static int open_ones(void){
  int all = 0;
  for (int m = 1; m <= MISSIONS; ++m) all |= mission_open(m) << m;
  return all;
}

/* The two weapons that a mission's row names are lent for it. */
int weapon_open(int arm){
  if (st.arms >> arm & 1) return 1;
  struct MissionInfo* m = &g_missions[pg.chosen];
  return pg.page == PAGE_BRIEF && (arm == m->special[0] || arm == m->special[1]) ? 2 : 0;
}

int page_rows(char** w){
  int n = 0;
  if (pg.page == PAGE_TITLE){
    w[n++] = "WAR";
    w[n++] = "RACES";
    w[n++] = "THE LONG DAY";
    w[n++] = "FREE FLIGHT";
    w[n++] = "HANGAR";
    w[n++] = "SETTINGS";
    w[n++] = "KEYS";
    w[n++] = "LEAVE";
  } else if (pg.page == PAGE_PAUSE){
    w[n++] = "GO ON";
    w[n++] = "BEGIN AGAIN";
    w[n++] = "SETTINGS";
    w[n++] = "KEYS";
    w[n++] = g_mode == MODE_DAY ? "END THE DAY" : "GIVE UP";
    if (g_mode == MODE_FREE){
      w[1] = w[2];
      w[2] = w[3];
      w[3] = "TO THE TITLE";
      n = 4;
    }
  } else if (pg.page == PAGE_SETTINGS){
    w[n++] = "MUSIC";
    w[n++] = "SOUNDS";
    w[n++] = "THE ENEMY";
    w[n++] = "SHAKING";
    w[n++] = "KEY W";
    if (before == PAGE_TITLE){
      w[n++] = "MEND THE LAND";
      w[n++] = "CREDITS";
    }
    w[n++] = "BACK";
  } else if (pg.page == PAGE_BRIEF || (pg.page == PAGE_DAY && !pg.day_after)){
    w[n++] = "WEAPON";
    w[n++] = "WEAPON";
    w[n++] = "FLY";
  } else if (pg.page == PAGE_DAY){
    w[n++] = "AGAIN";
    w[n++] = "TO THE TITLE";
  } else if (pg.page == PAGE_HANGAR){
    w[n++] = "PLANE";
    w[n++] = "COLOUR";
    w[n++] = "WEAPON";
    w[n++] = "WEAPON";
    w[n++] = "BACK";
  } else if (pg.page == PAGE_FINISH){
    w[n++] = !pg.whole ? "AGAIN" : pg.raced < RACE_PER_CUP ? "NEXT RACE" : "THE CUP";
    w[n++] = "THE RACES";
  } else if (pg.page == PAGE_CUP) w[n++] = "THE RACES";
  else if (pg.page == PAGE_RESULT){
    if (mission.over > 0) w[n++] = mission.number < MISSIONS ? "NEXT MISSION" : "GO ON";
    w[n++] = "AGAIN";
    if (mission.over <= 0) w[n++] = "WEAPONS";
    if (mission.over <= 0 && !st.medal[mission.number] && mission_next_one(mission.number) != NONE) w[n++] = "OTHER MISSION";
    w[n++] = "THE WAR";
  }
  return n;
}

/* ---- Settings ---- */

/* Hands the settings to those who follow them. */
static void apply(void){
  static short skill[3] = {80, 128, 190};
  audio_levels(pg.settings[SET_MUSIC], pg.settings[SET_SOUNDS]);
  g_shakes = pg.settings[SET_SHAKE];
  g_invert = pg.settings[SET_INVERT];
  g_skill = skill[fx_clamp(pg.settings[SET_SKILL], 0, 2)];
}

void menu_settings_load(void){
  static int read[SETTINGS_WORDS];
  if (plat_read_file(SETTINGS_FILE, read, sizeof read) == (int)sizeof read && read[0] == SETTINGS_MAGIC) for (int i = 1; i <= SETS; ++i) kept[i] = read[i];
  static int most[SETS] = {8, 8, 2, 1, 1};
  for (int i = 0; i < SETS; ++i) pg.settings[i] = fx_clamp(kept[i + 1], 0, most[i]);
  pg.chosen = pg.speed = 1;
  apply();
}

/* Writes them into their file; a disk without room is noticed there. */
static void settings_keep(void){
  for (int i = 0; i < SETS; ++i) kept[i + 1] = pg.settings[i];
  plat_write_file(SETTINGS_FILE, kept, sizeof kept);
}

/* ---- Opening and shutting ---- */

static int seen = NONE;              /* the place behind the page: a mission, 100 + a race, or one of these */
#define PLACE_TOWERS 200
#define PLACE_FLIGHT 300             /* the flight itself */

/* A race is over: its points go to the cup, a cup's place into the book. */
static void finished(void){
  if (!race_over(&pg.result)) return;
  pg.shown = pg.race;
  if (!pg.whole) return;
  if (!pg.raced) for (int i = 0; i < RACE_PLANES; ++i) pg.standing[i] = 0;
  for (int i = 0; i < RACE_PLANES; ++i) pg.standing[pg.result.order[i]] += pg.result.pts[i];
  if (++pg.raced < RACE_PER_CUP) return;
  int place = 1, k = pg.cup * 3 + pg.speed, prize = 5 + fx_min(pg.cup, 2);
  for (int i = 1; i < RACE_PLANES; ++i) if (pg.standing[i] > pg.standing[0]) ++place;
  if (!st.cup[k] || place < st.cup[k]) st.cup[k] = place;
  if (place == 1 && !(st.planes >> prize & 1)){
    st.planes |= 1 << prize;
    pg.fresh = prize + 1;
  }
  g_keep = 1;
}

/* The one to fly next: the one that we have just given up or lost; else after the last that has been won, or one that was left
 * out. */
static void find_mission(void){
  int last = MISSIONS;
  while (last > 0 && !st.medal[last]) --last;
  int next = last ? mission_next_one(last) : 1;
  pg.chosen = next == NONE ? last : next;
  if (g_mode == MODE_WAR && mission.number >= 1 && mission.number <= MISSIONS && mission.over <= 0) pg.chosen = mission.number;
  pg.front = (pg.chosen - 1) / 4;
}

/* The page of what is flown now, from its beginning. */
static void show(int page){
  pg.page = page;
  pg.at = 0;
  pg.beats = pg.moved = pg.refused = pg.mends = 0;
  pg.looks = NONE;
}

/* The map of the war and the races share a piece that then just goes on. */
static void music(int piece){
  static int plays;
  if (piece == plays) return;
  plays = piece;
  audio_music(piece);
  if (piece) audio_layers(127);
}

/* What was lent for a mission goes back: two different ones of our own. */
static void own_weapons(void){
  for (int k = 0; k < 2; ++k)
    for (int a = 0; a < ARMS && (!(st.arms >> st.arm[k] & 1) || (k && st.arm[1] == st.arm[0])); ++a) st.arm[k] = a;
}

void menu_open(int page){
  int from = pg.page;
  show(page);
  if (page == PAGE_TITLE || page == PAGE_HANGAR || page == PAGE_DAY) own_weapons();
  if (page == PAGE_TITLE) music(MUSIC_TITLE);
  else if (page == PAGE_WAR){
    if (from != PAGE_BRIEF) find_mission();
    music(MUSIC_WAR_MAP);
  } else if (page == PAGE_RACES){
    /* On what has just been flown: a whole cup or one of its courses. */
    pg.at = from == PAGE_TITLE ? 1 : pg.whole ? 0 : pg.race % 4 + 1;
    pg.race = pg.cup * 4 + fx_clamp(pg.at - 1, 0, 3);
    music(MUSIC_WAR_MAP);
  } else if (page == PAGE_HANGAR){
    pg.plane = st.plane & 7;
    music(MUSIC_HANGAR);
  } else if (page == PAGE_FINISH) finished();
  else if (page == PAGE_CUP) audio_effect(SFX_FIRST_PLACE, 230);
  else if (page == PAGE_RESULT) pg.fresh = mission.unlocked;
  else if (page == PAGE_DAY){
    pg.day_after = g_mode == MODE_DAY && mission.number == 25 && mission.over;
    if (pg.day_after) day_score_record(mission.points);
    else {
      pg.at = 2;
      music(MUSIC_BRIEFING);
    }
  }
}

/* The small sounds of the pages, all equally loud. */
static void sound(int which){ audio_effect(which, 150); }

/* A page from which one comes back to this one. */
static void turn_to(int page){
  before = pg.page;
  before_at = pg.at;
  show(page);
  if (page == PAGE_HANGAR) menu_open(page);
}

/* Back from a page that was opened by turn_to, to the row from which one had gone there. */
static void turn_back(void){
  int at = before_at;
  if (pg.page == PAGE_HANGAR && before == PAGE_TITLE) menu_open(PAGE_TITLE);
  else show(before);
  pg.at = at;
  pg.beats = 60;
}

/* Off into something: the pages are shut. */
static int off(int what, int which){
  choice = which;
  pg.page = PAGE_NONE;
  pg.shutter = 0;
  seen = NONE;                       /* flying changes zone and light */
  music(MUSIC_NONE);
  return what;
}

/* One step back; the title is the last one. */
static int back(void){
  sound(SFX_MENU_BACK);
  if (pg.page == PAGE_SETTINGS) settings_keep();
  if (pg.page == PAGE_HANGAR) g_keep = 1;
  if (pg.page == PAGE_PAUSE){
    pg.page = PAGE_NONE;
    return MENU_FLIES_ON;
  }
  if (pg.page == PAGE_KEYS || pg.page == PAGE_SETTINGS || pg.page == PAGE_HANGAR) turn_back();
  else if (pg.page == PAGE_BRIEF) menu_open(PAGE_WAR);
  else if (pg.page == PAGE_RESULT){
    if (mission.number == MISSIONS && mission.over > 0) return off(MENU_END, 0);
    menu_open(PAGE_WAR);
    return MENU_BACK;
  } else if (pg.page == PAGE_FINISH || pg.page == PAGE_CUP){
    menu_open(PAGE_RACES);
    return MENU_BACK;
  } else {
    int flown = pg.page == PAGE_DAY && pg.day_after;
    int at = pg.page == PAGE_WAR ? 0 : pg.page == PAGE_RACES ? 1 : 2;
    menu_open(PAGE_TITLE);
    pg.at = at;
    pg.beats = flown ? 0 : 60;
    if (flown) return MENU_BACK;
  }
  return MENU_STAYS;
}

/* Nothing happens, and one sees and hears that. */
static int refuse(void){
  audio_effect(SFX_EMPTY, 170);
  pg.refused = 14;
  return MENU_STAYS;
}

/* Off into a mission; what its page will compare with is noted before. */
static int fly_mission(int m){
  pg.chosen = m;
  pg.best_before = st.best[m];
  pg.open_before = open_ones();
  return off(MENU_MISSION, m);
}

/* Off into a race: cup * 4 + course. */
static int fly_race(int which){
  pg.race = which;
  pg.cup = which / 4;
  return off(MENU_RACE, which);
}

/* The briefing of a mission: the weapons of its row are proposed. */
static void brief(int m){
  pg.chosen = m;
  pg.front = (m - 1) / 4;
  show(PAGE_BRIEF);
  pg.at = 2;
  st.arm[0] = g_missions[m].special[0];
  st.arm[1] = g_missions[m].special[1];
  if (st.arm[0] == st.arm[1]) st.arm[1] = st.arm[0] == ARM_BOMBS ? ARM_MISSILES : ARM_BOMBS;
  music(MUSIC_BRIEFING);
}

/* ---- Choosing ---- */

int weapon_needed(int slot){
  int takes = pg.page == PAGE_BRIEF ? mission_takes(pg.chosen) : 0;
  return takes && !(takes >> st.arm[1 - slot] & 1);
}

/* The next weapon that is not in the other place; if the other one does not do what the mission takes, this one must. One
 * that we do not have yet is only looked at. 0 if there is only this one. */
static int other_weapon(int slot, int by){
  int was = pg.looks == NONE ? st.arm[slot] : pg.looks, arm = was, may = weapon_needed(slot) ? mission_takes(pg.chosen) : -1;
  do arm = (arm + by + ARMS) % ARMS; while (arm != was && (arm == st.arm[1 - slot] || !(may >> arm & 1)));
  pg.looks = arm;
  if (!weapon_open(arm)) return arm != was;
  st.arm[slot] = arm;
  pg.looks = NONE;
  return arm != was;
}

/* The rows of the title. */
static int title_pick(void){
  switch (pg.at){
    case 0: menu_open(PAGE_WAR); break;
    case 1: menu_open(PAGE_RACES); break;
    case 2: menu_open(PAGE_DAY); break;
    case 3: return off(MENU_FREE, 0);
    case 4: turn_to(PAGE_HANGAR); break;
    case 5: turn_to(PAGE_SETTINGS); break;
    case 6: turn_to(PAGE_KEYS); break;
    default: return MENU_LEAVES;
  }
  return MENU_STAYS;
}

/* The rows of the pause. In free flight nothing can be begun again, so its rows are one fewer. */
static int pause_pick(void){
  int at = g_mode == MODE_FREE && pg.at ? pg.at + 1 : pg.at;
  if (!at){
    pg.page = PAGE_NONE;
    return MENU_FLIES_ON;
  }
  if (at == 1){
    if (g_mode == MODE_DAY) day_score_record(mission.points);
    return g_mode == MODE_RACE ? fly_race(pg.race) : g_mode == MODE_DAY ? off(MENU_DAY, 0) : fly_mission(mission.number);
  }
  if (at == 2) turn_to(PAGE_SETTINGS);
  else if (at == 3) turn_to(PAGE_KEYS);
  else if (g_mode == MODE_DAY && mission.points > 0){
    /* Nobody wins against an endless day: whoever stops has fought it to its end. */
    mission_lost("");
    menu_open(PAGE_DAY);
  } else {
    menu_open(g_mode == MODE_WAR ? PAGE_WAR : g_mode == MODE_RACE ? PAGE_RACES : g_mode == MODE_DAY ? PAGE_DAY : PAGE_TITLE);
    return MENU_BACK;
  }
  return MENU_STAYS;
}

/* After a mission: the next one, the same again, another one if this one does not want to be won, or the map. */
static int result_pick(void){
  int m = mission.number, won = mission.over > 0, at = pg.at, next = mission_next_one(m);
  /* The war is won: the film, then the title. */
  if (won && m == MISSIONS && at-- == 0) return off(MENU_END, 0);
  if (won && m < MISSIONS && at-- == 0){
    menu_open(PAGE_WAR);
    if (next != NONE) brief(next);
    return MENU_BACK;
  }
  if (at == 0) return fly_mission(m);
  if (won){
    menu_open(PAGE_WAR);
    return MENU_BACK;
  }
  if (at == 1){
    /* The briefing with what we have just carried, so that one can take something else. */
    int first = st.arm[0], second = st.arm[1];
    menu_open(PAGE_WAR);
    brief(m);
    st.arm[0] = first;
    st.arm[1] = second;
    pg.at = 0;
    return MENU_BACK;
  }
  char* w[ROWS_MOST];
  int another = at == 2 && page_rows(w) == 4;
  menu_open(PAGE_WAR);
  if (another) brief(next);
  return MENU_BACK;
}

/* After a race: the next one of the cup, the cup itself, the same race again, or the page of the races. */
static int finish_pick(void){
  if (pg.at){
    menu_open(PAGE_RACES);
    return MENU_BACK;
  }
  if (!pg.whole) return fly_race(pg.race);
  if (pg.raced < RACE_PER_CUP) return fly_race(pg.cup * 4 + pg.raced);
  menu_open(PAGE_CUP);
  return MENU_STAYS;
}

/* The row that is chosen has been picked. */
static int pick(void){
  sound(SFX_MENU_PICK);
  switch (pg.page){
    case PAGE_TITLE: return title_pick();
    case PAGE_PAUSE: return pause_pick();
    case PAGE_BRIEF: return fly_mission(pg.chosen);
    case PAGE_RESULT: return result_pick();
    case PAGE_FINISH: return finish_pick();
    case PAGE_CUP: menu_open(PAGE_RACES); return MENU_BACK;
    case PAGE_DAY:
      if (!pg.day_after || !pg.at) return off(MENU_DAY, 0);
      menu_open(PAGE_TITLE);
      return MENU_BACK;
  }
  return MENU_STAYS;
}

/* ---- Pages on which keys to the sides mean something ---- */

/* -1, 0, 1: which way the keys want along the rows and across them. */
static int up_down(struct Input* in){ return in->pressed & IN_LIST_DOWN ? 1 : in->pressed & IN_LIST_UP ? -1 : 0; }
/* The same across the rows: -1 left, 1 right. */
static int aside(struct Input* in){ return in->pressed & IN_RIGHT ? 1 : in->pressed & IN_LEFT ? -1 : 0; }

/* The page of the war: sideways another front, up and down another mission, Enter its briefing. */
static int war_beat(struct Input* in){
  int row = (pg.chosen - 1) & 3, dx = aside(in), dy = up_down(in);
  if (dx || dy){
    pg.front = (pg.front + dx + 6) % 6;
    pg.chosen = pg.front * 4 + ((row + dy) & 3) + 1;
    pg.moved = 0;
    sound(SFX_MENU_MOVE);
  }
  if (!(in->pressed & IN_OK)) return MENU_STAYS;
  if (!mission_open(pg.chosen)) return refuse();
  sound(SFX_MENU_PICK);
  brief(pg.chosen);
  return MENU_STAYS;
}

/* Rows: the whole cup, four courses, class, clock. */
#define RACE_ROWS 7
static int races_beat(struct Input* in){
  int dx = aside(in), dy = up_down(in);
  if (dx || dy){
    pg.at = (pg.at + dy + RACE_ROWS) % RACE_ROWS;
    if (pg.at == 5) pg.speed = (pg.speed + dx + 3) % 3;
    else if (pg.at == 6) pg.trial ^= dx & 1;
    else pg.cup = (pg.cup + dx + RACE_CUPS) % RACE_CUPS;
    if (pg.at < 5) pg.race = pg.cup * 4 + fx_max(pg.at - 1, 0);
    pg.moved = 0;
    sound(SFX_MENU_MOVE);
  }
  if (!(in->pressed & IN_OK)) return MENU_STAYS;
  sound(SFX_MENU_PICK);
  if (pg.at == 5) pg.speed = (pg.speed + 1) % 3;
  else if (pg.at == 6) pg.trial ^= 1;
  else {
    pg.whole = !pg.at;
    if (pg.whole) pg.trial = 0;
    pg.raced = 0;
    return fly_race(pg.cup * 4 + fx_max(pg.at - 1, 0));
  }
  return MENU_STAYS;
}

/* One step up or down for the chosen setting, or the other of two. */
static void settings_side(int by){
  int* s = &pg.settings[pg.at];
  *s = pg.at >= SET_SHAKE ? !*s : pg.at == SET_SKILL ? (*s + by + 3) % 3 : fx_clamp(*s + by, 0, 8);
  apply();
}

/* The free flight begins over untouched land again: asked once more before it is done. */
static int mend(void){
  if (!save_land_kept()) return refuse();
  sound(SFX_MENU_PICK);
  if (pg.mends == MEND_ASKS) save_land_forget();
  pg.mends = pg.mends == MEND_ASKS ? MEND_DONE : MEND_ASKS;
  return MENU_STAYS;
}

/* Another plane, colour or weapon. A locked plane is only looked at. */
static void hangar_side(int by){
  if (!pg.at){
    pg.plane = (pg.plane + by + PLANES) % PLANES;
    if (plane_open(pg.plane)) st.plane = pg.plane;
  } else if (pg.at == 1) st.paint = (st.paint + by + PAINTS) % PAINTS;
  else if (pg.at < 4) other_weapon(pg.at - 2, by);
}

/* Rows whose value the keys to the sides (and Enter) change. */
static int has_value(void){
  if (pg.page == PAGE_SETTINGS) return pg.at < SETS;
  if (pg.page == PAGE_HANGAR) return pg.at < 4;
  return (pg.page == PAGE_BRIEF || (pg.page == PAGE_DAY && !pg.day_after)) && pg.at < 2;
}

/* ---- The place behind the page ---- */

/* Which place of the land belongs behind the page (see `seen`). */
static int place_of_page(void){
  int page = under();
  if (page == PAGE_WAR || page == PAGE_BRIEF) return pg.chosen;
  if (page == PAGE_RACES || page == PAGE_CUP) return 100 + pg.race;
  if (page == PAGE_PAUSE || page == PAGE_RESULT || page == PAGE_FINISH) return PLACE_FLIGHT;
  return PLACE_TOWERS;
}

/* Another place comes behind shutters: they fall, land and sky of the other place are got ready while the page goes on
 * (Frame.covered), they open. It is only looked for when the choice has rested for a moment. */
#define SETTLES 300                  /* the shutters open after so many beats even if the land is not ready */
#define NOTICES 3                    /* beats until the crew has seen that the eye is elsewhere */
static void place_beat(void){
  static int zones[7] = {BIOME_EMERALD, BIOME_CITADEL, BIOME_SHALLOWS, BIOME_CALDERA, BIOME_CRYO, BIOME_TAKEN, BIOME_CITADEL};
  static int waits;                  /* beats left of that */
  int wanted = place_of_page();
  if (wanted == PLACE_FLIGHT){
    seen = wanted;
    pg.shutter = 0;
    return;
  }
  if (wanted == seen){
    if (waits && (waits > SETTLES - NOTICES || !crew_settled())) --waits;
    else {
      waits = 0;
      if (pg.shutter) --pg.shutter;
    }
    return;
  }
  if (seen != NONE && seen != PLACE_FLIGHT && pg.moved < 12) return;
  if (seen != NONE && seen != PLACE_FLIGHT && pg.shutter < SHUTTER_BEATS){
    ++pg.shutter;
    return;
  }
  pg.shutter = SHUTTER_BEATS;
  waits = SETTLES;
  me.cut = 1;
  seen = wanted;
  int stage = 1;
  if (seen < 100){
    g_biome = zones[(seen - 1) / 4];
    stage = g_missions[seen].stage;
  } else if (seen < PLACE_TOWERS){
    g_biome = g_courses[seen - 100].biome;
    stage = g_courses[seen - 100].stage;
  } else g_biome = BIOME_CITADEL;
  g_time = stage * 256;
}

/* After a flight the eye goes round our own plane. Briefing, hangar and cup look over the land into the sky, where something
 * can stand before us; all other pages go round the place that is meant. */
int menu_eye(struct Camera* c){
  if (!pg.page) return 0;
  if (seen == NONE || seen == PLACE_FLIGHT){
    if (pg.page == PAGE_RESULT || pg.page == PAGE_FINISH){
      /* Round our own plane, which stands still in the air at the right of the picture, or round its wreck. */
      int turn = g_beats * 42, from[3], see[3], far = me.wreck ? M(80) : M(44);
      from[0] = me.bird.x + BYDIR(far, fx_cos(turn));
      from[1] = me.bird.y + BYDIR(far, fx_sin(turn));
      from[2] = fx_max(me.bird.z + (me.wreck ? M(26) : M(9)), land_surface(from[0], from[1]) + M(5));
      /* The eye looks to the left of it and over it. */
      see[0] = me.bird.x + BYDIR(M(15), fx_sin(turn));
      see[1] = me.bird.y - BYDIR(M(15), fx_cos(turn));
      see[2] = me.bird.z + M(11);
      eye_look(c, from, see, 0);
      return 1;
    }
    return 0;
  }
  int page = under(), from[3], see[3];
  int x = M(4300), y = M(4000), far = M(900), high = M(330), turn = g_beats * 14;
  if (seen < 100){
    x = M(g_missions[seen].x);
    y = M(g_missions[seen].y);
    far = M(420);
    high = M(200);
  } else if (seen < PLACE_TOWERS){
    static struct CourseGate gate[RACE_GATES_MAX];
    int n = race_course_gates(seen - 100, gate, RACE_GATES_MAX), i = g_beats / 500 % fx_max(n, 1);
    x = M(gate[i].x);
    y = M(gate[i].y);
    far = M(320);
    high = M(130);
  }
  if (page == PAGE_BRIEF || page == PAGE_HANGAR || page == PAGE_CUP){
    turn = g_beats * 5;
    from[0] = x;
    from[1] = y;
    from[2] = land_surface(x, y) + M(170);
    see[0] = x + BYDIR(M(1000), fx_cos(turn));
    see[1] = y + BYDIR(M(1000), fx_sin(turn));
    see[2] = from[2] + M(90);
    eye_look(c, from, see, 0);
    return 1;
  }
  int floor = land_ground(x, y);
  from[0] = x + BYDIR(far, fx_cos(turn));
  from[1] = y + BYDIR(far, fx_sin(turn));
  from[2] = fx_max(floor + high, land_surface(from[0], from[1]) + M(30));
  see[0] = x;
  see[1] = y;
  see[2] = floor + M(50);
  eye_look(c, from, see, 0);
  return 1;
}

/* ---- A beat ---- */

/* Pages on which something is still counted or shown refuse to be left by a key that was meant for the fight. */
static int too_early(void){
  if (pg.page == PAGE_RESULT || pg.page == PAGE_FINISH || pg.page == PAGE_CUP || (pg.page == PAGE_DAY && pg.day_after)) return pg.beats < 45;
  return pg.beats < 4;
}

int menu_beat(struct Input* in){
  char* w[ROWS_MOST];
  ++pg.beats;
  ++pg.moved;
  if (pg.refused) --pg.refused;
  place_beat();
  if (too_early()) return MENU_STAYS;
  /* Whoever is in a hurry sees the medal at once, and only then goes on. */
  if (pg.page == PAGE_RESULT && mission.over > 0 && pg.beats < MEDAL_AT + 40 && in->pressed & (IN_OK | IN_MENU)){
    pg.beats = fx_max(pg.beats, MEDAL_AT);
    return MENU_STAYS;
  }
  if (in->pressed & IN_MENU) return pg.page == PAGE_TITLE ? MENU_STAYS : back();
  if (pg.page == PAGE_KEYS) return in->pressed & (IN_OK | IN_LEFT) ? back() : MENU_STAYS;
  if (pg.page == PAGE_WAR) return war_beat(in);
  if (pg.page == PAGE_RACES) return races_beat(in);
  int n = page_rows(w), dy = up_down(in), dx = aside(in), ok = in->pressed & IN_OK;
  if (dy){
    pg.at = (pg.at + dy + n) % n;
    pg.moved = 0;
    pg.looks = NONE;
    if (pg.mends == MEND_ASKS) pg.mends = MEND_NO;
    if (pg.page == PAGE_HANGAR) pg.plane = st.plane & 7;     /* a locked one was only looked at */
    sound(SFX_MENU_MOVE);
  }
  int weapons = pg.page == PAGE_BRIEF || (pg.page == PAGE_DAY && !pg.day_after);
  /* The key that takes the other weapon in flight goes to the other one here. */
  if (weapons && in->pressed & IN_SWAP){
    pg.at = pg.at ? 0 : 1;
    pg.moved = 0;
    pg.looks = NONE;
    sound(SFX_MENU_MOVE);
    return MENU_STAYS;
  }
  if (has_value()){
    /* Enter on a weapon means this one: on to the start. */
    if (ok && weapons){
      pg.at = 2;
      pg.moved = 0;
      pg.looks = NONE;
      sound(SFX_MENU_PICK);
      return MENU_STAYS;
    }
    if (ok) dx = 1;
    if (!dx) return MENU_STAYS;
    if (pg.page == PAGE_SETTINGS) settings_side(dx);
    else if (pg.page == PAGE_HANGAR) hangar_side(dx);
    else if (!other_weapon(pg.at, dx)) return refuse();
    pg.moved = 0;
    sound(SFX_MENU_MOVE);
    return MENU_STAYS;
  }
  if (!ok) return MENU_STAYS;
  if (pg.page == PAGE_SETTINGS && pg.at == SETS && n > SETS + 1) return mend();
  if (pg.page == PAGE_SETTINGS && pg.at == SETS + 1){
    settings_keep();
    sound(SFX_MENU_PICK);
    return off(MENU_END, 0);
  }
  if (pg.page == PAGE_SETTINGS || pg.page == PAGE_HANGAR) return back();
  return pick();
}
