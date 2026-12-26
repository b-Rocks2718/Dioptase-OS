/* Text, marks, the iris, the cross and the title; see hud.h. Main process only. */
#include "../crt/sys.h"
#include "../crt/print.h"
#include "fx.h"
#include "plat.h"
#include "hud.h"

#define PIXEL_CLEAR 0xF000           /* the layers below show */
#define PIXEL_INK 0xC000             /* takes the colour of the cell */
#define PIXEL_SHADOW 0
#define TILE_PIXELS 64
#define SPRITE_SIDE 32
#define SPRITE_PIXELS 1024
#define SPRITES 16
#define OFF_SCREEN 700
#define TERMINAL_TIME 90             /* jiffies */

/* Letters are two tiles: the upper half of character c is tile c, the lower
 * one is this many further on. */
#define LOWER_HALF 96

static volatile unsigned short* tiles;
static volatile unsigned short* cells;
static volatile unsigned short* sprites;
static int cross_shown;              /* state last drawn, as teal + 8 * amber + 64 * size */
static int logo_shown;
static int pointer_drawn;            /* the pointer's picture is in its sprite */
static int iris_shown;
static int heat_shown;

/* Text that waits for the picture it belongs to, oldest first; see hud_late. */
#define LATE_MAX 12
#define LATE_PICTURES 2
struct Late {
  int left;                          /* pictures still to be sent off before it */
  int row;
  int end;                           /* wipe rows up to here, or 0 for text */
  int col;
  int ink;
  char text[81];                     /* HUD_COLS and the end */
};
static struct Late late[LATE_MAX];
static int nlate;
static int is_late;

/* Order in which the pixels of an 8 x 8 block fill up. */
static unsigned char order[64] = {
  0, 32, 8, 40, 2, 34, 10, 42,
  48, 16, 56, 24, 50, 18, 58, 26,
  12, 44, 4, 36, 14, 46, 6, 38,
  60, 28, 52, 20, 62, 30, 54, 22,
  3, 35, 11, 43, 1, 33, 9, 41,
  51, 19, 59, 27, 49, 17, 57, 25,
  15, 47, 7, 39, 13, 45, 5, 37,
  63, 31, 55, 23, 61, 29, 53, 21
};

/* A cell holds its tile in the low byte and its colour in the high one. */
static void cell(int at, int tile, int ink){
  cells[at] = tile | (ink << 8);
}

/* Whether pixel (x, y) of a letter is ink; y counts down from the top. */
static int inked(int c, int x, int y){
  if (x < 0 || y < 0 || x > 7 || y > 15) return 0;
  return (font_rows[(c - 32) * 16 + y] >> (7 - x)) & 1;
}

/* Make the tiles of all letters: an upper and a lower half each, with a shadow
 * to the right and below, so that they can be read on any picture. */
static void make_letters(void){
  for (int c = 33; c < 127; c++){
    for (int y = 0; y < 16; y++){
      volatile unsigned short* p = tiles + (y < 8 ? c : c + LOWER_HALF) * TILE_PIXELS + (y & 7) * 8;
      for (int x = 0; x < 8; x++){
        int v = PIXEL_CLEAR;
        if (inked(c, x, y)) v = PIXEL_INK;
        else if (inked(c, x - 1, y - 1) || inked(c, x, y - 1) || inked(c, x - 1, y)) v = PIXEL_SHADOW;
        *p++ = v;
      }
    }
  }
}

/* The small stone: how many pixels each row of it is indented, and whether a
 * pixel is on its outline. */
static int gem_row[8] = {2, 1, 1, 1, 1, 1, 1, 2};

/* Make the tiles that are not letters: clear, solid, eight densities of dots
 * and the four corners of a frame. */
