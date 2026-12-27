/* The title, the pause and the settings: words on the darkened picture, chosen with the
 * arrows or the mouse wheel, Enter or a click. */
#include "../crt/sys.h"
#include "game.h"
#include "plat.h"
#include "crew.h"
#include "menu.h"
#include "icons.h"
#include "../crt/ps2.h"

#define SETTINGS_NAME "/delve2/settings.dat"
#define SETTINGS 5
#define SETTINGS_MAGIC 0x54455344

/* What is kept: a magic number, then the values. */
static int settings[6] = {SETTINGS_MAGIC, 5, 0, 6, 6, 1};
#define SET_MOUSE 1
#define SET_INVERT 2
#define SET_MUSIC 3
#define SET_EFFECTS 4
#define SET_EDGE 5

/* Push current settings[] values into input sensitivity/flags and audio output levels. */
static void apply(void){
  input_speed = fx_clamp(settings[SET_MOUSE], 1, 9);
  input_invert = settings[SET_INVERT];
  input_edge = settings[SET_EDGE];
  audio_levels(settings[SET_MUSIC], settings[SET_EFFECTS]);
}

void menu_settings_load(void){
  static int kept[6];
  if (plat_read_file(SETTINGS_NAME, kept, 24) == 24 && kept[0] == SETTINGS_MAGIC) for (int i = 1; i < 6; ++i) settings[i] = kept[i];
  apply();
}

/* Wait for the next refresh. */
static void refresh(void){
  static int last;
  while ((int)get_vga_frame_counter() == last) sleep(1);
  last = get_vga_frame_counter();
}

/* Screen y coordinate for item i of a vertically centred `count`-line menu. */
static int line_y(int count, int i){ return 118 - count * 9 + i * 18; }

/* One line of a menu in the middle of the picture. */
static void line(struct Frame* f, int y, char* text, int chosen){
  int w = hud_width(text);
  int x = (VIEW_W - w) / 2;
  if (chosen) hud_box(f, x - 14, y - 5, 6, 2, 0x5E3, 0);
  if (chosen) hud_box(f, x + w + 8, y - 5, 6, 2, 0x5E3, 0);
  hud_text(f, x, y, text, chosen ? 0 : 7);
}

/* "mouse speed  5" and the like. */
static char* setting_text(int i){
  static char text[40];
  char* name = i == 1 ? "Mouse speed" : i == 2 ? "Mouse up looks" : i == 3 ? "Music" : i == 4 ? "Sounds" : "Turn at the window's edge";
  int n = 0;
  while (*name) text[n++] = *name++;
  text[n++] = ' ';
  text[n++] = ' ';
  char* v = i == 2 ? (settings[2] ? "down" : "up") : i == 5 ? (settings[5] ? "yes" : "no") : 0;
  if (v) while (*v) text[n++] = *v++;
  else text[n++] = (char)('0' + settings[i]);
  text[n] = 0;
  return text;
}

/* Change a setting by one. */
static void change(int i, int by){
  if (i == SET_INVERT || i == SET_EDGE) settings[i] = !settings[i];
  else settings[i] = fx_clamp(settings[i] + by, i == SET_MOUSE ? 1 : 0, i == SET_MOUSE ? 9 : 8);
  apply();
}

/* The page of settings. draw: what is behind it. */
static void settings_page(void (*draw)(struct Frame* f)){
  int at = 1;
  while (!plat_interrupted){
    refresh();
    input_poll();
    int key = input_key();
    while (key){
      if (key == KEY_DOWN || key == 's' || key == KEY_TAB) at = at % SETTINGS + 1;
      else if (key == KEY_UP || key == 'w') at = (at + SETTINGS - 2) % SETTINGS + 1;
      else if (key == KEY_LEFT || key == 'a' || key == '-') change(at, -1);
      else if (key == KEY_RIGHT || key == 'd' || key == KEY_ENTER || key == ' ' || key == KEY_CLICK_LEFT || key == '+') change(at, 1);
      else if (key == KEY_BACKSPACE || key == 'p' || key == 'q' || key == KEY_CLICK_RIGHT){
        plat_write_file(SETTINGS_NAME, settings, 24);
        audio_effect(SFX_MENU_BACK, 120);
        return;
      }
      audio_effect(SFX_MENU_MOVE, 100);
      key = input_key();
    }
    struct Frame* f = crew_frame();
    draw(f);
    for (int i = 1; i <= SETTINGS; ++i) line(f, line_y(SETTINGS, i - 1) + 12, setting_text(i), i == at);
    crew_draw();
    audio_turn();
  }
}

/* A picture of a key with its left side at x; where the next thing goes. */
static int cap(struct Frame* f, int icon, int x, int y){
  hud_icon(f, icon, x + icon_width(icon) / 2, y - 4, 0);
  return x + icon_width(icon) + 1;
}

#define KEY_ROWS 12
#define COLUMN_STAFF 12              /* what the hands do with the staff, and all the rest */
#define COLUMN_BODY 184

