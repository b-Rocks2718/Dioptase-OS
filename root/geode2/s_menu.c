/* What is on the pages of the title and of the pause (menu.h): the lists, the settings, the
 * worlds one has and a new one. */
#include "s_ui.h"
#include "menu.h"
#include "s_hint.h"
#include "s_lore.h"
#include "air.h"
#include "plat.h"
#include "icons.h"
#include "assets.h"

static int page;
static int back_to;                  /* the page the settings were opened from */
static int with_story;
static int was_cross;                /* arrow keys that were down in the last tick */

/* ---- settings ---- */

/* Settings and their file: eight numbers and a sum. Older files have six or seven. */
#define SETTINGS_NAME "/geode2/settings.dat"
#define SETTINGS 8
#define SETTINGS_BYTES 36
#define SIGHT_LEAST 36               /* blocks one sees in the sandbox, and more for each step */
#define SIGHT_STEP 16
#define SIGHT_STEPS 4
static int sight_level = SIGHT_STEPS;
static int music_level = 6;
static int effect_level = 6;
static int light_level;              /* how much the dark is lifted: 0 as it is meant */

static void use_settings(void){
  audio_levels(music_level, effect_level);
  air_lift(light_level);
  sand_sight(SIGHT_LEAST + SIGHT_STEP * sight_level);
}

void menu_settings_load(void){
  int v[9];
  int n = plat_read_file(SETTINGS_NAME, v, SETTINGS_BYTES);
  int sum = v[0] + v[1] * 3 + v[2] * 5 + v[3] * 7 + v[4] * 11 + v[5] * 13 + 77;
  if ((n == 28 && v[6] == sum) || (n == 32 && v[7] == sum + v[6] * 17) || (n == SETTINGS_BYTES && v[8] == sum + v[6] * 17 + v[7] * 19)){
    hints_wanted = n == 28 || v[6];
    sight_level = n == SETTINGS_BYTES ? fx_clamp(v[7], 1, SIGHT_STEPS) : SIGHT_STEPS;
    input_speed = fx_clamp(v[0], 1, 9);
    input_invert = v[1] & 1;
    input_edge = v[2] & 1;
    music_level = fx_clamp(v[3], 0, 8);
    effect_level = fx_clamp(v[4], 0, 8);
    light_level = fx_clamp(v[5], 0, 8);
  }
  use_settings();
}

/* Write the settings with their sum. */
static void settings_save(void){
  int v[9];
  v[0] = input_speed;
  v[1] = input_invert;
  v[2] = input_edge;
  v[3] = music_level;
  v[4] = effect_level;
  v[5] = light_level;
  v[6] = hints_wanted;
  v[7] = sight_level;
  v[8] = v[0] + v[1] * 3 + v[2] * 5 + v[3] * 7 + v[4] * 11 + v[5] * 13 + 77 + v[6] * 17 + v[7] * 19;
  plat_write_file(SETTINGS_NAME, v, SETTINGS_BYTES);
}

#define SET_X 14
#define SET_Y 26
#define SET_W 292
#define SET_STEP 20
#define HOW_X 222                    /* where a setting is shown */
#define AT_BACK 90
static char* setting_names[SETTINGS] = {"MOUSE", "MOUSE UPSIDE DOWN", "TURN AT THE EDGE", "LIGHT IN THE DARK", "MUSIC", "SOUND", "SHOW THE KEYS", "HOW FAR ONE SEES"};

/* A setting's value; its most, or 1 for on and off. */
static int setting(int i, int* most){
  *most = i == 0 ? 9 : i == 1 || i == 2 || i == 6 ? 1 : i == 7 ? SIGHT_STEPS : 8;
  return i == 0 ? input_speed : i == 1 ? input_invert : i == 2 ? input_edge : i == 3 ? light_level : i == 4 ? music_level : i == 5 ? effect_level : i == 6 ? hints_wanted : sight_level;
}

