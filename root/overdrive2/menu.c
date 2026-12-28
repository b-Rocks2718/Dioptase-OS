/* The title, the pause, the glove box. Every page is a list with a blinker beside the line that is
 * chosen; what lies behind is the game itself, standing still. The title is no picture of its own: our
 * car stands where the night goes on, and the eye goes round it. */
#include "menu.h"
#include "panel.h"
#include "save.h"
#include "radio.h"
#include "plat.h"

#define LINES_MOST 7
#define LINE_HIGH 17
#define SETTINGS_FILE "/overdrive2/settings.dat"
#define SETTINGS_MAGIC 0x5453444F

static int page;
static int before;                   /* the page one goes back to */
static int before_at;                /* and the line there */
static int at;                       /* the line that is chosen */
static int beats;                    /* since the page was opened */
static int have;                     /* there is a night to go on with */
static int settings[4] = {SETTINGS_MAGIC, 6, 6, 1};
#define SET_MUSIC 1
#define SET_SOUNDS 2
#define SET_SHAKE 3

static void apply(void){
  audio_levels(settings[SET_MUSIC], settings[SET_SOUNDS]);
  g_shakes = settings[SET_SHAKE];
}

void menu_settings_load(void){
  static int kept[4];
  if (plat_read_file(SETTINGS_FILE, kept, sizeof kept) == (int)sizeof kept && kept[0] == SETTINGS_MAGIC) for (int i = 1; i < 4; ++i) settings[i] = kept[i];
  apply();
}

void menu_open(int which){
  page = which;
  at = 0;
  beats = 0;
  if (which == PAGE_TITLE){
    have = save_read() == 0;
    me.scene = 3;
    audio_music(MUSIC_TITLE);
    audio_layers(31);
  }
}

static int keys_night;               /* which page of keys: that of the Grand Prix, 1 that of the night */

int menu_page(void){ return page; }

/* The words of the open page; returns how many lines there are. */
static int words(char** w){
  int n = 0;
  if (page == PAGE_TITLE){
    w[n++] = "Grand Prix";
    w[n++] = "The Night";
    w[n++] = "Keys";
    w[n++] = "Settings";
    w[n++] = "Leave";
  } else if (page == PAGE_NIGHT){
    w[n++] = "Go on";
    w[n++] = "Another night";
    w[n++] = "Back";
  } else if (page == PAGE_PAUSE){
    w[n++] = "Go on";
    w[n++] = "Glove box";
    w[n++] = "Keys";
    w[n++] = "Settings";
    w[n++] = "Save and leave";
  } else if (page == PAGE_SURE){
    w[n++] = "Keep the old one";
    w[n++] = "Begin again";
  } else if (page == PAGE_SETTINGS){
    w[n++] = "Music";
    w[n++] = "Sounds";
    w[n++] = "Shaking";
    w[n++] = "Back";
  }
  return n;
}

static void sound(int which){ audio_effect(which, 150); }

static void turn_to(int next){
  before = page == PAGE_TITLE || page == PAGE_PAUSE ? page : before;
  before_at = at;
  page = next;
  at = next == PAGE_BOX ? fx_max(st.radio, 2) - 1 : 0;       /* the one that plays, or the one that we always had */
  beats = 0;
}

static int back(void){
  sound(SFX_MENU_BACK);
  if (page == PAGE_SETTINGS) plat_write_file(SETTINGS_FILE, settings, sizeof settings);
  if (page == PAGE_PAUSE){
    page = PAGE_NONE;
    return MENU_DRIVES_ON;
  }
  if (page != PAGE_TITLE){
    page = before;
    at = before_at;
    beats = 60;
  }
  return MENU_STAYS;
}