static void make_shapes(void){
  for (int i = 0; i < TILE_PIXELS; i++){
    int x = i & 7;
    int y = i >> 3;
    tiles[TILE_CLEAR * TILE_PIXELS + i] = PIXEL_CLEAR;
    tiles[TILE_SOLID * TILE_PIXELS + i] = PIXEL_INK;
    for (int k = 0; k < 8; k++) tiles[(TILE_DITHER + k) * TILE_PIXELS + i] = order[i] < (k + 1) * 8 ? PIXEL_INK : PIXEL_CLEAR;
    for (int k = 0; k < 4; k++){
      int a = (k & 1) ? 7 - x : x;
      int b = (k & 2) ? 7 - y : y;
      tiles[(TILE_CUT + k) * TILE_PIXELS + i] = a <= b ? PIXEL_INK : PIXEL_CLEAR;
    }
    int in = gem_row[y];
    int inside = x >= in + 1 && x <= 6 - in + 1;
    int edge = y == 0 || y == 7 || x == in + 1 || x == 7 - in;
    tiles[TILE_GEM * TILE_PIXELS + i] = inside && edge ? PIXEL_INK : PIXEL_CLEAR;
    tiles[(TILE_GEM + 1) * TILE_PIXELS + i] = inside ? PIXEL_INK : PIXEL_CLEAR;
  }
}

/* A step-cut stone seen from above: its facets follow the outline inwards, each
 * lit according to the side it leans to. */
static void make_stone(void){
  static int side[8] = {10, 5, 14, 3, 12, 8, 7, 4};      /* left, right, top, bottom, the corners */
  int w = STONE_COLS * 8;
  int h = STONE_ROWS * 8;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++){
    int d[8];
    d[0] = x * 10 + 5;                                   /* tenths of a pixel */
    d[1] = (w - x) * 10 - 5;
    d[2] = y * 10 + 5;
    d[3] = (h - y) * 10 - 5;
    d[4] = (d[0] + d[2]) * 7 / 10 - 78;
    d[5] = (d[1] + d[2]) * 7 / 10 - 78;
    d[6] = (d[0] + d[3]) * 7 / 10 - 78;
    d[7] = (d[1] + d[3]) * 7 / 10 - 78;
    int near = 0;
    for (int k = 1; k < 8; k++) if (d[k] < d[near]) near = k;
    int v = PIXEL_CLEAR;
    if (d[near] >= 0){
      int step = d[near] / 48;                           /* rings of facets */
      int in = d[near] - step * 48;
      int lum = step < 3 ? side[near] + step - 1 : 8 + (((x * 3 + y * 2) >> 4) & 3) * 2;
      if (step < 3 && in < 10) lum += 4;
      lum = fx_clamp(lum, 1, 15);
      v = (lum / 5) | (lum << 4) | ((lum * 4 / 5) << 8);
      if (lum > 13) v |= 0x006;
    }
    tiles[(TILE_STONE + (y >> 3) * STONE_COLS + (x >> 3)) * TILE_PIXELS + (y & 7) * 8 + (x & 7)] = v;
  }
}

void hud_stone(int col, int row){
  for (int i = 0; i < STONE_COLS * STONE_ROWS; i++) cell((row + i / STONE_COLS) * HUD_COLS + col + i % STONE_COLS, TILE_STONE + i, 0);
}

/* Show a sprite with its corner at a place on the screen. The display counts
 * the coordinates of an enlarged sprite in its own large pixels. */
static void place_sprite(int n, int scale, int x, int y){
  set_sprite_scale(n, scale);
  set_sprite_coords(n, x >> scale, y >> scale);
}

/* Put sprites where nobody sees them. */
static void hide_sprites(int first, int count){
  for (int i = first; i < first + count && i < SPRITES; i++) set_sprite_coords(i, OFF_SCREEN, OFF_SCREEN);
}

void hud_open(void){
  /* Have the terminal clear its screen and stop its cursor from blinking, and
   * give it time to do so; it looks for output every few milliseconds. */
  puts("\x1b[2J\x1b[?25l");
  sleep(TERMINAL_TIME);
  set_tile_scale(0);
  set_hscroll(0);
  set_vscroll(0);
  set_pixel_scale(0);
  tiles = (volatile unsigned short*)get_tilemap();
  cells = (volatile unsigned short*)get_tile_fb();
  sprites = (volatile unsigned short*)get_spritemap();
  hide_sprites(0, SPRITES);
  /* Black first: what the terminal left on the screen uses the letters that
   * are about to be replaced. */
  make_shapes();
  for (int i = 0; i < HUD_COLS * (HUD_ROWS + 1); i++) cell(i, TILE_SOLID, INK_BLACK);
  make_letters();
  make_stone();
  cross_shown = -1;
  logo_shown = 0;
  pointer_drawn = 0;
  iris_shown = 0;
  heat_shown = 0;
}

