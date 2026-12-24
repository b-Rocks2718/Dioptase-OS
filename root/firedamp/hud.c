/* Text, bars and icons over the picture; see hud.h. */
#include "plat.h"
#include "num.h"
#include "scene.h"
#include "hud.h"

#define TILE_CLEAR 0
#define TILE_BAR 1                   /* 1..9: 0 to 8 columns filled */
#define TILE_BAR_LEFT 10
#define TILE_BAR_RIGHT 11
#define TILE_VEIL 12
#define TILE_NOTCH 16                /* 8: a stroke at each of the columns of a cell */
#define TILE_CURTAIN 32              /* 8: black in the upper 1 to 8 rows, and 8: in the lower */
#define TILE_DROP 48                 /* 4: a drop, two of them side by side and two below */
#define TILE_FONT 64                 /* two for each letter */
#define TILE_PIXELS 64
#define PIXEL_CLEAR 0xF000
#define PIXEL_BLACK 0
#define LAST_ROW 58                  /* of cells that the picture reaches down to */
#define PIXEL_INK FONT_INK

/* A cell: colour << 8 | tile. What it should be, and what the hardware has. */
static unsigned short* want;
static unsigned short* have;
static unsigned char changed[HUD_ROWS];    /* by row: it may differ from what the hardware has */
static unsigned char filled[HUD_ROWS];     /* by row: something has been written since hud_wipe */

static struct Ui* pictures;
static struct Icon* icon_want[HUD_ICONS];
static struct Icon* icon_have[HUD_ICONS];
static short icon_x[HUD_ICONS];
static short icon_y[HUD_ICONS];
static short there_x[HUD_ICONS];
static short there_y[HUD_ICONS];

/* A key of the keyboard as an icon. Its pixels are painted when it is wanted for the first time, and stay until its place
 * among the four is needed for another. */
#define CAPS 6                       /* as many as there can be in a picture, each half of a wide one counted */
#define CAP_LETTERS 6
struct Cap {
  struct Icon icon;                  /* the pixels follow it: see hud_flush */
  unsigned short pixels[1024];       /* ICON_W * ICON_W */
  char name[CAP_LETTERS];            /* what is written on it */
  int part;                          /* CAP_LEFT and CAP_DOWN */
  int used;                          /* the last picture it was in, counted by hud_wipe; 0: it is still free */
};
#define CAP_RIGHT 1                  /* it is the right half of a wide one */
#define CAP_DOWN 2                   /* somebody is pressing it */
static struct Cap caps[CAPS];
static int wipes;

/* Make a pattern from 8 rows of 8 characters: . clear, # the cell's colour,
 * o dark, + light, = black. */
static void pattern(int tile, char* s){
  for (int i = 0; i < TILE_PIXELS; i++){
    int c = s[i];
    plat_tiles[tile * TILE_PIXELS + i] = c == '#' ? PIXEL_INK : c == 'o' ? 0x0111 : c == '+' ? 0x0FFF : c == '-' ? 0x0333 : c == '=' ? PIXEL_BLACK : PIXEL_CLEAR;
  }
}

/* A drop of light, for maps. */
#define DROP_W 16                    /* screen pixels, both ways */
static char* drop[16] = {
  ".......oo.......",
  "......oooo......",
  "......o##o......",
  ".....o####o.....",
  ".....o####o.....",
  "....o######o....",
  "...o########o...",
  "...o##+#####o...",
  "..o##++######o..",
  "..o##+#######o..",
  "..o##+#######o..",
  "..o##+#######o..",
  "..o##########o..",
  "...o########o...",
  "....oo####oo....",
  "......oooo......"
};

/* Draw the tiles that are not letters: bars filled by 0 to 8 pixels, their ends, the veil, the notches, the curtain and
 * the drop. */