/* A line of the title or the pause has been chosen. */
static int choose(char* what){
  sound(SFX_MENU_PICK);
  if (*what == 'G' && what[1] == 'r'){
    page = PAGE_NONE;
    return MENU_PRIX;
  }
  if (*what == 'T'){
    if (have){
      turn_to(PAGE_NIGHT);
      return MENU_STAYS;
    }
    page = PAGE_NONE;
    return MENU_NEW;
  }
  if (*what == 'B' && what[1] == 'a') return back();
  if (*what == 'G' && what[1] == 'o'){
    int title = page == PAGE_NIGHT;
    page = PAGE_NONE;
    return title ? MENU_GO_ON : MENU_DRIVES_ON;
  }
  if (*what == 'B'){
    page = PAGE_NONE;
    return MENU_NEW;
  }
  if (*what == 'A') turn_to(PAGE_SURE);
  else if (*what == 'K' && what[2] == 'e') return back();
  else if (*what == 'K') turn_to(PAGE_KEYS);
  else if (*what == 'S' && what[1] == 'e') turn_to(PAGE_SETTINGS);
  else if (*what == 'G') turn_to(PAGE_BOX);
  else return MENU_LEAVES;
  return MENU_STAYS;
}

/* ---- The glove box ---- */

#define TAPES MUSIC_CASSETTE_COUNT
#define CARDS 8
#define TINS 9                       /* the first is the car's own colour */
#define BOX_ALL (TAPES + CARDS + TINS)
static int flipped;                  /* the postcard shows its back */

static int has(int i){
  if (i < 0) return 0;
  if (i < TAPES) return st.cassettes >> (i + 1) & 1;
  if (i < TAPES + CARDS) return st.postcards >> (i - TAPES + 1) & 1;
  return i == TAPES + CARDS ? 1 : st.paints >> (i - TAPES - CARDS) & 1;
}

/* The middle of a place in the glove box: tapes in two columns, cards and tins in rows under them. 0 if there is
 * no such place yet: nobody sees tins before the first one has been found. */
static int box_place(int i, int* x, int* y){
  if (i < TAPES){
    *x = 40 + i / 7 * 62;
    *y = 41 + i % 7 * 18;
  } else if (i < TAPES + CARDS){
    *x = 22 + (i - TAPES) * 17;
    *y = 176;
  } else {
    *x = 22 + (i - TAPES - CARDS) * 17;
    *y = 204;
    return st.paints != 0;
  }
  return 1;
}

/* The next place in a direction: near, and rather straight ahead than aside. */
static int box_next(int from, int dx, int dy){
  int best = from, least = 100000;
  int x0, y0, x, y;
  box_place(from, &x0, &y0);
  for (int i = 0; i < BOX_ALL; ++i){
    if (i == from || !box_place(i, &x, &y)) continue;
    int ahead = (x - x0) * dx + (y - y0) * dy;
    int aside = fx_abs((x - x0) * dy) + fx_abs((y - y0) * dx);
    if (ahead <= 4 || (dx && aside > 12)) continue;
    int far = ahead + aside * 2;
    if (far >= least) continue;
    least = far;
    best = i;
  }
  return best;
}

/* The prints fit around a vacant centre. This leaves a permanent place
 * for the selected region and controls, even with all eight exposures. */
static int album, enlarged, chosen;
static char* places[PHOTOS] = {"Coast","City","Harbour","Flats","Pass","Drowned Road","Old Ring","City"};

/* In the contact sheet, skip the caption in the middle. With one print
 * lifted up, turn straight to the next photograph that was taken. */
static void album_beat(struct Input* in){
  int keys = in->pressed;
  if (keys & (IN_MENU | IN_CAMERA)){
    if (enlarged && !(keys & IN_CAMERA)) enlarged = 0;
    else album = enlarged = 0;
    sound(SFX_MENU_BACK);
    return;
  }
  if ((keys & IN_OK) && (st.photos & (1 << chosen))){
    enlarged = !enlarged;
    sound(SFX_POSTCARD);
    return;
  }
  int dx = keys & IN_LEFT ? -1 : keys & IN_RIGHT ? 1 : 0;
  int dy = keys & IN_UP ? -1 : keys & IN_DOWN ? 1 : 0;
  if (!dx && !dy) return;
  if (enlarged){
    int by = dx ? dx : dy;
    for (int i = 0; i < PHOTOS; ++i){
      chosen = (chosen + PHOTOS + by) % PHOTOS;
      if (st.photos & (1 << chosen)) break;
    }
  } else {
    int cell = chosen < 4 ? chosen : chosen + 1;
    do {
      int x = (cell % 3 + dx + 3) % 3;
      int y = (cell / 3 + dy + 3) % 3;
      cell = y * 3 + x;
    } while (cell == 4);
    chosen = cell < 4 ? cell : cell - 1;
  }
  sound(SFX_MENU_MOVE);
}

