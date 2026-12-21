#include "geode.h"
#include "ui.h"
#include "plat.h"

/*
 * Display lists (ui.h): building them, and drawing them over a picture of
 * the view or on the framebuffer. Drawing clips to the surface and to the
 * band of rows asked for, because the two processes that put a frame on the
 * screen each draw the interface over their own half of the rows.
 */

#define OP_DIM 1                    /* arg: UI_DIM_* */
#define OP_FILL 2
#define OP_TEXT 3                   /* arg: font | (scale - 1) << 2 | style << 4 */
#define OP_ICON 4                   /* arg: ICON_* */
#define OP_BLOCKS 5                 /* arg: block size */
#define OP_CUBE 6                   /* arg: block type */

#define FONT_MAIN 0
#define FONT_SMALL 1
#define STYLE_PLAIN 0
#define STYLE_SHADOW 1
#define STYLE_OUTLINE 2

/* The width of a code with no glyph, and of the gap after every glyph. */
#define BLANK_WIDTH 3
#define GLYPH_GAP 1

/* ---- Building ---- */

static struct UiList* list;

void ui_begin(struct UiList* into, unsigned anim){
  list = into;
  list->count = 0;
  list->text_used = 0;
  list->anim = anim;
}

/* Append a command. Returns NULL when the list is full. */
static struct UiCmd* add(int op, int x, int y, int w, int h, int color, int arg){
  if (list == NULL || list->count >= UI_CMDS) return NULL;
  struct UiCmd* c = &list->cmd[list->count];
  list->count += 1;
  c->x = (short)x;
  c->y = (short)y;
  c->w = (short)w;
  c->h = (short)h;
  c->color = (unsigned short)color;
  c->op = (unsigned char)op;
  c->arg = (unsigned char)arg;
  c->text = 0;
  c->spare = 0;
  return c;
}

/* Append a command that carries a string, copied into the list's pool. A
 * string that does not fit is dropped along with its command. */
static void add_text(int op, int x, int y, int color, int arg, char* text){
  int length = 0;
  while (text[length] != 0) length += 1;
  if (list == NULL || list->text_used + length + 1 > UI_TEXT_BYTES) return;
  struct UiCmd* c = add(op, x, y, 0, 0, color, arg);
  if (c == NULL) return;
  c->text = (unsigned short)list->text_used;
  for (int i = 0; i <= length; ++i) list->text[list->text_used + i] = text[i];
  list->text_used += length + 1;
}

/* Darkening works on words, two pixels side by side, so a darkened
 * rectangle is widened to whole words. Panels take their border from the
 * widened rectangle. */
#define SNAP_LEFT(x) ((x) & ~1)
#define SNAP_RIGHT(x) (((x) + 1) & ~1)

void ui_dim(int x, int y, int w, int h, int level){
  add(OP_DIM, SNAP_LEFT(x), y, SNAP_RIGHT(x + w) - SNAP_LEFT(x), h, 0, level);
}

void ui_fill(int x, int y, int w, int h, int color){
  add(OP_FILL, x, y, w, h, color, 0);
}

void ui_frame(int x, int y, int w, int h, int color){
  ui_fill(x, y, w, 1, color);
  ui_fill(x, y + h - 1, w, 1, color);
  ui_fill(x, y + 1, 1, h - 2, color);
  ui_fill(x + w - 1, y + 1, 1, h - 2, color);
}

void ui_panel(int x, int y, int w, int h){
  int left = SNAP_LEFT(x);
  int right = SNAP_RIGHT(x + w);
  ui_dim(left, y, right - left, h, UI_DIM_GLASS);
  ui_frame(left, y, right - left, h, UI_EDGE);
}

/* Width in pixels of `text` in a font given by its width table, at a scale. */
static int width_in(char* text, unsigned char* widths, int scale){
  int total = 0;
  for (; *text != 0; ++text){
    int w = widths[*text & 127];
    total += ((w != 0 ? w : BLANK_WIDTH) + GLYPH_GAP) * scale;
  }
  return total > 0 ? total - GLYPH_GAP * scale : 0;
}

int ui_text_width(char* text){
  return width_in(text, g_ui_main_width, 1);
}

int ui_small_width(char* text){
  return width_in(text, g_ui_small_width, 1);
}

