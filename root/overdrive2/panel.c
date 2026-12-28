/* The kit of the Grand Prix's instruments and pages (panel.h). */
#include "panel.h"
#include "figure_format.h"

/* By how much the next letter of a leaning face reaches over the box of the last one. */
static int reaches(int face){ return face == ICON_NOTE ? 1 : face == ICON_SPORT ? 2 : face == ICON_SPEED ? 5 : 0; }

int ink_text(struct Frame* f, int face, int x, int y, char* text, int colour, int fade){
  int back = reaches(face);
  /* White is as the letters are drawn: that costs less than a tint. */
  if (colour == INK_WHITE) colour = 0;
  if (face == ICON_NOTE){
    x -= 1;
    y -= 1;
  }
  for (; *text; ++text){
    int c = *text;
    if (c < 32 || c > 126) continue;
    if (c > 32) hud_tinted(f, face + c - 32, x, y, colour, fade);
    x += icon_width(face + c - 32) - back;
  }
  return x + (face == ICON_NOTE);
}

/* Of the letters as they stand, reaching over one another. */
int ink_width(int face, char* text){
  int w = 0, back = reaches(face);
  for (; *text; ++text) if (*text >= 32 && *text < 127) w += icon_width(face + *text - 32) - back;
  return w;
}

/* The words end at x. */
void ink_right(struct Frame* f, int face, int x, int y, char* text, int colour){ ink_text(f, face, x - ink_width(face, text), y, text, colour, 0); }

/* The words stand round x. */
void ink_middle(struct Frame* f, int face, int x, int y, char* text, int colour){ ink_text(f, face, x - ink_width(face, text) / 2, y, text, colour, 0); }

void ink_number(struct Frame* f, int face, int x, int y, int n, int colour){
  char text[16];
  number_text(text, n);
  ink_right(f, face, x, y, text, colour);
}

/* A flat with all its fields; more than the frame has room for are dropped. */
static void flat_add(struct Frame* f, int kind, int what, int x, int y, int w, int h, int colour, int fade){
  if (f->flats >= FLATS_MAX) return;
  struct Flat* t = &f->flat[f->flats++];
  t->kind = (short)kind;
  t->what = (short)what;
  t->x = (short)x;
  t->y = (short)y;
  t->w = (short)w;
  t->h = (short)h;
  t->colour = (short)colour;
  t->fade = (short)fade;
}

void pane_draw(struct Frame* f, int x, int y, int w, int h, int glass, int line, int lean){
  if (w > 0 && h > 0) flat_add(f, FLAT_GLASS, glass, x, y, w, h, line, lean);
}

/* First the line grows to both sides, then the pane opens up and down from it. */
int pane_opens(struct Frame* f, int x, int y, int w, int h, int glass, int line, int lean, int since){
  if (since >= OPENS){
    pane_draw(f, x, y, w, h, glass, line, lean);
    return 1;
  }
  if (since < 2) hud_box(f, x + w / 2 - w * (since + 1) / 6, y + h / 2 - 1, w * (since + 1) / 3, 2, line ? line : INK_AMBER, 0);
  else {
    int open = h * (since - 1) / (OPENS - 1);
    pane_draw(f, x, y + (h - open) / 2, w, open, glass, line ? line : INK_AMBER, lean);
  }
  return 0;
}

void gauge_draw(struct Frame* f, int x, int y, int w, int h, int value, int before, int colour, int notch){
  int full = w * fx_clamp(value, 0, 256) >> 8;
  if (value > 0 && !full) full = 1;
  flat_add(f, FLAT_GAUGE, full, x, y, w | GAUGE_NOTCH(notch), h, colour, w * fx_clamp(before, 0, 256) >> 8);
}

/* Two figures, with their nought. */
static char* pair(char* to, int n){
  *to++ = (char)('0' + n / 10 % 10);
  *to++ = (char)('0' + n % 10);
  *to = 0;
  return to;
}

char* time_text(char* to, int beats){
  to = number_text(to, beats / 3600);
  *to++ = ':';
  to = pair(to, beats / 60 % 60);
  *to++ = '.';
  return pair(to, beats % 60 * 5 / 3);
}

/* Tenths of a second, always with its sign. */
char* gap_text(char* to, int beats){
  *to++ = beats < 0 ? '-' : '+';
  beats = fx_abs(beats);
  to = number_text(to, beats / 60);
  *to++ = '.';
  *to++ = (char)('0' + beats % 60 / 6);
  *to = 0;
  return to;
}