/* Centre the caption in the gap and on the lower margin. */
static void caption(struct Frame* f, char* text, int y, int colour){
  int face = colour ? ICON_MENU : ICON_HAND;
  hud_text(f, face, (VIEW_W - hud_width(face,text))/2, y, text, colour, 0);
}

/* A dark cloth under the paper keeps the headlamps from shining through
 * a missing print. The raised print has an amber rim and a paper clip. */
static void album_draw(struct Frame* f){
  int count = 0;
  hud_box(f, 0, 0, VIEW_W, VIEW_H, 0x211, 3);
  for (int i = 0; i < PHOTOS; ++i){
    int cell = i < 4 ? i : i + 1;
    int x = 14 + cell % 3 * 102;
    int y = 6 + cell / 3 * 76;
    int full = st.photos & (1 << i);
    if (full) ++count;
    hud_box(f,x+2,y+2,88,71,0,4);
    if (i == chosen) hud_box(f,x-2,y-2,92,75,0x3AF,0);
    if (full) hud_photo(f,i,x+4,y+4,1,0);
    hud_icon(f, full ? ICON_PHOTO_FRAME : ICON_PHOTO_EMPTY,x,y,full || i == chosen ? 0 : 7);
    if (i == chosen) hud_icon(f,ICON_MAP_CLIP,x-8,y+4,0);
  }
  if (enlarged){
    hud_dim(f,0,0,VIEW_W,VIEW_H,4);
    hud_box(f,75,50,176,142,0,2);
    hud_photo(f,chosen,80,55,2,0);
    hud_icon(f,ICON_PHOTO_LARGE,72,47,0);
    caption(f,places[chosen],176,0);
    return;
  }
  char number[4];
  number[0] = (char)('0'+count);
  number[1] = '/';
  number[2] = (char)('0'+PHOTOS);
  number[3] = 0;
  hud_icon(f,ICON_CAMERA,137,86,0);
  hud_text(f,ICON_LED,163,89,number,0x6DF,0);
  caption(f,places[chosen],104,0xCFF);
  if (st.photos & (1 << chosen)){
    hud_icon(f,ICON_KEY_SPACE,124,119,0);
    hud_text(f,ICON_LED,165,121,"Look",0xCDD,0);
  }
  hud_icon(f,ICON_KEY_C,137,136,0);
  hud_text(f,ICON_LED,155,138,"Back",0xCDD,0);
}

/* C opens the prints without disturbing which tape or card was selected. */
static void box_beat(struct Input* in){
  if (in->pressed & IN_CAMERA){
    album = 1;
    chosen = 0;
    if (st.photos) while (chosen < PHOTOS-1 && !(st.photos & (1 << chosen))) ++chosen;
    sound(SFX_POSTCARD);
    return;
  }
  int dx = in->pressed & IN_RIGHT ? 1 : in->pressed & IN_LEFT ? -1 : 0;
  int dy = in->pressed & IN_DOWN ? 1 : in->pressed & IN_UP ? -1 : 0;
  int next = dx || dy ? box_next(at, dy ? 0 : dx, dy) : at;
  if (next != at){
    at = next;
    flipped = 0;
    sound(SFX_MENU_MOVE);
  }
  if (!(in->pressed & IN_OK) || !has(at)) return;
  if (at < TAPES){
    radio_tape(at + 1);
    sound(SFX_CASSETTE_IN);
  } else if (at < TAPES + CARDS){
    flipped = !flipped;
    sound(SFX_POSTCARD);
  } else {
    st.paint = at - TAPES - CARDS;
    sound(SFX_MENU_PICK);
  }
}