int ui_text(int x, int y, char* text, int color){
  add_text(OP_TEXT, x, y, color, FONT_MAIN | (STYLE_SHADOW << 4), text);
  return x + ui_text_width(text);
}

int ui_heading(int x, int y, char* text, int color){
  add_text(OP_TEXT, x, y, color, FONT_MAIN | (1 << 2) | (STYLE_SHADOW << 4), text);
  return x + width_in(text, g_ui_main_width, 2);
}

int ui_text_outlined(int x, int y, char* text, int color){
  add_text(OP_TEXT, x, y, color, FONT_MAIN | (STYLE_OUTLINE << 4), text);
  return x + ui_text_width(text);
}

int ui_small(int x, int y, char* text, int color){
  add_text(OP_TEXT, x, y, color, FONT_SMALL, text);
  return x + ui_small_width(text);
}

int ui_small_outlined(int x, int y, char* text, int color){
  add_text(OP_TEXT, x, y, color, FONT_SMALL | (STYLE_OUTLINE << 4), text);
  return x + ui_small_width(text);
}

void ui_text_centered(int cx, int y, char* text, int color){
  ui_text(cx - ui_text_width(text) / 2, y, text, color);
}

void ui_text_outlined_centered(int cx, int y, char* text, int color){
  ui_text_outlined(cx - ui_text_width(text) / 2, y, text, color);
}

void ui_icon(int x, int y, int icon){
  add(OP_ICON, x, y, 0, 0, 0, icon);
}

void ui_cube(int x, int y, int type){
  add(OP_CUBE, x, y, 0, 0, 0, type);
}

int ui_blocks_width(char* text, int size){
  return width_in(text, g_ui_main_width, size);
}

void ui_blocks(int x, int y, char* text, int size){
  add_text(OP_BLOCKS, x, y, 0, size, text);
}

int ui_keycap(int x, int y, char* label){
  int w = ui_small_width(label) + 6;
  /* A light key with its corners off and a darker lower edge. */
  ui_fill(x + 1, y, w - 2, 9, 0x0CCC);
  ui_fill(x, y + 1, w, 7, 0x0CCC);
  ui_fill(x + 1, y + 8, w - 2, 1, 0x0777);
  ui_small(x + 3, y + 2, label, 0x0111);
  return x + w;
}

char* ui_put(char* out, char* text){
  while (*text != 0){
    *out = *text;
    out += 1;
    text += 1;
  }
  *out = 0;
  return out;
}

char* ui_put_number(char* out, int value, int digits){
  char reversed[12];
  unsigned rest = value < 0 ? (unsigned)(-value) : (unsigned)value;
  int n = 0;
  do {
    reversed[n] = (char)('0' + rest % 10);
    rest = rest / 10;
    n += 1;
  } while (rest != 0);
  if (value < 0){
    *out = '-';
    out += 1;
  }
  for (int i = n; i < digits; ++i){
    *out = '0';
    out += 1;
  }
  while (n > 0){
    n -= 1;
    *out = reversed[n];
    out += 1;
  }
  *out = 0;
  return out;
}

void ui_copy(struct UiList* to, struct UiList* from){
  to->count = from->count;
  to->text_used = from->text_used;
  to->anim = from->anim;
#ifdef GEODE_HOST
  for (int i = 0; i < from->count; ++i) to->cmd[i] = from->cmd[i];
  for (int i = 0; i < from->text_used; ++i) to->text[i] = from->text[i];
#else
  /* Both arrays start on a word boundary, and a command is four words. */
  if (from->count > 0) copy_words(to->cmd, from->cmd, (unsigned)from->count * 4);
  if (from->text_used > 0) copy_words(to->text, from->text, (unsigned)(from->text_used + 3) / 4);
#endif
}

/* ---- Drawing ----
 * A screen's list is usually the same from one frame to the next, and the
 * presenters draw it every frame, a group of rows at a time. So the first
 * time a list is drawn on a group of the view's rows, every run of pixels
 * it sets and every block of pixels it darkens is recorded, in order; as
 * long as the list's stamp stays the same, the record is replayed by two
 * short assembly loops instead (gfx_spans, dim_words). Only the logo's
 * glints change without the list changing: they are drawn afterwards, every
 * frame. Lists for the screen surface are drawn directly.
 */