static void make_patterns(void){
  char s[TILE_PIXELS];
  for (int i = 0; i < 64; i++) s[i] = '.';
  pattern(TILE_CLEAR, s);
  for (int k = 0; k <= 8; k++){
    for (int i = 0; i < 64; i++){
      int x = i & 7;
      int y = i >> 3;
      s[i] = y == 0 || y == 7 ? 'o' : x < k ? (x == k - 1 && k < 8 ? '+' : '#') : y == 1 || y == 6 ? 'o' : '-';
    }
    pattern(TILE_BAR + k, s);
  }
  for (int i = 0; i < 64; i++) s[i] = (i & 7) == 7 && i > 7 && i < 56 ? 'o' : '.';
  pattern(TILE_BAR_LEFT, s);
  for (int i = 0; i < 64; i++) s[i] = (i & 7) == 0 && i > 7 && i < 56 ? 'o' : '.';
  pattern(TILE_BAR_RIGHT, s);
  for (int i = 0; i < 64; i++) s[i] = ((i ^ i >> 3) & 1) ? 'o' : '.';
  pattern(TILE_VEIL, s);
  for (int k = 0; k < 8; k++){
    /* Two pixels wide and four high, with a dark seam. */
    for (int i = 0; i < 64; i++){
      int x = (i & 7) - k;
      int y = i >> 3;
      s[i] = y > 4 || x < -1 || x > 2 ? '.' : y == 4 || x == -1 || x == 2 ? 'o' : '#';
    }
    pattern(TILE_NOTCH + k, s);
    for (int i = 0; i < 64; i++) s[i] = i >> 3 <= k ? '=' : '.';
    pattern(TILE_CURTAIN + k, s);
    for (int i = 0; i < 64; i++) s[i] = 7 - (i >> 3) <= k ? '=' : '.';
    pattern(TILE_CURTAIN + 8 + k, s);
  }
  for (int k = 0; k < 4; k++){
    for (int i = 0; i < 64; i++) s[i] = drop[(k >> 1) * 8 + (i >> 3)][(k & 1) * 8 + (i & 7)];
    pattern(TILE_DROP + k, s);
  }
}

int hud_init(void){
  want = (unsigned short*)plat_shared_pages(HUD_COLS * HUD_ROWS * 2);
  have = (unsigned short*)plat_shared_pages(HUD_COLS * HUD_ROWS * 2);
  return want && have ? 0 : -1;
}

void hud_open(struct Ui* ui){
  pictures = ui;
  plat_screen_open();
  make_patterns();
  if (ui && ui->font){
    unsigned short* f = (unsigned short*)((char*)ui + ui->font);
    for (int i = 0; i < FONT_LETTERS * 2 * TILE_PIXELS; i++) plat_tiles[TILE_FONT * TILE_PIXELS + i] = f[i];
  }
  for (int i = 0; i < HUD_COLS * HUD_ROWS; i++){
    want[i] = TILE_CLEAR;
    have[i] = TILE_CLEAR;
    plat_cells[i] = TILE_CLEAR;
  }
  for (int i = 0; i < HUD_ICONS; i++){
    icon_want[i] = NULL;
    icon_have[i] = NULL;
    there_x[i] = PLAT_AWAY;
    there_y[i] = PLAT_AWAY;
  }
}

void hud_close(void){
  plat_screen_close();
}

/* Write a cell. */
static void put(int col, int row, int cell){
  if ((unsigned)col >= HUD_COLS || (unsigned)row >= HUD_ROWS) return;
  want[row * HUD_COLS + col] = cell;
  changed[row] = 1;
  filled[row] = 1;
}

void hud_wipe(void){
  for (int j = 0; j < HUD_ROWS; j++){
    if (!filled[j]) continue;
    filled[j] = 0;
    changed[j] = 1;
    int* w = (int*)(want + j * HUD_COLS);                   /* two cells at a time */
    for (int i = 0; i < HUD_COLS / 2; i++) w[i] = TILE_CLEAR;
  }
  for (int i = 0; i < HUD_ICONS; i++) icon_want[i] = NULL;
  wipes++;
}

int hud_length(char* s){
  int n = 0;
  while (s[n]) n++;
  return n;
}

/* One letter. */
static void letter(int col, int row, int ink, int c){
  if (c == '~') return;
  if (c <= ' ' || c > '~'){
    put(col, row, TILE_CLEAR);
    put(col, row + 1, TILE_CLEAR);
    return;
  }
  int tile = TILE_FONT + (c - FONT_FIRST) * 2;
  put(col, row, ink << 8 | tile);
  put(col, row + 1, ink << 8 | (tile + 1));
}

void hud_text(int col, int row, int ink, char* s){
  while (*s) letter(col++, row, ink, *s++);
}

void hud_text_center(int row, int ink, char* s){
  hud_text((HUD_COLS - hud_length(s)) / 2, row, ink, s);
}

/* A line of text that ends before a column. */
void hud_text_right(int col, int row, int ink, char* s){
  hud_text(col - hud_length(s), row, ink, s);
}

/* How many characters of a text go on a line of so many columns: as many words
 * as fit; \n ends a line. */
static int fitting(char* s, int cols){
  int fits = 0;
  int n = 0;
  while (s[n] && s[n] != '\n' && n < cols){
    n++;
    if (!s[n] || s[n] == ' ' || s[n] == '\n') fits = n;
  }
  return fits ? fits : n;
}