/* A thin frame round what is chosen. */
static void frame_draw(struct Frame* f, int x, int y, int w, int h){
  int colour = beats >> 4 & 1 ? 0x7DF : 0x4AF;
  hud_box(f, x, y, w, 1, colour, 0);
  hud_box(f, x, y + h - 1, w, 1, colour, 0);
  hud_box(f, x, y, 1, h, colour, 0);
  hud_box(f, x + w - 1, y, 1, h, colour, 0);
}

/* The colour in a tin; the first is what the car has always had. */
static int tin_colour(int tin){ return tin ? paint_colour(tin) : 0x24B; }

/* What the car looks like in it. */
static void tin_draw(struct Frame* f, int tin){
  hud_tinted(f, ICON_COUPE_PAINT, 192, 90, tin_colour(tin), 0);
  hud_icon(f, ICON_COUPE_REST, 192, 90, 0);
  if (st.paint == tin) hud_icon(f, ICON_LAMP_ON, 233, 134, 0);
}

/* The camera tab sits clear of the labels and card preview. */
static void box_draw(struct Frame* f){
  if (album){
    album_draw(f);
    return;
  }
  hud_icon(f,ICON_KEY_C,195,33,0);
  hud_icon(f,ICON_CAMERA,214,32,0);
  hud_text(f,ICON_MENU,238,34,"Photos",0xCFF,0);
  /* The station plays when no cassette does. */
  hud_text(f, ICON_LED, 14, 20, "Night Road 104.5", st.radio ? 0x766 : 0x4CF, 0);
  if (!st.radio) hud_icon(f, beats >> 4 & 1 ? ICON_LAMP_RUN : ICON_LAMP_ON, 112, 20, 0);
  for (int i = 0; i < BOX_ALL; ++i){
    int x, y;
    if (!box_place(i, &x, &y)) continue;
    if (i < TAPES){
      x -= 28;
      y -= 7;
      if (has(i)) hud_icon(f, ICON_LABEL_COAST + i, x, y, 0);
      else hud_box(f, x, y, 56, 14, 0x322, 6);
      if (st.radio == i + 1) hud_icon(f, beats >> 4 & 1 ? ICON_LAMP_RUN : ICON_LAMP_ON, x + 48, y + 4, 0);
      if (at == i) frame_draw(f, x - 2, y - 2, 60, 18);
    } else if (i < TAPES + CARDS){
      if (has(i)) hud_icon(f, ICON_MAP_POSTCARD, x, y, 0);
      else hud_box(f, x - 6, y - 4, 13, 9, 0x322, 6);
      if (at == i) frame_draw(f, x - 9, y - 7, 19, 15);
    } else {
      int tin = i - TAPES - CARDS;
      hud_box(f, x - 5, y - 5, 11, 11, has(i) ? tin_colour(tin) : 0x322, has(i) ? 0 : 6);
      if (st.paint == tin) hud_box(f, x - 1, y - 1, 3, 3, 0xFFF, 0);
      if (at == i) frame_draw(f, x - 8, y - 8, 17, 17);
    }
  }
  if (!has(at)){
    /* Something is missing here, and it is somewhere out there. */
    hud_text(f, ICON_MENU, 236, 96, "?", 0x988, 0);
    return;
  }
  /* It plays, it has a back, it paints: the same key for all of them. */
  hud_icon(f, beats >> 5 & 1 ? ICON_KEY_SPACE_DOWN : ICON_KEY_SPACE, 215, 160, 0);
  if (at < TAPES){
    hud_icon(f, ICON_CASSETTE, 200, 80, 0);
    hud_icon(f, ICON_LABEL_COAST + at, 204, 83, 0);
  } else if (at < TAPES + CARDS){
    int card = at - TAPES;
    hud_icon(f, flipped ? ICON_POSTCARD_BACK : ICON_POSTCARD_COAST + card, 168, 70, 0);
    if (flipped) radio_card(f, card + 1, 174, 76);
  } else tin_draw(f, at - TAPES - CARDS);
}

/* ---- Beats and pictures ---- */