/* The two surfaces, each rows of VIEW_W pixels, and the one being drawn on
 * with the rows of it being drawn. */
unsigned short* g_ui_screen;
static int screen_rows;
static unsigned short* view_pixels;
static unsigned short* surface;
static int clip_y0;
static int clip_y1;

void ui_set_screen(unsigned short* pixels, int rows){
  g_ui_screen = pixels;
  screen_rows = rows;
}

void ui_set_view(unsigned short* pixels){
  view_pixels = pixels;
}

/* Byte offset of pixel (x, y) from the start of a surface. */
#define PIXEL_OFFSET(x, y) ((unsigned)((y) * VIEW_W + (x)) * 2)

/* The record of the list last drawn on the view, group by group of rows.
 * `spans` holds two words a run: its first pixel's byte offset in the view,
 * and its length in pixels << 16 | its color. `steps` holds four words a
 * step: STEP_RUNS, the first run, how many; or STEP_DIM, the byte offset of
 * a rectangle's first word, its words per row, and its UI_DIM_* level | its
 * rows << 8. A group's steps are group_steps[g] of them from
 * group_first[g], when group_good[g] says it has a record. */
#define SPANS_MAX 16384
#define STEPS_MAX 480
#define STEP_RUNS 0
#define STEP_DIM 1
static unsigned* spans;             /* SPANS_MAX * 2 words, allocated when first needed */
static int span_count;
static unsigned steps[1920];        /* STEPS_MAX * 4 */
static int step_count;
static int recording;               /* drawing on the view, and noting what is drawn */
static int record_first;            /* the first step of the record being made */
static int record_full;             /* the record ran out of room: do not replay it */
static unsigned record_stamp;       /* the stamp of the list the records are of */
static int record_any;              /* record_stamp is set */
static unsigned char group_good[UI_GROUPS];
static short group_first[UI_GROUPS];
static short group_steps[UI_GROUPS];

#ifdef GEODE_HOST
/* gfx.s provides these on Dioptase. */
void dim_words(unsigned* words, unsigned count, unsigned shift, unsigned mask, unsigned add){
  for (unsigned i = 0; i < count; ++i) words[i] = ((words[i] >> shift) & mask) + add;
}
void gfx_spans(unsigned short* base, unsigned* runs, unsigned count){
  for (unsigned i = 0; i < count; ++i){
    unsigned short* p = (unsigned short*)((char*)base + runs[i * 2]);
    for (unsigned n = runs[i * 2 + 1] >> 16; n > 0; --n){
      *p = (unsigned short)runs[i * 2 + 1];
      p += 1;
    }
  }
}
#endif

/* Open a step of the record. Returns its four words, or NULL (and marks the
 * record unusable) when there is no room. */
static unsigned* add_step(unsigned kind){
  if (step_count >= STEPS_MAX){
    record_full = 1;
    return NULL;
  }
  unsigned* step = &steps[step_count * 4];
  step_count += 1;
  step[0] = kind;
  return step;
}

/* Note a run of `n` pixels of the view from byte offset `at`. A run that
 * continues the one before it is joined to it. */
static void note_run(unsigned at, int n, int color){
  /* The step being added to must be one of this recording's. */
  unsigned* last = step_count > record_first ? &steps[(step_count - 1) * 4] : NULL;
  if (last == NULL || last[0] != STEP_RUNS){
    last = add_step(STEP_RUNS);
    if (last == NULL) return;
    last[1] = (unsigned)span_count;
    last[2] = 0;
  }
  if (last[2] > 0){
    unsigned* before = &spans[(span_count - 1) * 2];
    unsigned length = before[1] >> 16;
    if (before[0] + length * 2 == at && (before[1] & 0xFFFF) == (unsigned)color){
      before[1] += (unsigned)n << 16;
      return;
    }
  }
  if (span_count >= SPANS_MAX){
    record_full = 1;
    return;
  }
  spans[span_count * 2] = at;
  spans[span_count * 2 + 1] = ((unsigned)n << 16) | (unsigned)color;
  span_count += 1;
  last[2] += 1;
}

/* Set `n` pixels rightward from (x, y). They must be on the surface and in
 * the band. */