/* The beginning of the next line. */
static char* after(char* s, int fits){
  s += fits;
  while (*s == ' ') s++;
  return *s == '\n' ? s + 1 : s;
}

int hud_wrap(int col, int row, int cols, int ink, char* s, int draw, int shown){
  int lines = 0;
  while (*s){
    int fits = fitting(s, cols);
    if (draw) for (int i = 0; i < fits && i < shown; i++) letter(col + i, row + lines * 2, ink, s[i]);
    shown -= fits + 1;
    s = after(s, fits);
    lines++;
  }
  return lines;
}

/* Where a text of two lines is best parted: the end of the sentence nearest to its
 * middle, if both parts fit on lines of so many columns; else 0. */
static int parting(char* s, int cols){
  int n = hud_length(s);
  int nearest = n / 2;
  int at = 0;
  for (int i = 1; i < n; i++){
    if (s[i] != ' ' || (s[i - 1] != '.' && s[i - 1] != '?' && s[i - 1] != '!')) continue;
    int off = num_abs(2 * i - n);
    if (off >= nearest || i > cols || n - i - 1 > cols) continue;
    nearest = off;
    at = i;
  }
  return at;
}

int hud_caption(int foot, int cols, int ink, char* s, int shown){
  int lines = hud_wrap(0, 0, cols, 0, s, 0, 0);
  int part = lines == 2 ? parting(s, cols) : 0;
  /* The narrowest block that needs no more lines has them about equally long. */
  int narrow = part ? cols : 8;
  while (narrow < cols){
    int middle = (narrow + cols) / 2;
    if (hud_wrap(0, 0, middle, 0, s, 0, 0) > lines) narrow = middle + 1;
    else cols = middle;
  }
  int top = foot - lines * 2;
  for (int row = top; *s; row += 2){
    int fits = part && row == top ? part : fitting(s, cols);
    int col = (HUD_COLS - fits) / 2;
    if (shown > 0) scene_shade((col - 1) * 4, row * 4, (fits + 2) * 4, 8);
    for (int i = 0; i < fits && i < shown; i++) letter(col + i, row, ink, s[i]);
    shown -= fits + 1;
    s = after(s, fits);
  }
  return top - 1;
}

void hud_veil(int col, int row, int cols, int rows){
  for (int j = row; j < row + rows; j++) for (int i = col; i < col + cols; i++) put(i, j, TILE_VEIL);
}

void hud_curtain(int high){
  for (int j = 0; high > 0; j++, high -= 8){
    int tile = TILE_CURTAIN + num_min(high, 8) - 1;
    for (int i = 0; i < HUD_COLS; i++){
      put(i, j, tile);
      put(i, LAST_ROW - j, tile + 8);
    }
  }
}

void hud_notch(int col, int row, int x, int ink){
  put(col + (x >> 3), row, ink << 8 | (TILE_NOTCH + (x & 7)));
}

void hud_drop(int col, int row, int ink){
  for (int k = 0; k < 4; k++) put(col + (k & 1), row + (k >> 1), ink << 8 | (TILE_DROP + k));
}

void hud_bar(int col, int row, int long_, int full, int was, int ink){
  int cells = (long_ + 7) >> 3;
  put(col - 1, row, TILE_BAR_LEFT);
  for (int i = 0; i < cells; i++){
    /* A cell has one colour besides those of the frame: that in which `full` ends belongs to it. */
    int here = full - i * 8;
    put(col + i, row, here > 0 ? ink << 8 | (TILE_BAR + num_min(here, 8)) : INK_LOST << 8 | (TILE_BAR + num_clamp(was - i * 8, 0, 8)));
  }
  put(col + cells, row, TILE_BAR_RIGHT);
}

struct Icon* hud_find(char* name){
  return ui_icon(pictures, name);
}

void hud_icon(int place, struct Icon* icon, int x, int y){
  icon_want[place] = icon;
  icon_x[place] = x;
  icon_y[place] = y;
}

volatile unsigned short* hud_pixels(int place){
  return plat_sprites + place * ICON_W * ICON_W;
}

int hud_holds(int place, struct Icon* icon){ return icon_have[place] == icon; }

/* ---- Keys ---- */