/* What every key does, beside its picture. draw: what is behind it. Any key ends it. */
static void keys_page(void (*draw)(struct Frame* f)){
  static short icon[KEY_ROWS] = {ICON_MOUSE_RIGHT, ICON_MOUSE_LEFT, ICON_KEY_Q, ICON_KEY_E, ICON_KEY_W, ICON_KEY_SPACE, ICON_KEY_SHIFT, ICON_KEY_C, ICON_KEY_Z, ICON_KEY_TAB, ICON_KEY_M, ICON_KEY_P};
  static char* does[KEY_ROWS] = {"write", "send it, or a spark", "say it to oneself", "set it down", "walk", "jump", "dash", "crouch", "look closer", "book", "map", "pause"};
  while (!plat_interrupted){
    refresh();
    input_poll();
    if (input_key()){
      input_calm();
      audio_effect(SFX_MENU_BACK, 120);
      return;
    }
    struct Frame* f = crew_frame();
    draw(f);
    for (int i = 0; i < KEY_ROWS; ++i){
      int body = i >= 4;
      int y = body ? 44 + (i - 4) * 21 : 76 + i * 27;
      int x = cap(f, icon[i], body ? COLUMN_BODY : COLUMN_STAFF, y);
      if (i == 0) x = cap(f, ICON_KEY_F, x, y);
      if (i == 0) for (int k = 0; k < 4; ++k) x = cap(f, ICON_ARROW_U + k, x, y);
      if (i == 4) for (int k = 1; k < 4; ++k) x = cap(f, ICON_KEY_W + k, x, y);
      hud_text(f, x + 5, y, does[i], 1);
    }
    crew_draw();
    audio_turn();
  }
}

/* Two answers under a question, the harmless one first. 1 if the other one is chosen. */
static int sure(void (*draw)(struct Frame* f), char* no, char* yes){
  int at = 0;
  while (!plat_interrupted){
    refresh();
    input_poll();
    int key = input_key();
    while (key){
      if (key == KEY_DOWN || key == KEY_UP || key == 's' || key == 'w' || key == KEY_TAB) at = 1 - at;
      else if (key == KEY_ENTER || key == ' ' || key == KEY_CLICK_LEFT){
        audio_effect(SFX_MENU_PICK, 140);
        return at;
      } else if (key == KEY_BACKSPACE || key == KEY_CLICK_RIGHT) return 0;
      audio_effect(SFX_MENU_MOVE, 100);
      key = input_key();
    }
    struct Frame* f = crew_frame();
    draw(f);
    line(f, 160, no, at == 0);
    line(f, 178, yes, at == 1);
    crew_draw();
    audio_turn();
  }
  return 0;
}

/* The game behind a menu, dark. */
static void behind(struct Frame* f){
  game_draw(f);
  f->tint = 0;
  f->tint_by = 11;
}

int menu_pause(void){
  static char* words[4];
  int at = 0;
  words[0] = "Go on";
  words[1] = "Keys";
  words[2] = "Settings";
  words[3] = "Save and leave";
  input_calm();
  hums_clear();
  audio_effect(SFX_MENU_PICK, 120);
  while (!plat_interrupted){
    refresh();
    input_poll();
    int key = input_key();
    while (key){
      if (key == KEY_DOWN || key == 's' || key == KEY_TAB) at = (at + 1) % 4;
      else if (key == KEY_UP || key == 'w') at = (at + 3) % 4;
      else if (key == 'p' || key == KEY_BACKSPACE){
        input_calm();
        return 0;
      } else if (key == KEY_ENTER || key == ' ' || key == KEY_CLICK_LEFT){
        audio_effect(SFX_MENU_PICK, 120);
        if (at == 0){
          input_calm();
          return 0;
        }
        if (at == 1) keys_page(behind);
        if (at == 2) settings_page(behind);
        if (at == 3) return 1;
      }
      audio_effect(SFX_MENU_MOVE, 100);
      key = input_key();
    }
    struct Frame* f = crew_frame();
    behind(f);
    for (int i = 0; i < 4; ++i) line(f, line_y(4, i), words[i], i == at);
    crew_draw();
    audio_turn();
  }
  return 1;
}

static int title_beats;

/* One of the small lights on the rail. Ripples carry broken pieces
 * of its colour into the foreground, out of phase with each other. */
static void wick(struct Frame* f, int x, int y, int colour, int by){
  int time = title_beats + x*37;
  int k = (fx_sin(time*431) + fx_sin(time*927)) >> 14;
  hud_box(f,x-4,y-4,9,9,colour,fx_max(by,15));
  hud_box(f,x-2,y-2,5,5,colour,fx_max(by,13+k));
  hud_box(f,x-1,y,3,1,colour,fx_max(by,6));
  hud_box(f,x,y-1,1,3,colour,by);
  for (int j = 0; j < 6; ++j){
    int a = time*(236+31*j) + j*17833;
    int drift = fx_sin(a)>>13;
    int row = 200 + j*j;
    int r = 1 + ((fx_sin(a+9876)+16384)>>14);
    hud_box(f,x-r+drift,row,r*2+1,1,colour,fx_max(by,12+(fx_sin(a*2)>>13)));
  }
}

