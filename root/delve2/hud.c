/* What lies over the picture: flames of life, breath, the middle of the view, names, and the
 * few hints. Nothing stays longer than it is needed. */
#include "game.h"
#include "icons.h"
#include "chart.h"

#define MAP_WORTH 420                /* so many known places make a map worth looking at */

static int hint = -1;
static int hint_time;
static int hint_shown[HINTS];        /* how often each has been given */
static char* title_text;
static int title_time;
static int flames_time;              /* ticks for which the flames are still to be seen */
static int flames_before;
static int breath_before;
static int crystals_before;
static int crystals_time;            /* ticks for which one still sees what they add up to */

static struct Flat* flat_new(struct Frame* f, int kind, int x, int y, int fade){
  static struct Flat none;
  struct Flat* t = f->flats < FLATS_MAX ? &f->flat[f->flats++] : &none;
  t->kind = (short)kind;
  t->what = 0;
  t->x = (short)x;
  t->y = (short)y;
  t->w = 0;
  t->h = 0;
  t->colour = 0;
  t->fade = (short)fade;
  return t;
}

/* Queue a 2D icon sprite onto the frame if fade is still visible (< 16). */
void hud_icon(struct Frame* f, int icon, int x, int y, int fade){
  if (fade < 16) flat_new(f, FLAT_ICON, x, y, fade)->what = (short)icon;
}

void hud_light(struct Frame* f, int icon, int x, int y, int fade){
  if (fade < 16) flat_new(f, FLAT_ADD, x, y, fade)->what = (short)icon;
}

/* Queue a solid-colour 2D rectangle (0x0BGR) onto the frame. */
void hud_box(struct Frame* f, int x, int y, int w, int h, int colour, int fade){
  struct Flat* t = flat_new(f, FLAT_BOX, x, y, fade);
  t->w = (short)w;
  t->h = (short)h;
  t->colour = (short)colour;
}

void hud_sheet(struct Frame* f, int down){ flat_new(f, FLAT_SHEET, 0, down, 0); }

/* The width of a letter, with its gap. */
static int letter(int c){ return c == ' ' ? 4 : c > 32 && c < 127 ? icon_width(ICON_FONT + c - 33) : 0; }

/* Measure the pixel width of an ASCII string in the HUD bitmap font. */
int hud_width(char* text){
  int w = 0;
  for (; *text; ++text) w += letter(*text);
  return w;
}

/* Draw an ASCII string in the HUD bitmap font at (x, y) and return the ending x coordinate. */
int hud_text(struct Frame* f, int x, int y, char* text, int fade){
  for (; *text; ++text){
    if (*text > 32 && *text < 127) hud_icon(f, ICON_FONT + *text - 33, x, y, fade);
    x += letter(*text);
  }
  return x;
}

void hud_title(char* text){
  title_text = text;
  title_time = text ? 1 : 0;
}

/* Show a control hint at bottom centre unless already shown three times or suppressed by progress. */
void hud_hint(int which){
  if (which == HINT_WRITE && (st.flags & SAVED_WRITTEN)) return;
  if (hint_shown[which] >= 3 || hint == which) return;
  hint = which;
  hint_time = 0;
  hint_shown[which] += 1;
}

/* A hint is over when one does what it shows. */
void hud_beat(struct Input* in){
  if (title_time && ++title_time > 330) title_time = 0;
  if (pl.flames != flames_before || pl.breath < breath_before) flames_time = 300;
  flames_before = pl.flames;
  breath_before = pl.breath;
  if (flames_time) flames_time -= 1;
  if (st.crystals > crystals_before) crystals_time = 260;
  crystals_before = st.crystals;
  if (crystals_time) crystals_time -= 1;
  /* The first signs on the staff: what can be done with them. */
  if (g_staff.loaded[0] != SIGN_NONE && hint < 0 && hint_shown[HINT_SAY] < 3) hud_hint(HINT_SAY);
  /* The first time one can have lost one's way. */
  if (hint < 0 && !g_chart.opened && g_beats % 512 == 300 && st.region >= REGION_MINE && st.region <= REGION_HOUSE && hint_shown[HINT_MAP] < 2 && chart_many() > MAP_WORTH) hud_hint(HINT_MAP);
  if (hint < 0) return;
  hint_time += 1;
  int done = hint == HINT_WRITE ? g_staff.loaded[0] != SIGN_NONE : hint == HINT_SAY ? g_staff.sent > 0 : hint == HINT_JUMP ? in->pressed & IN_JUMP :
             hint == HINT_DASH ? in->pressed & IN_DASH : hint == HINT_CROUCH ? in->pressed & IN_CROUCH : hint == HINT_BOOK || hint == HINT_MAP ? in->pressed & IN_BOOK :
             hint == HINT_WALK ? hint_time > 60 && (in->held & (IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT)) : in->pressed & IN_SEND;
  if ((done && (hint_time > 20 || hint == HINT_BOOK)) || hint_time > 900){
    if (done) hint_shown[hint] = 3;
    hint = -1;
  }
}