void hud_close(void){
  hide_sprites(0, SPRITES);
  for (int i = 0; i < SPRITES; i++) set_sprite_scale(i, 0);
  load_text_tiles();
  clear_screen();
  puts("\x1b[2J\x1b[H\x1b[?25h");
  sleep(TERMINAL_TIME);
}

/* Clear rows of text at once, also while hud_late collects what is to be shown
 * later. */
static void wipe_rows(int row0, int row1){
  for (int i = row0 * HUD_COLS; i < row1 * HUD_COLS; i++) cell(i, TILE_CLEAR, 0);
}

/* Write letters two rows high at once; those that are not in the font are left
 * clear. */
static void put_text(int col, int row, int ink, char* s){
  int at = row * HUD_COLS + col;
  while (*s && col < HUD_COLS){
    int c = *s++;
    if (c > 32 && c < 127){
      cell(at, c, ink);
      cell(at + HUD_COLS, c + LOWER_HALF, ink);
    } else {
      cell(at, TILE_CLEAR, 0);
      cell(at + HUD_COLS, TILE_CLEAR, 0);
    }
    at++;
    col++;
  }
}

/* Write and wipe the first n that wait. */
static void catch_up(int n){
  for (int i = 0; i < n; i++){
    struct Late* l = &late[i];
    if (l->end) wipe_rows(l->row, l->end);
    else put_text(l->col, l->row, l->ink, l->text);
  }
  nlate -= n;
  for (int i = 0; i < nlate; i++) late[i] = late[i+n];
}

/* Room for one more to wait, or 0 if it is to be done at once. That goes after
 * all that came before it. */
static struct Late* wait(void){
  if (!is_late || nlate == LATE_MAX) catch_up(nlate);
  if (!is_late) return 0;
  struct Late* l = &late[nlate++];
  l->left = LATE_PICTURES;
  return l;
}

void hud_late(int on){ is_late = on; }

void hud_follow(void){
  int due = 0;
  for (int i = 0; i < nlate; i++) if (--late[i].left <= 0) due = i + 1;
  if (due) catch_up(due);
}

void hud_wipe(int row0, int row1){
  struct Late* l = wait();
  if (l){
    l->row = row0;
    l->end = row1;
  } else {
    wipe_rows(row0, row1);
  }
}

/* Write a text, or keep it for the next picture while hud_late is on. */
void hud_text(int col, int row, int ink, char* s){
  struct Late* l = wait();
  if (l){
    int n = 0;
    while (s[n] && n < HUD_COLS){
      l->text[n] = s[n];
      n++;
    }
    l->text[n] = 0;
    l->col = col;
    l->row = row;
    l->end = 0;
    l->ink = ink;
  } else {
    put_text(col, row, ink, s);
  }
}

void hud_center(int row, int ink, char* s){
  int n = 0;
  while (s[n]) n++;
  hud_text((HUD_COLS - n) >> 1, row, ink, s);
}

void hud_spaced(int row, int ink, char* s){
  char one[2];
  int n = 0;
  while (s[n]) n++;
  int col = HUD_COLS / 2 - n;
  one[1] = 0;
  for (int i = 0; i < n; i++){
    one[0] = s[i];
    hud_text(col + i * 2, row, ink, one);
  }
}

void hud_fill(int col, int row, int w, int h, int tile, int ink){
  for (int y = row; y < row + h; y++) for (int x = col; x < col + w; x++) cell(y * HUD_COLS + x, tile, ink);
}

char* hud_put(char* to, char* s){
  while (*s) *to++ = *s++;
  *to = 0;
  return to;
}