#define SCREEN_INK(r, g, b) ((b) << 8 | (g) << 4 | (r))    /* of 0 to 15 each, as the sprites have it */
#define CAP_FACE SCREEN_INK(14, 13, 10)                    /* ivory, as on an old typewriter, */
#define CAP_SHINE SCREEN_INK(15, 15, 13)
#define CAP_EDGE SCREEN_INK(11, 9, 6)
#define CAP_SIDE SCREEN_INK(8, 6, 3)                       /* on a side of brass */
#define CAP_BLACK SCREEN_INK(1, 1, 1)
#define CAP_WORD SCREEN_INK(3, 2, 2)
#define CAP_TALL 22                                        /* screen pixels, without its side, */
#define CAP_DEEP 4                                         /* which is so high: it goes down by one less when it is pressed */
#define CAP_LEAST 22                                       /* how wide one with a single letter is */
#define CAP_TOP 3                                          /* rows that are free above it in its icon */
#define ARROW_TALL 6                                       /* half as high as the sign for an arrow key is long */
#define CAP_USED SCREEN_INK(14, 6, 1)                      /* the part of a mouse that it is about, */
#define CAP_CLICKED SCREEN_INK(15, 11, 3)                  /* and while a finger is on it */
#define MOUSE_TALL 28                                      /* screen pixels, */
#define MOUSE_BUTTONS_TALL 12                              /* of which the buttons are so many */
#define MOUSE_ROUND 10                                     /* the radius of its corners */

/* Is there ink at a place of what is written on a cap? The signs < > ^ v are the arrows; x, y from the upper left corner of a
 * letter of 8 x 16 pixels, or of the whole word. */
static int cap_ink(char* name, int x, int y){
  int c = name[0];
  if (!name[1] && (c == '<' || c == '>' || c == '^' || c == 'v')){
    /* A triangle around the middle, (4, 8). */
    int across = c == '<' || c == '>' ? y - 7 : x - 4;
    int along = c == '<' ? x : c == '>' ? 8 - x : c == '^' ? y - 3 : 11 - y;
    return along >= 0 && along <= ARROW_TALL + 1 && num_abs(across) <= along * 3 / 4;
  }
  if (x < 0 || y < 0 || y > 15 || x >= hud_length(name) * 8 || !pictures || !pictures->font) return 0;
  unsigned short* font = (unsigned short*)((char*)pictures + pictures->font);
  return font[(name[x >> 3] - FONT_FIRST) * 2 * TILE_PIXELS + y * 8 + (x & 7)] == PIXEL_INK;
}

/* Does it name a button or the wheel of the mouse? Its cap shows a mouse and no letters. */
static int is_mouse(char* name){ return !name[1] && (name[0] == '(' || name[0] == ')' || name[0] == '='); }

/* The colour of a mouse as it lies on the table, at (x, y) from its upper left corner. */
static int mouse_pixel(int marked, int down, int x, int y){
  int wide = CAP_LEAST;
  if (x < 0 || x >= wide || y < 0 || y >= MOUSE_TALL) return PIXEL_CLEAR;
  int out_x = num_max(MOUSE_ROUND - x, x - (wide - 1 - MOUSE_ROUND));
  int out_y = num_max(MOUSE_ROUND - y, y - (MOUSE_TALL - 1 - MOUSE_ROUND));
  int off = out_x > 0 && out_y > 0 ? out_x * out_x + out_y * out_y : 0;    /* from the middle of a corner's circle, squared */
  if (off > MOUSE_ROUND * MOUSE_ROUND + MOUSE_ROUND) return PIXEL_CLEAR;
  if (off > MOUSE_ROUND * MOUSE_ROUND - MOUSE_ROUND || x == 0 || y == 0 || x == wide - 1 || y == MOUSE_TALL - 1) return CAP_BLACK;
  int side = x - wide / 2;                                 /* from the line between the buttons: -1 and 0 are on it */
  int wheel = (side == -1 || side == 0) && y >= 4 && y < 9;
  int used = down ? CAP_CLICKED : CAP_USED;
  if (wheel || ((side == -2 || side == 1) && y >= 3 && y < 10)) return marked == '=' ? used : wheel ? CAP_EDGE : CAP_WORD;
  if (y == MOUSE_BUTTONS_TALL || (y < MOUSE_BUTTONS_TALL && (side == -1 || side == 0))) return CAP_WORD;
  if (y < MOUSE_BUTTONS_TALL && marked == (side < 0 ? '(' : ')')) return used;
  return y > MOUSE_TALL - 4 ? CAP_EDGE : CAP_FACE;
}