static void run(int x, int y, int n, int color){
  unsigned short* p = surface + y * VIEW_W + x;
  if (recording) note_run(PIXEL_OFFSET(x, y), n, color);
  for (; n > 0; --n){
    *p = (unsigned short)color;
    p += 1;
  }
}

/* Whether the rectangle lies wholly on the surface and in the band. */
static int inside(int x, int y, int w, int h){
  return x >= 0 && x + w <= VIEW_W && y >= clip_y0 && y + h <= clip_y1;
}

/* Set one pixel, if it is on the surface and in the band. */
static void plot(int x, int y, int color){
  if (x >= 0 && x < VIEW_W && y >= clip_y0 && y < clip_y1) run(x, y, 1, color);
}

/* Set a rectangle to one color, clipped. */
static void fill(int x, int y, int w, int h, int color){
  int x0 = x < 0 ? 0 : x;
  int x1 = x + w > VIEW_W ? VIEW_W : x + w;
  int y0 = y < clip_y0 ? clip_y0 : y;
  int y1 = y + h > clip_y1 ? clip_y1 : y + h;
  if (x0 >= x1) return;
  for (int py = y0; py < y1; ++py) run(x0, py, x1 - x0, color);
}

/* How each UI_DIM_* level changes a pixel: shift right, keep `mask`, add. */
static int dim_shift[4] = {0, 1, 2, 1};
static int dim_mask[4] = {0x0FFF, 0x0777, 0x0333, 0x0777};
static int dim_add[4] = {0, 0, 0x0100, 0x0420};

/* Darken `rows` rows of `words` words each, one under the other, from byte
 * offset `at` of a surface. */
static void dim_rows(unsigned short* pixels, unsigned at, unsigned words, int rows, int level){
  unsigned mask = (unsigned)dim_mask[level] * 0x00010001u;
  unsigned add = (unsigned)dim_add[level] * 0x00010001u;
  if (words == VIEW_W / 2){
    /* Whole rows follow one another without a gap. */
    dim_words((unsigned*)((char*)pixels + at), words * (unsigned)rows, (unsigned)dim_shift[level], mask, add);
    return;
  }
  for (int i = 0; i < rows; ++i){
    dim_words((unsigned*)((char*)pixels + at), words, (unsigned)dim_shift[level], mask, add);
    at += VIEW_W * 2;
  }
}

/* Darken a rectangle by a UI_DIM_* level, clipped. Its left and right must
 * be even (ui_dim sees to that): a word is two pixels. */
static void dim(int x, int y, int w, int h, int level){
  int x0 = x < 0 ? 0 : x;
  int x1 = x + w > VIEW_W ? VIEW_W : x + w;
  int y0 = y < clip_y0 ? clip_y0 : y;
  int y1 = y + h > clip_y1 ? clip_y1 : y + h;
  if (level < 1 || level > 3 || x0 >= x1 || y0 >= y1 || ((x0 | x1) & 1) != 0) return;
  unsigned at = PIXEL_OFFSET(x0, y0);
  unsigned words = (unsigned)(x1 - x0) / 2;
  if (recording){
    unsigned* step = add_step(STEP_DIM);
    if (step != NULL){
      step[1] = at;
      step[2] = words;
      step[3] = (unsigned)level | ((unsigned)(y1 - y0) << 8);
    }
  }
  dim_rows(surface, at, words, y1 - y0, level);
}

/* Draw one glyph: `rows` is its `height` row bitmaps, bit 7 the leftmost of
 * its `w` columns. */
static void glyph(int x, int y, unsigned char* rows, int w, int height, int color, int scale){
  if (scale == 1 && inside(x, y, w, height)){
    for (int r = 0; r < height; ++r){
      int bits = rows[r];
      int px = x;
      while (bits != 0){
        if (bits & 0x80) run(px, y + r, 1, color);
        bits = (bits << 1) & 0xFF;
        px += 1;
      }
    }
    return;
  }
  for (int r = 0; r < height; ++r){
    int bits = rows[r];
    for (int c = 0; c < w; ++c){
      if (bits & (0x80 >> c)) fill(x + c * scale, y + r * scale, scale, scale, color);
    }
  }
}