char* hud_put_int(char* to, int n, int digits){
  char back[12];
  int k = 0;
  if (n < 0){
    *to++ = '-';
    n = -n;
  }
  do {
    back[k++] = '0' + n % 10;
    n /= 10;
  } while (n && k < 11);
  while (k < digits && k < 11) back[k++] = '0';
  while (k) *to++ = back[--k];
  *to = 0;
  return to;
}

/* Half width in cells of an octagon of half height `size` at a height of dy
 * cells from its middle, or -1 outside. Its proportions are a cleft's, laid on
 * its side. */
static int octagon(int size, int dy){
  if (dy < 0) dy = -dy;
  int high = size;
  int wide = size + (size >> 2);
  int cut = size * 2 / 5;
  if (dy > high) return -1;
  int over = dy - (high - cut);
  return over > 0 ? wide - over : wide;
}

void hud_iris(int size, int ink){
  int opening = size > iris_shown;
  iris_shown = size;
  for (int row = 0; row < HUD_ROWS; row++){
    int dy = row - HUD_ROWS / 2;
    int in = octagon(size, dy);
    int out = octagon(size + 1, dy);
    int at = row * HUD_COLS;
    for (int col = 0; col < HUD_COLS / 2; col++){
      int d = HUD_COLS / 2 - 1 - col;            /* cells from the middle */
      int left = at + col;
      int right = at + HUD_COLS - 1 - col;
      if (size > 0 && d <= in){
        /* Opening, only the cells that were covered need clearing. */
        int c = cells[left] & 255;
        if (opening && c != TILE_SOLID) continue;
        cell(left, TILE_CLEAR, 0);
        cell(right, TILE_CLEAR, 0);
      } else if (size > 0 && d <= out){
        cell(left, TILE_SOLID, ink);
        cell(right, TILE_SOLID, ink);
      } else {
        cell(left, TILE_SOLID, INK_BLACK);
        cell(right, TILE_SOLID, INK_BLACK);
      }
    }
  }
}

void hud_heat(int level){
  if (level == heat_shown) return;
  heat_shown = level;
  int outer = level ? TILE_DITHER + fx_min(level, 8) - 1 : TILE_CLEAR;
  int inner = level > 2 ? TILE_DITHER + fx_min(level, 8) / 3 - 1 : TILE_CLEAR;
  for (int row = 0; row < HUD_ROWS; row++){
    int at = row * HUD_COLS;
    cell(at, outer, INK_RED);
    cell(at + 1, inner, INK_RED);
    cell(at + HUD_COLS - 2, inner, INK_RED);
    cell(at + HUD_COLS - 1, outer, INK_RED);
  }
}

/* The left half of the cross, 16 columns: how far its line is from the middle in
 * row y, counted from the middle upwards and downwards, or 0 for no line. It is
 * a cleft on its side, for ends of each class one of its own size. */
static int cross_line(int size, int y){
  static int wide[4] = {6, 9, 12, 14};
  int most = wide[size + 1];
  int d = y < 16 ? 15 - y : y - 16;  /* rows from the middle, 0.. */
  int high = most;
  int cut = most / 2;
  if (d >= high) return 0;
  return d > high - cut ? most - (d - (high - cut)) : most;
}

void hud_cross(int teal, int amber, int size){
  int state = teal + 8 * amber + 64 * (size + 1);
  if (state == cross_shown) return;
  cross_shown = state;
  if (!teal && !amber){
    hide_sprites(0, 1);
    return;
  }
  for (int y = 0; y < SPRITE_SIDE; y++) for (int x = 0; x < SPRITE_SIDE; x++){
    int right = x >= 16;
    int d = right ? x - 15 : 16 - x;             /* 1.. from the middle outwards */
    int half = right ? amber : teal;
    int color = right ? 0x3AF : 0xCF3;
    int line = cross_line(size, y);
    int v = PIXEL_CLEAR;
    if (line && (half & 3) && (half & 3) != 3){
      int thick = (half & 3) == 2 ? 2 : 1;
      if ((half & 3) == 1) color = (color >> 1) & 0x777;
      if (d >= line && d < line + thick) v = color;
      else if (d == line + thick || (d == line - 1 && line > 5)) v = PIXEL_SHADOW;
      /* While that end is open its middle is marked. */
      if ((half & 4) && y >= 14 && y < 18 && d >= line - 3 && d < line) v = color;
    }
    if (d == 1 && y >= 15 && y <= 16) v = 0xFFF;
    sprites[y * SPRITE_SIDE + x] = v;
  }
  place_sprite(0, 0, 304, 220);
}