/* The colour of a cap at (x, y) from its upper left corner. */
static int cap_pixel(char* name, int wide, int down, int x, int y){
  if (is_mouse(name)) return mouse_pixel(name[0], down, x, y + 1);
  int tall = CAP_TALL + CAP_DEEP;
  int sinks = down ? CAP_DEEP - 1 : 0;
  if (x < 0 || x >= wide || y < sinks || y >= tall) return PIXEL_CLEAR;
  /* Its corners are round. */
  int in = num_min(x, wide - 1 - x);
  int under = num_min(y - sinks, tall - 1 - y);
  if (in + under < 2) return PIXEL_CLEAR;
  if (in == 0 || under == 0 || in + under == 2) return CAP_BLACK;
  y -= sinks;
  if (y >= CAP_TALL - 1) return y == CAP_TALL - 1 ? CAP_EDGE : CAP_SIDE;
  if (cap_ink(name, x - (wide - hud_length(name) * 8) / 2, y - (CAP_TALL - 16) / 2)) return CAP_WORD;
  return y == 1 ? CAP_SHINE : in == 1 || y == CAP_TALL - 2 ? CAP_EDGE : CAP_FACE;
}

/* Pixels that a cap takes up with what is written on it. */
static int cap_wide(char* name){ return name[1] ? hud_length(name) * 8 + 16 : CAP_LEAST; }

/* The icon of a cap, or of a half of it: one that is painted already, or else the one that has not been used for the longest
 * time, painted anew. */
static struct Icon* cap_icon(char* name, int part){
  struct Cap* c = caps;
  for (int i = 0; i < CAPS; i++){
    int same = caps[i].used && caps[i].part == part;
    for (int k = 0; same && k < CAP_LETTERS; k++){
      if (caps[i].name[k] != name[k]) same = 0;
      if (!name[k]) break;
    }
    if (same){
      caps[i].used = wipes;
      return &caps[i].icon;
    }
    if (caps[i].used < c->used) c = &caps[i];
  }
  int wide = cap_wide(name);
  int left = wide <= ICON_W ? (ICON_W - wide) / 2 : part & CAP_RIGHT ? wide / 2 - wide : ICON_W - wide / 2;
  for (int i = 0; i < ICON_W * ICON_W; i++) c->pixels[i] = cap_pixel(name, wide, part & CAP_DOWN, i % ICON_W - left, i / ICON_W - CAP_TOP);
  for (int k = 0; k < CAP_LETTERS; k++){
    c->name[k] = name[k];
    if (!name[k]) break;
  }
  c->part = part;
  c->used = wipes;
  c->icon.pixels = sizeof(struct Icon);                    /* they come right after it */
  /* Whoever has shown what was in it before gets the new pixels. */
  for (int p = 0; p < HUD_ICONS; p++) if (icon_have[p] == &c->icon) icon_have[p] = NULL;
  return &c->icon;
}

int hud_key(int place, char* name, int x, int y, int down){
  int wide = cap_wide(name) > ICON_W;
  int part = down ? CAP_DOWN : 0;
  hud_icon(place, cap_icon(name, part), x - (wide ? ICON_W : ICON_W / 2), y - ICON_W / 2);
  if (wide) hud_icon(place + 1, cap_icon(name, part | CAP_RIGHT), x, y - ICON_W / 2);
  return wide ? 2 : 1;
}

#define CAPS_APART 6                 /* screen pixels between two of them */
int hud_keys(int place, char* names, int x, int y, int down){
  char name[CAP_LETTERS];
  int all = -CAPS_APART;
  int from = place;
  for (int pass = 0; pass < 2; pass++){
    int left = x - all / 2;
    int which = 0;
    for (char* s = names; *s; which++){
      int n = 0;
      while (*s && *s != ' ' && n < CAP_LETTERS - 1) name[n++] = *s++;
      name[n] = 0;
      while (*s == ' ') s++;
      int wide = cap_wide(name);
      if (pass) place += hud_key(place, name, left + wide / 2, y, down >> which & 1);
      else all += wide + CAPS_APART;
      left += wide + CAPS_APART;
    }
  }
  return place - from;
}

void hud_flush(void){
  for (int j = 0; j < HUD_ROWS; j++){
    if (!changed[j]) continue;
    changed[j] = 0;
    for (int i = j * HUD_COLS; i < (j + 1) * HUD_COLS; i++){
      if (want[i] == have[i]) continue;
      have[i] = want[i];
      plat_cells[i] = want[i];
    }
  }
  for (int p = 0; p < HUD_ICONS; p++){
    struct Icon* icon = icon_want[p];
    int x = icon ? icon_x[p] : PLAT_AWAY;
    int y = icon ? icon_y[p] : PLAT_AWAY;
    if (icon && icon != icon_have[p]){
      unsigned short* in = (unsigned short*)((char*)icon + icon->pixels);
      volatile unsigned short* out = hud_pixels(p);
      for (int i = 0; i < ICON_W * ICON_W; i++) out[i] = in[i];
      icon_have[p] = icon;
    }
    if (x != there_x[p] || y != there_y[p]){
      there_x[p] = x;
      there_y[p] = y;
      plat_sprite(p, x, y);
    }
  }
}