static void set(int i, int value){
  int most;
  setting(i, &most);
  value = fx_clamp(value, i == 0 || i == 7, most);
  if (i == 0) input_speed = value;
  if (i == 1) input_invert = value;
  if (i == 2) input_edge = value;
  if (i == 3) light_level = value;
  if (i == 4) music_level = value;
  if (i == 5) effect_level = value;
  if (i == 6) hints_wanted = value;
  if (i == 7) sight_level = value;
  use_settings();
}

/* ---- worlds ---- */

#define SHOT_W 96
#define SHOT_H 72
#define SHOT_PIXELS 6912
#define CARD_X 9
#define CARD_Y 6
#define CARD_W 98
#define CARD_H 88
#define CARD_STEP_X 102
#define CARD_STEP_Y 92
#define WORLDS_LINE_Y 193
#define NAME_MOST 10
#define SEED_MOST 9
#define FIELD_SIZE 12
#define AT_DELETE 91
#define AT_NAME 0
#define AT_SEED 1
#define AT_DICE 2
#define AT_LEVEL 3                   /* and 4, 5 */
#define AT_BEGIN 6
static char shot_name[] = "/geode2/shot0.dat";
static struct Sand worlds[SAND_SLOTS];
static int there[SAND_SLOTS];        /* what sand_there says of them */
static int chosen;                   /* the world whose particulars are shown */
static int doomed;                   /* how often its deletion has been asked for */
static int bare;                     /* 1: it is asked whether one goes on with it without its blocks */
static int new_mode;
static int new_level = SB_NORMAL;
static char new_name[FIELD_SIZE];
static char new_seed[FIELD_SIZE];
static int field;                    /* AT_NAME or AT_SEED: what is typed goes there */
static int fresh;                    /* a new one is to be begun, not an old one gone on with */
static char* level_names[3] = {"CALM", "NORMAL", "HARD"};

static void look_for_worlds(void){
  for (int i = 0; i < SAND_SLOTS; ++i){
    unsigned short* to = g_canvas + i * SHOT_PIXELS;
    there[i] = sand_there(i, &worlds[i]);
    if (there[i] <= 0) continue;
    shot_name[12] = (char)('0' + i);
    if (plat_read_file(shot_name, to, SHOT_PIXELS * 2) != SHOT_PIXELS * 2) for (int k = 0; k < SHOT_PIXELS; ++k) to[k] = 0x433;
  }
}

void pages_shot(unsigned short* picture){
  static unsigned short shot[SHOT_PIXELS];
  if (sand_slot() < 0) return;
  shot_name[12] = (char)('0' + sand_slot());
  /* Three pixels by three become one; at the sides a little is left out. */
  for (int y = 0; y < SHOT_H; ++y){
    for (int x = 0; x < SHOT_W; ++x){
      int r = 0;
      int g = 0;
      int b = 0;
      for (int i = 0; i < 9; ++i){
        int c = picture[(y * 3 + 10 + i / 3) * VIEW_W + x * 3 + 16 + i % 3];
        r += c & 15;
        g += c >> 4 & 15;
        b += c >> 8 & 15;
      }
      shot[y * SHOT_W + x] = (unsigned short)((r + 4) / 9 | (g + 4) / 9 << 4 | (b + 4) / 9 << 8);
    }
  }
  plat_write_file(shot_name, shot, SHOT_PIXELS * 2);
}

/* A world goes for good, with all its files. */
static void forget(int slot){
  static char names[3][20] = {"/geode2/sand0.sav", "/geode2/shot0.dat", "/geode2/map0.dat"};
  static int digit[3] = {12, 12, 11};
  keep_forget(slot);
  for (int i = 0; i < 3; ++i){
    names[i][digit[i]] = (char)('0' + slot);
    plat_remove(names[i]);
  }
  lore_forget(slot);
  there[slot] = 0;
}

static int length(char* s){
  int n = 0;
  while (s[n]) n += 1;
  return n;
}

static void throw_seed(void){
  unsigned n = (unsigned)g_ticks * 2654435761u ^ g_seed;
  for (int i = 0; i < 6; ++i){
    new_seed[i] = (char)('0' + fx_random(&n, 10));
    new_seed[i + 1] = 0;
  }
}