/* What is at a place of an arrow that points up and to the left, with its tip at
 * the origin: 0 nothing, 1 its left half, 2 its right one. */
static int arrow(int x, int y){
  if (x < 0 || x > y) return 0;
  if (x * 12 < y * 5) return x + y <= 16;
  return y <= 11 ? 2 : 0;
}

#define POINTER 3                    /* its sprite */

void hud_pointer(int on, int x, int y){
  if (logo_shown) return;
  if (!on){
    hide_sprites(POINTER, 1);
    return;
  }
  if (!pointer_drawn){
    volatile unsigned short* to = sprites + POINTER * SPRITE_PIXELS;
    for (int v = -1; v < SPRITE_SIDE - 1; v++) for (int u = -1; u < SPRITE_SIDE - 1; u++){
      int half = arrow(u, v);
      int color = half == 1 ? 0xCF3 : 0x3AF;
      if (!half){
        color = PIXEL_CLEAR;
        for (int k = 0; k < 9; k++) if (arrow(u + k % 3 - 1, v + k / 3 - 1)) color = PIXEL_SHADOW;
      }
      *to++ = color;
    }
    pointer_drawn = 1;
  }
  place_sprite(POINTER, 0, x - 1, y - 1);
}

void hud_hide(int first, int count){
  hide_sprites(first, count);
  if (count == SPRITES) logo_shown = 0;
}

/* The title is a picture of 256 x 64, cut into 16 sprites that are shown at
 * twice their size; ten digits of 32 x 32 follow it in the file. */
#define LOGO_WIDTH 256
#define LOGO_PIXELS 16384
#define LOGO_BYTES 53248
static unsigned short* logo;

void hud_logo_load(void){
  int n = 0;
  logo = (unsigned short*)plat_map_file("/cleave2/data/logo.dat", &n);
  if (n != LOGO_BYTES) logo = 0;
}

/* Copy 32 x 32 pixels, `pitch` apart from row to row, to a sprite. */
static void draw_sprite(int n, unsigned short* from, int pitch){
  volatile unsigned short* to = sprites + n * SPRITE_PIXELS;
  for (int y = 0; y < SPRITE_SIDE; y++){
    for (int x = 0; x < SPRITE_SIDE; x++) *to++ = from[x];
    from += pitch;
  }
  if (n == 0) cross_shown = -1;
  if (n == POINTER) pointer_drawn = 0;
}

void hud_number(int first, int x, int y, int n){
  if (!logo) return;
  draw_sprite(first, logo + LOGO_PIXELS + n / 10 * SPRITE_PIXELS, SPRITE_SIDE);
  draw_sprite(first + 1, logo + LOGO_PIXELS + n % 10 * SPRITE_PIXELS, SPRITE_SIDE);
  place_sprite(first, 1, x, y);
  place_sprite(first + 1, 1, x + 64, y);
}

/* Fill sprite i with its piece of the logo, of which there are eight in a row. */
static void draw_part(int i){
  draw_sprite(i, logo + (i >> 3) * SPRITE_SIDE * LOGO_WIDTH + (i & 7) * SPRITE_SIDE, LOGO_WIDTH);
}

void hud_logo_draw(void){
  if (!logo) return;
  for (int i = 0; i < SPRITES; i++) draw_part(i);
}

void hud_logo(int phase, int y){
  if (!logo) return;
  if (pointer_drawn) draw_part(POINTER);
  logo_shown = 1;
  /* The upper half comes from the right, the lower one from the left. */
  int off = fx_mul16(ONE_M - phase, ONE_M - phase) >> 6;
  for (int i = 0; i < SPRITES; i++){
    int x = 64 + (i & 7) * 64 + ((i < 8) ? off : -off);
    place_sprite(i, 1, fx_clamp(x, -64, 640), y + (i >> 3) * 64);
  }
}