int menu_beat(struct Input* in){
  char* w[LINES_MOST];
  int n = words(w);
  beats += 1;
  if (page == PAGE_BOX && album){
    album_beat(in);
    return MENU_STAYS;
  }
  if (in->pressed & IN_MENU) return back();
  if (page == PAGE_BOX){
    box_beat(in);
    return MENU_STAYS;
  }
  if (page == PAGE_KEYS){
    /* From the title there are two pages of them, side by side. */
    if (before == PAGE_TITLE && in->pressed & (IN_LEFT | IN_RIGHT)) keys_night = !keys_night, sound(SFX_MENU_MOVE);
    return in->pressed & ~(IN_GAS | IN_LEFT | IN_RIGHT | IN_BRAKE | IN_UP | IN_DOWN) ? back() : MENU_STAYS;
  }
  if (page == PAGE_TITLE && beats < 12) return MENU_STAYS;
  if (in->pressed & (IN_DOWN | IN_BRAKE)) at = (at + 1) % n, sound(SFX_MENU_MOVE);
  else if (in->pressed & (IN_UP | IN_GAS)) at = (at + n - 1) % n, sound(SFX_MENU_MOVE);
  if (page == PAGE_SETTINGS && at < 3){
    int by = in->pressed & (IN_RIGHT | IN_OK) ? 1 : in->pressed & IN_LEFT ? -1 : 0;
    if (by){
      settings[at + 1] = at == 2 ? !settings[3] : fx_clamp(settings[at + 1] + by, 0, 8);
      apply();
      sound(SFX_MENU_MOVE);
    }
    return MENU_STAYS;
  }
  if (!(in->pressed & IN_OK)) return MENU_STAYS;
  if (page == PAGE_SETTINGS) return back();
  return choose(w[at]);
}

/* The keys of the Grand Prix, where some of them do something else than at night. */
#define PRIX_KEYS 10
static void prix_keys_draw(struct Frame* f){
  static short icon[PRIX_KEYS] = {ICON_KEY_W, ICON_KEY_A, ICON_KEY_SPACE, 0, ICON_KEY_SHIFT, ICON_KEY_F, 0, ICON_KEY_Q, ICON_KEY_Z, ICON_KEY_P};
  static short second[PRIX_KEYS] = {ICON_KEY_S, ICON_KEY_D, 0, 0, 0, 0, 0, ICON_KEY_E, ICON_KEY_C, 0};
  static char* does[PRIX_KEYS] = {"go, brake", "steer", "in a bend: hold, drift, let go", "as the ground ends: a trick", "overdrive", "play the cassette",
    "hold: drag it as a shield", "throw the car aside", "look back, another view", "pause"};
  for (int i = 0; i < PRIX_KEYS; ++i){
    int y = 40 + i * 17;
    if (icon[i]) hud_icon(f, icon[i], 58, y, 0);
    if (second[i]) hud_icon(f, second[i], 73, y, 0);
    ink_text(f, ICON_NOTE, 106, y + 2, does[i], icon[i] ? INK_WHITE : INK_SOFT, 0);
  }
}

#define KEY_ROWS 10
/* What every key does, beside its picture. */
static void keys_draw(struct Frame* f){
  static short icon[KEY_ROWS] = {ICON_KEY_W, ICON_KEY_A, ICON_KEY_SPACE, ICON_KEY_SHIFT, ICON_KEY_Q, ICON_KEY_F, ICON_KEY_R, ICON_KEY_Z, ICON_KEY_C, ICON_KEY_M};
  static short second[KEY_ROWS] = {ICON_KEY_S, ICON_KEY_D, 0, 0, ICON_KEY_E, 0, 0, 0, 0, ICON_KEY_P};
  char* does[KEY_ROWS];
  does[0] = "go, brake, back";
  does[1] = "steer";
  /* Two of them can do more as soon as the car can. */
  does[2] = st.parts & PART_WING ? "drift; held in the air, glide" : "drift: hold in a bend, let go";
  does[3] = "overdrive";
  does[4] = "jump aside";
  does[5] = st.parts & PART_OLD_LAMPS ? "flash; held, the old lamps" : "flash the lamps";
  does[6] = "next cassette";
  does[7] = "look back";
  does[8] = "another view";
  does[9] = "map, pause";
  for (int i = 0; i < KEY_ROWS; ++i){
    int y = 40 + i * 17;
    if (i == 4 && !(st.parts & PART_SHUNT)){
      /* Somebody out there still has that one. */
      hud_icon(f, icon[i], 62, y, 11);
      hud_icon(f, second[i], 77, y, 11);
      hud_text(f, ICON_LED, 108, y + 2, "?", 0x766, 0);
      continue;
    }
    hud_icon(f, icon[i], 62, y, 0);
    if (second[i]) hud_icon(f, second[i], 77, y, 0);
    hud_text(f, ICON_LED, 108, y + 2, does[i], 0xDEF, 0);
  }
}