/* A new world has a name already that somebody else may have given it. */
static void name_world(int slot){
  static char* names[12] = {"ALDER", "BRAMBLE", "CINDER", "DUSKWATER", "ELDERLEE", "FARHOLD", "HAZEL", "LANTERN", "MARROW", "NEWMOON", "OAKHAVEN", "QUARRY"};
  char* from = names[(g_ticks + slot * 5) % 12];
  int i = 0;
  for (; from[i]; ++i) new_name[i] = from[i];
  new_name[i] = 0;
}

int pages_world(void){
  if (!fresh){
    int how = sand_load(chosen, bare);
    bare = how == 1;
    return how;
  }
  /* Figures are the number itself; other words make one of their letters. */
  unsigned seed = 0;
  for (char* c = new_seed; *c; ++c) seed = *c >= '0' && *c <= '9' ? seed * 10 + (unsigned)(*c - '0') : seed * 31 + (unsigned)*c;
  if (sand_new(chosen, new_name[0] ? new_name : "WORLD", seed, new_mode, new_level)) return -1;
  /* It is there from now on, whatever happens. */
  sand_save();
  return 0;
}

/* ---- lists of words ---- */

struct Line {
  char* text;
  int does;                          /* the page it leads to, or 100 + PAGES_* */
};
#define DOES 100
#define TO_CREATIVE 50
#define TO_LEVEL 51
static struct Line title_lines[5] = {{"SURVIVAL", PAGE_WORLDS}, {"CREATIVE", TO_CREATIVE}, {"THE NINTH", PAGE_NINTH}, {"SETTINGS", PAGE_SETTINGS}, {"LEAVE", 102}};
static struct Line ninth_lines[3] = {{"GO ON", 103}, {"NEW GAME", 104}, {"BACK", PAGE_TITLE}};
static struct Line first_lines[2] = {{"BEGIN", 104}, {"BACK", PAGE_TITLE}};
static struct Line pause_lines[3] = {{"GO ON", 101}, {"SETTINGS", PAGE_SETTINGS}, {"SAVE AND LEAVE", 102}};
static struct Line hard_lines[4] = {{"GO ON", 101}, {"SETTINGS", PAGE_SETTINGS}, {"HOW HARD", TO_LEVEL}, {"SAVE AND LEAVE", 102}};
#define LINE_STEP 19
#define LIST_W 192

/* The lines of a page that is a list, how many, and where it stands. */
static struct Line* lines_of(int* count, int* y){
  *count = 3;
  *y = 80;
  if (page == PAGE_TITLE){
    *count = 5;
    *y = 98;
    return title_lines;
  }
  if (page == PAGE_NINTH){
    *y = 112;
    if (with_story) return ninth_lines;
    *count = 2;
    return first_lines;
  }
  if (page != PAGE_PAUSE) return NULL;
  if (!sand_on || sb.mode == SB_CREATIVE) return pause_lines;
  *count = 4;
  *y = 72;
  return hard_lines;
}

/* Go to a page; whoever does that by keys stands on its first line. */
static void go(int to){
  page = to;
  doomed = 0;
  bare = 0;
  if (to == PAGE_WORLDS) look_for_worlds();
  ui_clear();
}

/* Put the keys' pointer on a target of the page that has just come. */
static int put_on = -1;
static int line_on;
static void first_on(int id){
  put_on = ui.mouse ? -1 : id;
  line_on = id;
}

void pages_open(int to, int story){
  with_story = story;
  ui_open(1);
  go(to);
  put_on = 0;
  line_on = 0;
  was_cross = 15;
  audio_effect(SFX_MENU_OPEN, to == PAGE_TITLE ? 0 : 150);
}