/* Draw the black pixels that outline one glyph: every pixel beside one of
 * its own, found a row at a time by spreading the rows above, at, and below
 * one place left and right. Bit 8 - c of these masks is column c, so column
 * -1 and column w have bits too. */
static void glyph_outline(int x, int y, unsigned char* rows, int w, int height){
  for (int r = -1; r <= height; ++r){
    int own = r >= 0 && r < height ? rows[r] << 1 : 0;
    int near = own | (r > 0 ? rows[r - 1] << 1 : 0) | (r + 1 < height ? rows[r + 1] << 1 : 0);
    int edge = (near | (near << 1) | (near >> 1)) & ~own;
    for (int c = -1; edge != 0 && c <= w; ++c){
      int bit = 1 << (8 - c);
      if (!(edge & bit)) continue;
      edge &= ~bit;
      plot(x + c, y + r, UI_BLACK);
    }
  }
}

/* Draw a text command: `string` in its font, size, and style. */
static void text(struct UiCmd* c, char* string){
  int font = c->arg & 3;
  int scale = ((c->arg >> 2) & 3) + 1;
  int style = c->arg >> 4;
  unsigned char* widths = font == FONT_SMALL ? g_ui_small_width : g_ui_main_width;
  unsigned char* rows = font == FONT_SMALL ? g_ui_small_rows : g_ui_main_rows;
  int height = font == FONT_SMALL ? UI_SMALL_ROWS : UI_MAIN_ROWS;
  /* One row more above and two below: an outline or a shadow. */
  if (c->y + (height + 2) * scale <= clip_y0 || c->y - 1 >= clip_y1) return;
  int x = c->x;
  for (; *string != 0; ++string){
    int code = *string & 127;
    int w = widths[code];
    unsigned char* bitmap = &rows[code * height];
    if (w != 0){
      if (style == STYLE_SHADOW) glyph(x + scale, c->y + scale, bitmap, w, height, UI_BLACK, scale);
      else if (style == STYLE_OUTLINE) glyph_outline(x, c->y, bitmap, w, height);
      glyph(x, c->y, bitmap, w, height, c->color, scale);
    }
    x += ((w != 0 ? w : BLANK_WIDTH) + GLYPH_GAP) * scale;
  }
}

/* Draw an icon with its top left at (x, y), clipped. */
static void icon(int x, int y, int id){
  if (id < 0 || id >= ICON_COUNT) return;
  int w = g_ui_icon_width[id];
  int h = g_ui_icon_height[id];
  unsigned char* pixels = &g_ui_icon_pixels[g_ui_icon_start[id]];
  for (int r = 0; r < h; ++r){
    for (int c = 0; c < w; ++c){
      int p = pixels[r * w + c];
      if (p != 0) plot(x + c, y + r, g_ui_palette[p]);
    }
  }
}

/* A 0x0BGR color with every channel scaled by k / 16. */
static int scaled(int color, int k){
  int r = ((color & 15) * k) >> 4;
  int g = (((color >> 4) & 15) * k) >> 4;
  int b = (((color >> 8) & 15) * k) >> 4;
  return r | (g << 4) | (b << 8);
}

/* A texel of a 16 x 16 texture, as a color. */
static int texel(unsigned char* texture, int u, int v){
  if (u < 0) u = 0;
  if (u > 15) u = 15;
  if (v < 0) v = 0;
  if (v > 15) v = 15;
  return g_palette[texture[u * 16 + v]];
}

/* Draw a block as a cube seen from above one corner, with its top left at
 * (x0, y0): the top face a diamond 9 rows deep, and under its two lower
 * edges the left and right faces, each 10 rows high and darker than the
 * top. Coordinates below are doubled so that pixel centers are whole
 * numbers. */