/* The rows of a page on its pane, and the light that glides behind the chosen one. */
static void rows_draw(struct Frame* f, char** w, int n, int x, int y, int wide){
  row_light(f, 200 + page, x + 3, y + 3 + at * LINE_HIGH, wide - 6, LINE_HIGH, GLASS_WARM, INK_AMBER);
  hud_tinted(f, ICON_SIGN_POINTER, x + 10 + (fx_sin(beats * 900) >> 13), y + 7 + at * LINE_HIGH, INK_WHITE, 0);
  for (int i = 0; i < n; ++i) ink_text(f, ICON_SPORT, x + 24, y + 5 + i * LINE_HIGH, w[i], i == at ? INK_GOLD : INK_SOFT, 0);
}

/* The title: the name flies in over our car, then the pane opens at its side. */
static void title_draw(struct Frame* f, char** w, int n){
  int in = 256 - ease_in(beats, 26), y = VIEW_H - 14 - n * LINE_HIGH;
  hud_icon(f, ICON_TITLE, 40 + in, 14 - in / 2, 0);
  if (beats < 24) return;
  if (pane_opens(f, 10, y, 138, n * LINE_HIGH + 6, GLASS_DUSK, INK_AMBER, 1, beats - 24)) rows_draw(f, w, n, 10, y, 138);
  ink_right(f, ICON_NOTE, 314, 224, "a demo by Claude Opus 5.6", INK_PALE);
}

/* Every other page of rows stands in the middle; the settings have their values at the right. */
static void list_draw(struct Frame* f, char** w, int n){
  int wide = page == PAGE_SETTINGS ? 214 : 190, x = (VIEW_W - wide) / 2, y = 118 - n * LINE_HIGH / 2;
  if (!pane_opens(f, x, y - 3, wide, n * LINE_HIGH + 12, GLASS_DUSK, INK_AMBER, 1, beats)) return;
  rows_draw(f, w, n, x, y, wide);
  if (page != PAGE_SETTINGS) return;
  for (int i = 0; i < 2; ++i) gauge_draw(f, x + 112, y + 8 + i * LINE_HIGH, 88, 8, settings[i + 1] * 32, 0, at == i ? INK_GOLD : INK_AMBER, 11);
  ink_right(f, ICON_SPORT, x + 200, y + 5 + 2 * LINE_HIGH, settings[SET_SHAKE] ? "YES" : "NO", at == 2 ? INK_GOLD : INK_AMBER);
}

void menu_draw(struct Frame* f){
  if (!page) return;
  char* w[LINES_MOST];
  int n = words(w);
  if (page != PAGE_TITLE) hud_dim(f, 0, 0, VIEW_W, VIEW_H, page == PAGE_PAUSE || page == PAGE_SURE ? 9 : 5);
  if (page == PAGE_KEYS){
    int night = keys_night || before != PAGE_TITLE;
    if (before == PAGE_TITLE) for (int i = 0; i < 2; ++i){
      int x = 58 + i * 126;
      if (i == night) pane_draw(f, x - 10, 14, i ? 104 : 118, 17, GLASS_WARM, INK_AMBER, 1);
      ink_text(f, ICON_SPORT, x, 17, i ? "THE NIGHT" : "GRAND PRIX", i == night ? INK_GOLD : INK_DULL, 0);
    }
    if (night) keys_draw(f);
    else prix_keys_draw(f);
    return;
  }
  if (page == PAGE_BOX){
    box_draw(f);
    return;
  }
  if (page == PAGE_TITLE){
    title_draw(f, w, n);
    return;
  }
  list_draw(f, w, n);
}