/* Leave the middle of the pool dark for the words. The still surface
 * and the dust also serve as the background of the settings page. */
static void pool(struct Frame* f){
  title_beats += 1;
  f->figures = 0;
  f->glows = 0;
  f->strokes = 0;
  f->flats = 0;
  f->tint_by = 0;
  f->fade = 0;
  f->fade_to = 0;
  f->scene.nglim = 0;
  f->scene.cam.x = 0;
  f->scene.cam.y = 0;
  f->scene.cam.z = 0;
  f->scene.cam.yaw = 0;
  f->scene.cam.pitch = 0;
  f->scene.cam.roll = 0;
  f->scene.cam.focal = FOCAL;
  f->scene.cam.zone = -1;
  int by = fx_clamp(16 - title_beats/9,0,16);
  hud_icon(f,ICON_DEPTHS,160,120,by);
  wick(f,63,156,0x6CF,by);
  wick(f,256,156,0xBE6,by);
  wick(f,236,166,0xAC5,by);
  for (int i = 0; i < 19; ++i){
    int t = title_beats*(1+i%3)+i*157;
    int y = 190-((t>>3)&63);
    int x = 65+i*73%48+(fx_sin(t*109)>>12);
    int fade = fx_max(by,fx_min(16,10+fx_abs(y-158)/5));
    hud_box(f,i%2 ? 319-x : x,y,1,1,i%2 ? 0xCF8 : 0x9DF,fade);
  }
}

/* A gleam rises slowly through the crystal seams. */
static void title_page(struct Frame* f){
  pool(f);
  int fade = title_beats < 60 ? 16 - title_beats * 16 / 60 : 0;
  int glow = fx_clamp((title_beats - 55)/4,0,11) + (fx_sin(title_beats * 196) >> 12);
  hud_icon(f, ICON_TITLE, VIEW_W / 2, 66, fade);
  hud_light(f, ICON_TITLE_LIGHT, VIEW_W / 2, 66, fx_clamp(16 - glow, 0, 16));
  hud_icon(f, ICON_SUBTITLE, VIEW_W / 2, 116, title_beats < 120 ? 16 : fx_max(16 - (title_beats - 120) / 5, 0));
  hud_text(f, 8, 228, "Claude Opus 5.6", fx_max(6, 16 - title_beats / 20));
}

#define TITLE_KEYS -2
#define TITLE_SETTINGS -1

int menu_title(void){
  static char* words[6];
  static int actions[6];
  /* Go on uses this verified image. The title and settings leave it alone. */
  int have = save_read() == 0;
  int has_evening = have && (st.flags & SAVED_END);
  int at = 0;
  int count = 0;
  if (have){
    words[count] = "Go on";
    actions[count++] = MENU_GO_ON;
  }
  if (has_evening){
    words[count] = "Evening game";
    actions[count++] = MENU_EVENING;
  }
  words[count] = "Begin";
  actions[count++] = MENU_NEW;
  words[count] = "Keys";
  actions[count++] = TITLE_KEYS;
  words[count] = "Settings";
  actions[count++] = TITLE_SETTINGS;
  words[count] = "Leave";
  actions[count++] = MENU_QUIT;
  int top_y = count > 5 ? 142 : count > 4 ? 146 : 152;
  int step_y = count > 5 ? 14 : count > 4 ? 15 : 17;
  title_beats = 0;
  hums_clear();
  audio_music(MUSIC_TITLE);
  audio_room(ROOM_SMALL_PLACE);
  input_calm();
  while (!plat_interrupted){
    refresh();
    input_poll();
    int key = input_key();
    while (key){
      if (key == KEY_DOWN || key == 's' || key == KEY_TAB) at = (at + 1) % count;
      else if (key == KEY_UP || key == 'w') at = (at + count - 1) % count;
      else if (key == KEY_ENTER || key == ' ' || key == KEY_CLICK_LEFT){
        int what = actions[at];
        audio_effect(SFX_MENU_PICK, 140);
        if (what == TITLE_KEYS) keys_page(pool);
        else if (what == TITLE_SETTINGS) settings_page(pool);
        else if (what != MENU_NEW || !have || sure(title_page, "Keep the old game", "Begin anew")) return what;
      }
      audio_effect(SFX_MENU_MOVE, 100);
      key = input_key();
    }
    struct Frame* f = crew_frame();
    title_page(f);
    if (title_beats > 100) for (int i = 0; i < count; ++i) line(f, top_y + i * step_y, words[i], i == at);
    crew_draw();
    audio_turn();
  }
  return MENU_QUIT;
}