static void cube(int x0, int y0, int type){
  if (type <= BLOCK_AIR || type >= BLOCK_COUNT) return;
  if (y0 + UI_CUBE_H <= clip_y0 || y0 >= clip_y1) return;
  unsigned char* top = g_textures + g_blocks[type].tex_top * TEX_BYTES;
  unsigned char* side = g_textures + g_blocks[type].tex_side * TEX_BYTES;
  for (int py = 0; py < UI_CUBE_H; ++py){
    for (int px = 0; px < UI_CUBE_W; ++px){
      int across = 2 * px - 17;             /* from the middle column */
      int down = 2 * py - 8;                /* from the middle of the top face */
      int wide = across < 0 ? -across : across;
      int tall = down < 0 ? -down : down;
      int color;
      if (wide + 2 * tall <= 18){
        color = texel(top, ((across + 2 * down + 18) * 16) / 36, ((2 * down - across + 18) * 16) / 36);
      } else {
        /* Quarter rows below the top face's lower edge in this column. */
        int under = px < 9 ? 4 * py - 2 * px - 17 : 4 * py + 2 * px - 51;
        if (under <= 0 || under > 40) continue;
        color = scaled(texel(side, ((px < 9 ? px : px - 9) * 16) / 9, (under * 2) / 5), px < 9 ? 11 : 7);
      }
      plot(x0 + px, y0 + py, color);
    }
  }
}

/* Three greens of dioptase crystal, each with the lighter and darker edge
 * that make a block look cut. */
static unsigned short crystal[3] = {0x07B1, 0x08C3, 0x06A1};
static unsigned short crystal_light[3] = {0x0BF6, 0x0CF8, 0x0AE5};
static unsigned short crystal_dark[3] = {0x0460, 0x0571, 0x0350};
/* A block glints for a few display frames out of every GLINT_PERIOD <<
 * GLINT_SHIFT of them, each block at its own moment. */
#define GLINT_PERIOD 61
#define GLINT_SHIFT 2

/* Draw block lettering. With `glints` zero, every block and its shadow, as
 * they look at rest; otherwise only the blocks glinting at time `anim`,
 * over what the first kind of call drew. */
static void blocks(int x, int y, char* string, int size, int glints, unsigned anim){
  if (y + UI_MAIN_ROWS * size + 2 <= clip_y0 || y >= clip_y1) return;
  /* The shadow of every block first, then the blocks over it. */
  for (int pass = glints ? 1 : 0; pass < 2; ++pass){
    int cx = x;
    for (int i = 0; string[i] != 0; ++i){
      int code = string[i] & 127;
      int w = g_ui_main_width[code];
      for (int r = 0; r < UI_MAIN_ROWS; ++r){
        int bits = g_ui_main_rows[code * UI_MAIN_ROWS + r];
        for (int c = 0; c < w; ++c){
          if (!(bits & (0x80 >> c))) continue;
          int bx = cx + c * size;
          int by = y + r * size;
          if (pass == 0){
            fill(bx + 2, by + 2, size, size, 0x0110);
            continue;
          }
          unsigned h = (unsigned)(i * 31 + r * 7 + c * 13) * 2654435761u;
          int shade = (int)((h >> 20) % 3);
          if (glints){
            if (((h >> 8) + (anim >> GLINT_SHIFT)) % GLINT_PERIOD != 0) continue;
            fill(bx, by, size, size, 0x0EFC);
            fill(bx, by, size, 1, UI_WHITE);
            fill(bx, by, 1, size, UI_WHITE);
            continue;
          }
          fill(bx, by, size, size, crystal[shade]);
          fill(bx, by, size, 1, crystal_light[shade]);
          fill(bx, by, 1, size, crystal_light[shade]);
          fill(bx, by + size - 1, size, 1, crystal_dark[shade]);
          fill(bx + size - 1, by, 1, size, crystal_dark[shade]);
        }
      }
      cx += ((w != 0 ? w : BLANK_WIDTH) + GLYPH_GAP) * size;
    }
  }
}

/* Draw every command of a list, as it looks at rest. */
static void draw_commands(struct UiList* drawn){
  for (int i = 0; i < drawn->count; ++i){
    struct UiCmd* c = &drawn->cmd[i];
    if (c->op == OP_DIM) dim(c->x, c->y, c->w, c->h, c->arg);
    else if (c->op == OP_FILL) fill(c->x, c->y, c->w, c->h, c->color);
    else if (c->op == OP_TEXT) text(c, &drawn->text[c->text]);
    else if (c->op == OP_ICON) icon(c->x, c->y, c->arg);
    else if (c->op == OP_BLOCKS) blocks(c->x, c->y, &drawn->text[c->text], c->arg, 0, 0);
    else if (c->op == OP_CUBE) cube(c->x, c->y, c->arg);
  }
}