/* The mouse with its right button, and the strokes of the sign that one stands before. */
static void draw_hint(struct Frame* f){
  int fade = hint_time < 20 ? 16 - hint_time * 16 / 20 : hint_time > 860 ? (hint_time - 860) * 16 / 40 : 0;
  int x = VIEW_W / 2;
  int y = 186;
  if (hint == HINT_WRITE){
    hud_icon(f, ICON_MOUSE_RIGHT, x - 34, y, fade);
    int sign = realm_shown_sign();
    if (sign >= 0) for (int k = 0; k < g_sign[sign].strokes; ++k){
      static int arrow[4] = {ICON_ARROW_D, ICON_ARROW_L, ICON_ARROW_R, ICON_ARROW_U};
      int on = (hint_time / 24) % (g_sign[sign].strokes + 2) == k;
      hud_icon(f, arrow[(int)g_sign[sign].stroke[k]], x - 10 + k * 16, y, fx_max(fade, on ? 0 : 8));
    }
  } else if (hint == HINT_SAY){
    int on = hint_time / 50 % 3;
    hud_icon(f, ICON_MOUSE_LEFT, x - 52, y, fade);
    hud_icon(f, ICON_SAY_SEND, x - 32, y, fx_max(fade, on == 0 ? 0 : 7));
    hud_icon(f, ICON_KEY_Q, x - 6, y, fade);
    hud_icon(f, ICON_SAY_SELF, x + 13, y, fx_max(fade, on == 1 ? 0 : 7));
    hud_icon(f, ICON_KEY_E, x + 38, y, fade);
    hud_icon(f, ICON_SAY_SET, x + 57, y, fx_max(fade, on == 2 ? 0 : 7));
  } else if (hint == HINT_WALK){
    hud_icon(f, ICON_KEY_W, x, y - 16, fade);
    hud_icon(f, ICON_KEY_A, x - 16, y, fade);
    hud_icon(f, ICON_KEY_S, x, y, fade);
    hud_icon(f, ICON_KEY_D, x + 16, y, fade);
  } else hud_icon(f, hint == HINT_JUMP ? ICON_KEY_SPACE : hint == HINT_DASH ? ICON_KEY_SHIFT : hint == HINT_CROUCH ? ICON_KEY_C : hint == HINT_BOOK ? ICON_KEY_TAB : hint == HINT_MAP ? ICON_KEY_M : ICON_MOUSE_LEFT, x, y, fade);
}

/* The tall letter for a character, or -1. */
static int big_letter(int c){ return c >= 'A' && c <= 'Z' ? ICON_BIG + c - 'A' : c >= 'a' && c <= 'z' ? ICON_BIG + c - 'a' : -1; }

/* A name in tall letters, wide apart. */
static void draw_title(struct Frame* f){
  int fade = title_time < 50 ? 16 - title_time * 16 / 50 : title_time > 270 ? (title_time - 270) * 16 / 60 : 0;
  int w = 0;
  if (fade >= 16) return;
  for (char* s = title_text; *s; ++s) w += (big_letter(*s) >= 0 ? icon_width(big_letter(*s)) : 8) + 3;
  int x = (VIEW_W - w) / 2;
  for (char* s = title_text; *s; ++s){
    int c = big_letter(*s);
    if (c >= 0) hud_icon(f, c, x, 70, fade);
    x += (c >= 0 ? icon_width(c) : 8) + 3;
  }
}

/* What the next notch of the staff brings, and how many crystals it takes to get there: one
 * mark for each, those that one has are lit. */
static void draw_crystals(struct Frame* f){
  static short notch[9] = {12, 24, 36, 40, 48, 60, 75, 90, 105};
  static char brings[9] = {ICON_FLAME, ICON_BREATH, ICON_FLAME, ICON_SAY_SEND, ICON_BREATH, ICON_FLAME, ICON_BREATH, ICON_FLAME, ICON_BREATH};
  int k = 0;
  int fade = crystals_time > 240 ? (crystals_time - 240) * 16 / 20 : crystals_time < 40 ? 16 - crystals_time * 16 / 40 : 0;
  /* A notch that has just been reached is shown full for this once. */
  while (k < 8 && st.crystals > notch[k]) ++k;
  int from = k ? notch[k - 1] : 0;
  int many = notch[k] - from;
  int x = VIEW_W / 2 - many * 7 / 2;
  if (st.crystals > notch[8]) return;
  hud_icon(f, ICON_CRYSTAL, x - 12, 188, fade);
  for (int i = 0; i < many; ++i){
    int have = i < st.crystals - from;
    int new = i == st.crystals - from - 1 && (crystals_time & 16);
    hud_box(f, x + i * 7, 186, 4, 4, new ? 0xDFD : have ? 0x5D3 : 0x443, fx_max(fade, have ? 0 : 5));
  }
  hud_icon(f, brings[k], x + many * 7 + 9, 188, fx_max(fade, st.crystals >= notch[k] ? 0 : 6));
}

/* Submit the crystal-notch bar, fading flame/breath pips, crosshair, active hint, and title to the frame. */
void hud_draw(struct Frame* f){
  if (crystals_time && hint < 0) draw_crystals(f);
  if (st.flags & SAVED_STAFF){
    /* Flames, each worth four quarters; they fade when nothing happens. */
    int most = flames_most() / 4;
    int away = flames_time || pl.flames < flames_most() ? 0 : 9;
    for (int i = 0; i < most; ++i){
      int left = pl.flames - i * 4;
      hud_icon(f, left >= 4 ? ICON_FLAME : left > 0 ? ICON_FLAME_LOW : ICON_FLAME_OUT, 14 + i * 11, 218, left <= 0 ? 5 : away);
    }
    int breaths = breath_most() / 16;
    away = pl.breath < breath_most() || g_staff.writing || g_staff.loaded[0] != SIGN_NONE ? 0 : 9;
    for (int i = 0; i < breaths; ++i){
      int left = pl.breath - i * 16;
      hud_icon(f, left >= 16 ? ICON_BREATH : left >= 8 ? ICON_BREATH_HALF : ICON_BREATH_OUT, 13 + i * 9, 204, away);
    }
  }
  if (!g_staff.writing && !pl.dead) hud_icon(f, g_staff.loaded[0] != SIGN_NONE ? ICON_AIM_SIGN : ICON_AIM, VIEW_W / 2, VIEW_H / 2, 4);
  if (hint >= 0) draw_hint(f);
  if (title_time) draw_title(f);
}