/* A line has been chosen. */
static int follow_line(int does){
  if (does > DOES) return does - DOES;
  if (does == TO_LEVEL){
    sb.level = (sb.level + 1) % 3;
    return PAGES_STAY;
  }
  if (does == PAGE_SETTINGS) back_to = page;
  if (does == PAGE_WORLDS || does == TO_CREATIVE){
    new_mode = does == TO_CREATIVE ? SB_CREATIVE : SB_SURVIVAL;
    go(PAGE_WORLDS);
    /* On the first of this kind, or on the first free place. */
    chosen = -1;
    for (int i = 0; i < SAND_SLOTS && chosen < 0; ++i) if (there[i] > 0 && worlds[i].mode == new_mode) chosen = i;
    for (int i = 0; i < SAND_SLOTS && chosen < 0; ++i) if (!there[i]) chosen = i;
    chosen = fx_max(chosen, 0);
    first_on(chosen);
    return PAGES_STAY;
  }
  go(does);
  first_on(0);
  return PAGES_STAY;
}

/* ---- ticks ---- */

/* Letters and figures for the field that is chosen. */
static void type_in(int key){
  char* to = field == AT_NAME ? new_name : new_seed;
  int n = length(to);
  if (key == UI_KEY_BACK && n) to[n - 1] = 0;
  if (key >= 'a' && key <= 'z') key &= ~32;
  if (!((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9') || (key == ' ' && n && field == AT_NAME))) return;
  if (n == (field == AT_NAME ? NAME_MOST : SEED_MOST)) return;
  to[n] = (char)key;
  to[n + 1] = 0;
}

#define NEW_X 50
#define NEW_Y 46
#define NEW_W 220
#define FIELD_X 118
static void new_targets(void){
  ui_target(NEW_X + 6, NEW_Y + 6, NEW_W - 12, 20, AT_NAME);
  ui_target(NEW_X + 6, NEW_Y + 30, NEW_W - 40, 20, AT_SEED);
  ui_target(NEW_X + NEW_W - 30, NEW_Y + 30, 22, 20, AT_DICE);
  if (new_mode == SB_SURVIVAL) for (int i = 0; i < 3; ++i) ui_target(FIELD_X - 4 + i * 24, NEW_Y + 54, 22, 20, AT_LEVEL + i);
  ui_target(NEW_X + 70, NEW_Y + 84, 90, 20, AT_BEGIN);
  ui_target(NEW_X + 6, NEW_Y + 84, 22, 20, AT_BACK);
}

static int tick_new(void){
  int id = ui.over;
  if (id == AT_NAME || id == AT_SEED) field = id;
  if (ui.key) type_in(ui.key);
  if (!ui.left) return PAGES_STAY;
  if (id == AT_DICE) throw_seed();
  if (id >= AT_LEVEL && id < AT_LEVEL + 3) new_level = id - AT_LEVEL;
  if (id == AT_BACK) go(PAGE_WORLDS);
  if (id != AT_BEGIN) return PAGES_STAY;
  fresh = 1;
  return PAGES_WORLD;
}

static int tick_worlds(void){
  int id = ui.over;
  if (id >= 0 && id < SAND_SLOTS && id != chosen){
    chosen = id;
    doomed = 0;
    bare = 0;
  }
  if (ui.key == KEY_DELETE_HERE && there[chosen]) doomed += 1;
  else if (ui.key && ui.key != KEY_CLICK_LEFT) doomed = 0;
  if (ui.left && id == AT_DELETE) doomed += 1;
  if (doomed == 3){
    forget(chosen);
    doomed = 0;
    audio_effect(SFX_BLAST, 60);
  }
  if (!ui.left) return PAGES_STAY;
  if (id == AT_BACK){
    go(PAGE_TITLE);
    first_on(new_mode == SB_CREATIVE);
  }
  if (id < 0 || id >= SAND_SLOTS || there[id] < 0) return PAGES_STAY;
  fresh = 0;
  if (there[id]) return PAGES_WORLD;
  name_world(id);
  throw_seed();
  field = AT_NAME;
  go(PAGE_NEW);
  first_on(AT_BEGIN);
  return PAGES_STAY;
}

static void tick_settings(int cross){
  int id = ui.over;
  int most;
  if (ui.left && id == AT_BACK){
    settings_save();
    go(back_to);
    first_on(back_to == PAGE_TITLE ? 3 : 1);
    return;
  }
  if (id < 0 || id >= SETTINGS) return;
  int value = setting(id, &most);
  int by = (cross & 1) - (cross >> 1 & 1);
  if (ui.key == 'd') by = 1;
  if (ui.key == 'a') by = -1;
  if (by){
    set(id, value + by);
    audio_effect(SFX_MENU_PICK, 100);
  } else if (ui.left){
    /* On a box: so much. Beside the boxes, and with a key: one more, and round. */
    int box = (ui.x - HOW_X) / 8 + 1;
    set(id, most > 1 && ui.mouse && ui.x >= HOW_X - 6 ? ui.x < HOW_X ? 0 : box : value == most ? 0 : value + 1);
    audio_effect(SFX_MENU_PICK, 100);
  }
}

int pages_tick(struct Input* in){
  int cross = in->cross & ~was_cross;
  was_cross = in->cross;
  int count;
  int y;
  struct Line* lines = lines_of(&count, &y);
  ui_clear();
  if (lines){
    for (int i = 0; i < count; ++i) ui_target((VIEW_W - LIST_W) / 2 + 4, y + 5 + i * LINE_STEP, LIST_W - 8, LINE_STEP, i);
  } else if (page == PAGE_SETTINGS){
    for (int i = 0; i < SETTINGS; ++i) ui_target(SET_X + 4, SET_Y + 5 + i * SET_STEP, SET_W - 8, SET_STEP, i);
    ui_target(SET_X + 4, SET_Y + 9 + SETTINGS * SET_STEP, 100, SET_STEP, AT_BACK);
  } else if (page == PAGE_WORLDS){
    for (int i = 0; i < SAND_SLOTS; ++i) ui_target(CARD_X + i % 3 * CARD_STEP_X, CARD_Y + i / 3 * CARD_STEP_Y, CARD_W, CARD_H, i);
    ui_target(CARD_X + 2, WORLDS_LINE_Y, 26, 21, AT_BACK);
    if (there[chosen]) ui_target(CARD_X + 278, WORLDS_LINE_Y, 22, 21, AT_DELETE);
  } else new_targets();
  if (put_on >= 0) ui_go(put_on);
  put_on = -1;
  ui_look(in, page == PAGE_NEW);
  if (ui.left) audio_effect(SFX_MENU_PICK, 120);
  /* Back, or out of the pause. */
  if (ui.key == UI_KEY_BACK || (page == PAGE_PAUSE && (ui.key == 'p' || ui.key == 'm'))){
    if (page == PAGE_PAUSE) return PAGES_GO_ON;
    if (page != PAGE_NEW){
      if (page == PAGE_SETTINGS) settings_save();
      int from = page;
      go(from == PAGE_SETTINGS ? back_to : PAGE_TITLE);
      first_on(from == PAGE_NINTH ? 2 : from == PAGE_SETTINGS ? page == PAGE_TITLE ? 3 : 1 : 0);
      audio_effect(SFX_MENU_BACK, 100);
      return PAGES_STAY;
    }
  }
  if (lines){
    /* The line stays chosen when the mouse goes elsewhere, and Enter takes it. */
    if (ui.over >= 0 && ui.over < count) line_on = ui.over;
    else if (!ui.left || ui.by_key) ui.over = line_on;
    if (ui.over >= 0 && ui.over < count && page == PAGE_PAUSE && lines[ui.over].does == TO_LEVEL && (cross & 3)) sb.level = fx_clamp(sb.level + (cross & 1) - (cross >> 1 & 1), 0, 2);
    return ui.left && ui.over >= 0 && ui.over < count ? follow_line(lines[ui.over].does) : PAGES_STAY;
  }
  if (page == PAGE_SETTINGS) tick_settings(cross);
  else if (page == PAGE_WORLDS) return tick_worlds();
  else return tick_new();
  return PAGES_STAY;
}

/* ---- pictures ---- */

static void draw_list(struct Frame* f, struct Line* lines, int count, int y){
  int x = (VIEW_W - LIST_W) / 2;
  ui_pane(f, x, y, LIST_W, count * LINE_STEP + 9);
  for (int i = 0; i < count; ++i){
    int at = y + 8 + i * LINE_STEP;
    hud_text(f, x + 34, at, lines[i].text, i == ui.over ? 0 : 3);
    if (i == ui.over) hud_icon(f, ICON_MOTE, x + 12 + (fx_sin(g_ticks * 60 & ANGLE_MASK) >> 15), at - 2, 0);
    if (lines[i].does == TO_LEVEL) ui_sign(f, SICON_CALM + sb.level, x + LIST_W - 26, at + 1, i == ui.over ? 0 : 3);
  }
}

static void draw_settings(struct Frame* f){
  ui_pane(f, SET_X, SET_Y, SET_W, SETTINGS * SET_STEP + 34);
  for (int i = 0; i < SETTINGS; ++i){
    int most;
    int value = setting(i, &most);
    int y = SET_Y + 8 + i * SET_STEP;
    int fade = i == ui.over ? 0 : 3;
    hud_text(f, SET_X + 12, y, setting_names[i], fade);
    if (most == 1) ui_sign(f, value ? SICON_TICK : SICON_CROSS, HOW_X, y + 2, value ? 0 : fade);
    else for (int k = 0; k < most; ++k) hud_box(f, HOW_X + k * 8, y + 3, 6, 7, k < value ? 0x7CF : 0x544, fade ? 1 : 0);
  }
  ui_sign(f, SICON_BACK, SET_X + 12, SET_Y + 15 + SETTINGS * SET_STEP, ui.over == AT_BACK ? 0 : 3);
}

static void draw_worlds(struct Frame* f){
  for (int i = 0; i < SAND_SLOTS; ++i){
    int x = CARD_X + i % 3 * CARD_STEP_X;
    int y = CARD_Y + i / 3 * CARD_STEP_Y;
    int now = i == chosen;
    ui_pane(f, x, y, CARD_W, CARD_H);
    if (now) ui_frame(f, x, y, CARD_W, CARD_H, UI_GOLD);
    if (there[i] <= 0){
      ui_sign(f, there[i] ? SICON_CROSS : SICON_PLUS, x + CARD_W / 2 - 5, y + CARD_H / 2 - 6, now ? 0 : there[i] ? 1 : 5);
      continue;
    }
    struct Flat* t = f->flats < FLATS_MAX ? &f->flat[f->flats++] : NULL;
    if (t){
      t->kind = FLAT_CANVAS;
      t->what = (short)i;
      t->x = (short)(x + 1);
      t->y = (short)(y + 1);
      t->w = SHOT_W;
      t->h = SHOT_H;
      t->colour = 0;
      t->fade = (short)(now ? doomed * 2 : 1);
    }
    hud_text(f, x + 4, y + 74, worlds[i].name, now ? 0 : 3);
  }
  /* What the chosen one is. */
  ui_pane(f, CARD_X, WORLDS_LINE_Y, CARD_STEP_X * 2 + CARD_W, 21);
  int y = WORLDS_LINE_Y + 4;
  ui_sign(f, SICON_BACK, CARD_X + 8, y + 2, ui.over == AT_BACK ? 0 : 4);
  if (!there[chosen]) return;
  ui_sign(f, SICON_BIN, CARD_X + 283, y + 1, ui.over == AT_DELETE || doomed ? 0 : 4);
  struct Sand* w = &worlds[chosen];
  int x = CARD_X + 38;
  if (there[chosen] < 0){
    hud_text(f, x, y, doomed == 0 ? "CANNOT BE READ" : doomed == 1 ? "DELETE" : "FOR GOOD", 0);
    return;
  }
  if (w->mode == SB_CREATIVE) ui_sign(f, SICON_ENDLESS, x, y + 3, 0);
  else ui_sign(f, SICON_CALM + w->level, x, y + 1, 0);
  x += 22;
  if (doomed){
    hud_text(f, x, y, doomed == 1 ? "DELETE" : "FOR GOOD", 0);
  } else if (bare) hud_text(f, x, y, "BLOCKS LOST. GO ON", 0);
  else {
    ui_sign(f, w->time >= NIGHT_FROM ? SICON_MOON : SICON_SUN, x, y + 1, 0);
    x = ui_large(f, w->day + 1, x + 15, y, 0) + 16;
    ui_sign(f, SICON_WAY, x, y + 1, 0);
    x = ui_large(f, w->count[COUNT_WAY], x + 14, y, 0) + 12;
    /* The hearts that have been won there. */
    if (w->mode == SB_SURVIVAL) for (int i = 0; i < 8; ++i) if (w->hearts >> i & 1){
      ui_sign(f, SICON_HEART_GREEN + i, x, y - 1, 0);
      x += 11;
    }
  }
}

static void draw_field(struct Frame* f, char* label, char* text, int id, int y){
  hud_text(f, NEW_X + 12, y + 3, label, 4);
  int mine = field == id;
  hud_box(f, FIELD_X - 4, y, id == AT_NAME ? 144 : 114, 20, 0x211, 0);
  if (mine) ui_frame(f, FIELD_X - 4, y, id == AT_NAME ? 144 : 114, 20, 0x998);
  int wide = hud_text(f, FIELD_X + 1, y + 3, text, 0);
  if (mine && (g_ticks & 32)) hud_box(f, FIELD_X + 2 + wide, y + 13, 6, 1, UI_GOLD, 0);
}

static void draw_new(struct Frame* f){
  ui_pane(f, NEW_X, NEW_Y, NEW_W, 110);
  draw_field(f, "NAME", new_name, AT_NAME, NEW_Y + 6);
  draw_field(f, "SEED", new_seed, AT_SEED, NEW_Y + 30);
  ui_sign(f, SICON_DICE, NEW_X + NEW_W - 25, NEW_Y + 34, ui.over == AT_DICE ? 0 : 3);
  if (new_mode == SB_SURVIVAL){
    for (int i = 0; i < 3; ++i){
      ui_sign(f, SICON_CALM + i, FIELD_X + 1 + i * 24, NEW_Y + 59, i == new_level ? 0 : ui.over == AT_LEVEL + i ? 2 : 5);
      if (i == new_level) hud_box(f, FIELD_X + 1 + i * 24, NEW_Y + 72, 11, 1, UI_GOLD, 0);
    }
    hud_text(f, FIELD_X + 74, NEW_Y + 58, level_names[new_level], 3);
    ui_sign(f, SICON_CRYSTAL_FULL, NEW_X + 14, NEW_Y + 58, 0);
  } else ui_sign(f, SICON_ENDLESS, NEW_X + 14, NEW_Y + 60, 0);
  ui_sign(f, SICON_BACK, NEW_X + 12, NEW_Y + 89, ui.over == AT_BACK ? 0 : 4);
  int now = ui.over == AT_BEGIN;
  int wide = hud_width("BEGIN");
  hud_text(f, NEW_X + 115 - wide / 2, NEW_Y + 87, "BEGIN", now ? 0 : 2);
  ui_frame(f, NEW_X + 80, NEW_Y + 84, 70, 19, now ? UI_GOLD : 0x766);
}

void pages_draw(struct Frame* f){
  int count;
  int y;
  struct Line* lines = lines_of(&count, &y);
  if (lines) draw_list(f, lines, count, y);
  else if (page == PAGE_SETTINGS) draw_settings(f);
  else if (page == PAGE_WORLDS) draw_worlds(f);
  else draw_new(f);
  if (page == PAGE_TITLE || page == PAGE_NINTH) hud_icon(f, ICON_TITLE, (VIEW_W - (int)(ICON_AT(ICON_TITLE)[0] & 0xFFFF)) / 2, 26, 0);
  if (page == PAGE_NINTH) hud_icon(f, ICON_TITLE_NINTH, (VIEW_W - (int)(ICON_AT(ICON_TITLE_NINTH)[0] & 0xFFFF)) / 2, 86, 0);
  ui_pointer(f, NULL);
}

/* What the menu's own page is, for who draws something of their own beside it. */
int pages_now(void){ return page; }