/* Draw what moves in a list without the list changing: the glints. */
static void draw_glints(struct UiList* drawn){
  for (int i = 0; i < drawn->count; ++i){
    struct UiCmd* c = &drawn->cmd[i];
    if (c->op == OP_BLOCKS) blocks(c->x, c->y, &drawn->text[c->text], c->arg, 1, drawn->anim);
  }
}

int ui_same(struct UiList* a, struct UiList* b){
  if (a->count != b->count || a->text_used != b->text_used) return 0;
  unsigned* wa = (unsigned*)a->cmd;
  unsigned* wb = (unsigned*)b->cmd;
  for (int i = a->count * 4 - 1; i >= 0; --i){
    if (wa[i] != wb[i]) return 0;
  }
  for (int i = 0; i < a->text_used; ++i){
    if (a->text[i] != b->text[i]) return 0;
  }
  return 1;
}

void ui_cover(struct UiList* drawn, unsigned char* rows){
  for (int i = 0; i < drawn->count; ++i){
    struct UiCmd* c = &drawn->cmd[i];
    int top = c->y;
    int bottom = c->y + c->h;
    if (c->op == OP_TEXT){
      /* As text() takes it: a row above for an outline, two below for an
       * outline or a shadow. */
      int scale = ((c->arg >> 2) & 3) + 1;
      top = c->y - 1;
      bottom = c->y + (((c->arg & 3) == FONT_SMALL ? UI_SMALL_ROWS : UI_MAIN_ROWS) + 2) * scale;
    } else if (c->op == OP_ICON){
      bottom = c->y + (c->arg < ICON_COUNT ? g_ui_icon_height[c->arg] : 0);
    } else if (c->op == OP_BLOCKS){
      bottom = c->y + UI_MAIN_ROWS * c->arg + 2;
    } else if (c->op == OP_CUBE){
      bottom = c->y + UI_CUBE_H;
    }
    if (top < 0) top = 0;
    if (bottom > VIEW_H) bottom = VIEW_H;
    for (int y = top; y < bottom; ++y) rows[y] = 1;
  }
}

void ui_draw(struct UiList* drawn, int where, int y0, int y1){
  int rows = where == UI_SCREEN ? screen_rows : VIEW_H;
  surface = where == UI_SCREEN ? g_ui_screen : view_pixels;
  if (surface == NULL) return;
  clip_y0 = y0 < 0 ? 0 : y0;
  clip_y1 = y1 > rows ? rows : y1;
  /* Records are of whole groups of the view's rows. */
  int group = where == UI_VIEW && y0 % UI_GROUP_ROWS == 0 && y1 == y0 + UI_GROUP_ROWS && y1 <= VIEW_H
              ? y0 / UI_GROUP_ROWS : -1;
  if (group < 0){
    draw_commands(drawn);
    draw_glints(drawn);
    return;
  }
  if (!record_any || record_stamp != drawn->stamp){
    /* Another list: every record is of the old one. */
    for (int g = 0; g < UI_GROUPS; ++g) group_good[g] = 0;
    span_count = 0;
    step_count = 0;
    record_stamp = drawn->stamp;
    record_any = 1;
  }
  if (group_good[group]){
    for (int i = group_first[group]; i < group_first[group] + group_steps[group]; ++i){
      unsigned* step = &steps[i * 4];
      if (step[0] == STEP_DIM) dim_rows(surface, step[1], step[2], (int)(step[3] >> 8), (int)(step[3] & 255));
      else if (step[2] > 0) gfx_spans(surface, &spans[step[1] * 2], step[2]);
    }
    draw_glints(drawn);
    return;
  }
  /* Only a process that draws the view needs the record's memory; without
   * it, or once it is full, a group is simply drawn in full every time. */
  if (spans == NULL) spans = (unsigned*)plat_alloc(SPANS_MAX * 8);
  int first = step_count;
  int first_span = span_count;
  record_first = first;
  record_full = 0;
  recording = spans != NULL;
  draw_commands(drawn);
  if (recording && !record_full){
    group_good[group] = 1;
    group_first[group] = (short)first;
    group_steps[group] = (short)(step_count - first);
  } else {
    /* Give back what the unfinished record took. */
    step_count = first;
    span_count = first_span;
  }
  recording = 0;
  draw_glints(drawn);
}