char* words_text(char* to, char* words){
  while (*words) *to++ = *words++;
  *to = 0;
  return to;
}

int ease_in(int beats, int whole){
  int left = 256 - fx_clamp(beats, 0, whole) * 256 / whole;
  return 256 - (left * left >> 8);
}

/* Each strip falls at its own pace, sways, and turns: a bar, a square, a line. */
void confetti_draw(struct Frame* f, int beats, int many){
  static short ink[6] = {0x4AF, 0x5F6, 0xF95, 0x46F, 0xD5F, 0x5DF};
  for (int i = 0; i < many; ++i){
    int fall = (beats * (30 + i * 7 % 23) >> 4) + i * 53 % 260 - 260;
    int y = fall < 0 ? fall : fall % 250;
    int x = (i * 97 + (fx_sin(beats * 300 + i * 9000) >> 10) + VIEW_W) % VIEW_W;
    int turn = (beats + i * 5) >> 3 & 3;
    if (y >= 0 && y < VIEW_H - 4) hud_box(f, x, y, turn & 1 ? 2 : 4, turn & 1 ? 4 : turn ? 1 : 3, ink[i % 6], 0);
  }
}

int row_light(struct Frame* f, int list, int x, int y, int w, int h, int glass, int line){
  static int was, at, seen;
  if (list != was || g_beats - seen > 12 || g_beats < seen) at = y * 16;
  was = list;
  for (int n = fx_min(g_beats - seen, 12); n > 0; --n) at += (y * 16 - at) / 3 + (y * 16 > at) - (y * 16 < at);
  if (fx_abs(at - y * 16) < 8) at = y * 16;
  seen = g_beats;
  pane_draw(f, x, at >> 4, w, h, glass, line, 1);
  return at >> 4;
}

void ink_name(struct Frame* f, int x, int y, int wide, char* text, int colour){
  int closer = ink_width(ICON_SPORT, text) > wide;
  if (colour == INK_WHITE) colour = 0;
  for (; *text; ++text){
    int c = *text;
    if (c < 32 || c > 126) continue;
    if (c > 32) hud_tinted(f, ICON_SPORT + c - 32, x, y, colour, 0);
    x += icon_width(ICON_SPORT + c - 32) - 2 - (closer ? 1 : 0);
  }
}

int ink_lines(struct Frame* f, int x, int y, int wide, char* text, int colour){
  char line[64];
  int lines = 0;
  while (*text && lines < 3){
    int n = 0, at = 0;
    while (text[n] && n < 63){
      if (text[n] == ' ') at = n;
      line[n] = text[n];
      line[++n] = 0;
      if (ink_width(ICON_NOTE, line) > wide) break;
    }
    if (text[n] && at) n = at;
    line[n] = 0;
    ink_text(f, ICON_NOTE, x, y + lines * 11, line, colour, 0);
    text += n;
    while (*text == ' ') ++text;
    ++lines;
  }
  return lines;
}

/* It stands upright in the world, whatever way the eye looks. */
struct FigureDraw* before_eye(struct Frame* f, int fig, int u, int v, int d, int reach, int yaw){
  struct Camera* c = &f->scene.cam;
  struct FigHeader* h = figure_file(fig);
  if (!h || f->figures >= DRAWN_FIGURES) return NULL;
  struct FigureDraw* t = &f->figure[f->figures++];
  int* eye = &c->x;
  int* at = &t->x;
  t->fig = (short)fig;
  t->pose = t->pose2 = t->mix = 0;
  for (int k = 0; k < 3; ++k) at[k] = eye[k] + BYDIR(CM(u), c->right[k]) + BYDIR(CM(v), c->up[k]) + BYDIR(CM(d), c->ahead[k]);
  int cs = fx_cos(yaw), sn = fx_sin(yaw);
  t->ahead[0] = (short)cs;
  t->ahead[1] = (short)sn;
  t->ahead[2] = 0;
  t->right[0] = (short)sn;
  t->right[1] = (short)-cs;
  t->right[2] = 0;
  t->up[0] = t->up[1] = 0;
  t->up[2] = DIR_ONE;
  t->scale = (short)fx_clamp(reach * 256 * 256 / 100 / fx_max(h->reach, 1), 4, 4000);
  t->light.r = t->light.g = t->light.b = 250;
  t->paint = -1;
  t->look = LOOK_NEAR;
  t->much = 0;
  t->tint = 0;
  t->shine = 230;
  t->lamps = 0xFFFFFFFF;
  t->parts = 0;
  return t;
}
