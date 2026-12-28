/* The drawing kit of the display and the pages (ui.h). It runs in the parent while it fills the frame. */
#include "ui.h"

/* Commands beyond the frame's room go to a sink of their own. */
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

void hud_icon(struct Frame* f, int icon, int x, int y, int fade){
  if (fade < 16) flat_new(f, FLAT_ICON, x, y, fx_max(fade, 0))->what = (short)icon;
}

/* The dark edge of an icon stays dark unless FLAT_FULL is set. */
void hud_tinted(struct Frame* f, int icon, int x, int y, int colour, int fade){
  if (fade >= 16) return;
  struct Flat* t = flat_new(f, FLAT_ICON, x, y, fx_max(fade, 0));
  t->what = (short)icon;
  /* The greys as they are: white costs nothing to mix. */
  t->colour = (short)(colour == UI_WHITE ? 0 : colour);
}

/* Boxes, dims and panes have the same fields. */
static struct Flat* area(struct Frame* f, int kind, int x, int y, int w, int h, int colour, int fade){
  struct Flat* t = flat_new(f, kind, x, y, fade);
  t->w = (short)w;
  t->h = (short)h;
  t->colour = (short)colour;
  return t;
}

/* `fade`: how thin, 0 solid .. 15; from 16 on nothing is drawn. */
void hud_box(struct Frame* f, int x, int y, int w, int h, int colour, int fade){
  if (fade < 16 && w > 0 && h > 0) area(f, FLAT_BOX, x, y, w, h, colour, fx_max(fade, 0));
}

/* Makes the picture darker there; the smaller `fade`, the more. */
void hud_dim(struct Frame* f, int x, int y, int w, int h, int fade){
  if (fade < 16) area(f, FLAT_DIM, x, y, w, h, 0, fx_max(fade, 0));
}

/* The slot belongs to photo.h; `large` is 1 or 2. */
void hud_photo(struct Frame* f, int number, int x, int y, int large, int fade){
  if (fade >= 16) return;
  struct Flat* t = flat_new(f, FLAT_PHOTO, x, y, fx_max(fade, 0));
  t->what = (short)number;
  t->w = (short)large;
}

/* By how much the next letter of a face reaches into the box of the last one. */
static int overlap(int face){ return face == ICON_SMALL ? 1 : face == ICON_NAME ? 3 : 0; }

int hud_text(struct Frame* f, int face, int x, int y, char* text, int colour, int fade){
  int back = overlap(face);
  for (; *text; ++text){
    int c = *text;
    if (c < 32 || c > 126) continue;
    if (c > 32) hud_tinted(f, face + c - 32, x, y, colour, fade);
    x += icon_width(face + c - 32) - back;
  }
  return x;
}

int hud_width(int face, char* text){
  int w = 0, back = overlap(face);
  for (; *text; ++text) if (*text >= 32 && *text < 127) w += icon_width(face + *text - 32) - back;
  return w;
}

void ui_middle(struct Frame* f, int face, int x, int y, char* text, int colour, int fade){
  hud_text(f, face, x - hud_width(face, text) / 2, y, text, colour, fade);
}

void ui_right(struct Frame* f, int face, int x, int y, char* text, int colour, int fade){
  hud_text(f, face, x - hud_width(face, text), y, text, colour, fade);
}

void ui_number(struct Frame* f, int face, int x, int y, int n, int colour, int fade){
  char text[16];
  number_text(text, n);
  ui_right(f, face, x, y, text, colour, fade);
}

/* How many letters of a text go into a line, up to a blank if there is one. */
static int fits(int wide, char* text, int keep){
  int n = 0, at = 0, w = 0;
  while (text[n] && !(keep && text[n] == '\n')){
    int c = text[n] == '\n' ? 32 : text[n];
    if (c == 32) at = n;
    w += icon_width(ICON_SMALL + c - 32) - 1;
    if (w > wide + 1) return at ? at : n;
    ++n;
  }
  return n;
}

int ui_lines(int wide, char* text, int keep){
  int lines = 0;
  while (*text){
    text += fits(wide, text, keep);
    while (*text == ' ') ++text;
    if (*text == '\n') ++text;
    ++lines;
  }
  return lines;
}

int ui_words(struct Frame* f, int x, int y, int wide, int high, char* text, int most, int keep, int colour, int fade){
  int lines = 0, shown = 0;
  while (*text){
    int n = fits(wide, text, keep), at = x;
    for (int i = 0; i < n; ++i){
      int c = text[i] == '\n' ? 32 : text[i];
      if (most && ++shown > most) return lines + 1;
      if (c < 32 || c > 126) continue;
      if (c > 32) hud_tinted(f, ICON_SMALL + c - 32, at, y, colour, fade);
      at += icon_width(ICON_SMALL + c - 32) - 1;
    }
    text += n;
    while (*text == ' ') ++text;
    if (*text == '\n') ++text;
    y += high;
    ++lines;
  }
  return lines;
}

void ui_pane(struct Frame* f, int x, int y, int w, int h, int what, int rim){
  if (w > 0 && h > 0) area(f, FLAT_GLASS, x, y, w, h, rim, 0)->what = (short)what;
}

/* First the line grows to both sides, then it opens up and down. */
int ui_unfold(struct Frame* f, int x, int y, int w, int h, int what, int rim, int beats){
  if (beats >= UNFOLD_BEATS){
    ui_pane(f, x, y, w, h, what, rim);
    return 1;
  }
  if (beats < 2) hud_box(f, x + w / 2 - w * (beats + 1) / 6, y + h / 2 - 1, w * (beats + 1) / 3, 2, UI_CYAN, 0);
  else {
    int open = h * (beats - 1) / (UNFOLD_BEATS - 1);
    ui_pane(f, x, y + (h - open) / 2, w, open, what & 15 ? what & ~(31 << 4) | GLASS_CUT(2) : what, rim ? UI_CYAN : 0);
  }
  return 0;
}

void ui_gauge(struct Frame* f, int x, int y, int w, int h, int value, int before, int ink, int pitch){
  int full = w * fx_clamp(value, 0, 256) >> 8;
  if (value > 0 && !full) full = 1;
  struct Flat* t = area(f, FLAT_GAUGE, x, y, w | GAUGE_PITCH(pitch), h, ink, w * fx_clamp(before, 0, 256) >> 8);
  t->what = (short)full;
}

char* number_text(char* to, int n){
  char digits[12];
  int k = 0;
  if (n < 0){
    *to++ = '-';
    n = -n;
  }
  do {
    digits[k++] = (char)('0' + n % 10);
    n /= 10;
  } while (n);
  while (k) *to++ = digits[--k];
  *to = 0;
  return to;
}

/* Two digits, with their nought. */
static char* pair_text(char* to, int n){
  *to++ = (char)('0' + n / 10 % 10);
  *to++ = (char)('0' + n % 10);
  *to = 0;
  return to;
}

/* Minutes, seconds, hundredths; returns the end like number_text. */
char* time_text(char* to, int beats){
  to = number_text(to, beats / 3600);
  *to++ = ':';
  to = pair_text(to, beats / 60 % 60);
  *to++ = '.';
  return pair_text(to, beats % 60 * 5 / 3);
}

char* words_text(char* to, char* words){
  while (*words) *to++ = *words++;
  *to = 0;
  return to;
}

int ui_ease(int beats, int whole){
  int left = 256 - fx_clamp(beats, 0, whole) * 256 / whole;
  return 256 - (left * left >> 8);
}

int ui_roll(int shown, int truth){
  int d = truth - shown;
  return shown + (d > 0 ? (d + 6) / 7 : -((6 - d) / 7));
}
