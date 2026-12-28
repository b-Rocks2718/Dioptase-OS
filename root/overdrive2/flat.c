/* Icons, lettering, veils: what lies flat over the picture. */
#include "fx.h"
#include "plat.h"
#include "frame.h"

#define ICONS_MAGIC 0x4E434944       /* "DICN" */

/* Header of the icon directory, followed by count entries. */
struct IconsHead {
  int magic;
  int count;
};
/* One icon: width | height << 16, where its pixels are, the point that is put on a place. */
struct Icon {
  int size;
  int at;
  int hot;
};
static struct IconsHead* icons;

unsigned char* g_sheet;
unsigned short* g_album;
unsigned short* g_plan;

/* Allocate the shared memory of g_sheet, of the album and of the plan; returns 0 or -1. */
int flats_init(void){
  g_sheet = (unsigned char*)plat_shared_pages(VIEW_W * VIEW_H);
  g_album = (unsigned short*)plat_shared_pages(PHOTOS * PHOTO_WIDE * PHOTO_HIGH * 2);
  g_plan = (unsigned short*)plat_shared_pages(PLAN_SIDE * PLAN_SIDE * 2);
  return g_sheet && g_album && g_plan ? 0 : -1;
}

/* Keep the read-only icon directory mapped for the life of the process. */
int icons_load(char* path){
  int bytes;
  icons = (struct IconsHead*)plat_map_file(path, &bytes);
  if (icons && icons->magic != ICONS_MAGIC) icons = 0;
  return icons ? 0 : -1;
}

/* An absent icon takes no space in a line. */
int icon_width(int what){ return icons && what >= 0 && what < icons->count ? ((struct Icon*)(icons + 1))[what].size & 65535 : 0; }
/* Missing icons also have no vertical extent. */

/* a goes over into b by k sixteenths. */
static unsigned mixed(unsigned a, unsigned b, int k){
  int n = 16 - k;
  return (((a & 0xF0F) * n + (b & 0xF0F) * k) >> 4 & 0xF0F) | (((a & 0xF0) * n + (b & 0xF0) * k) >> 4 & 0xF0);
}

/* a and b together, no channel over its limit. */
static unsigned sum(unsigned a, unsigned b){
  unsigned x = (a & 0xF0F) + (b & 0xF0F);
  unsigned g = (a & 0xF0) + (b & 0xF0);
  unsigned over = (x & 0x1010) | (g & 0x100);
  return ((x & 0xF0F) | (g & 0xF0)) | (over - (over >> 4));
}

#ifndef HOST_BUILD
/* ink.s: clipped pixels straight into the picture; the tint as in struct Flat. */
void ink_blit(unsigned short* to, unsigned short* from, int pitch, int width, int rows, int colour);
#endif

/* Lay an icon over the rows of this process. */
static void icon(struct Flat* t, int row0, int row1){
  if (!icons || t->what < 0 || t->what >= icons->count) return;
  struct Icon* c = (struct Icon*)(icons + 1) + t->what;
  unsigned short* from = (unsigned short*)((char*)icons + c->at);
  int w = c->size & 65535;
  int h = c->size >> 16;
  int x = t->x - (c->hot & 65535);
  int y = t->y - (c->hot >> 16);
  if (y >= row1 || y + h <= row0) return;
#ifndef HOST_BUILD
  if (!t->fade && t->kind == FLAT_ICON){
    int left = fx_max(0, -x), top = fx_max(row0, y);
    int wide = fx_min(w, VIEW_W - x) - left;
    if (wide > 0) ink_blit(g_pic + top * VIEW_W + x + left, from + (top - y) * w + left, w, wide, fx_min(row1, y + h) - top, t->colour);
    return;
  }
#endif
  for (int row = fx_max(row0, y); row < fx_min(row1, y + h); ++row){
    unsigned short* pic = g_pic + row * VIEW_W + x;
    unsigned short* line = from + (row - y) * w;
    for (int i = fx_max(0, -x); i < w && x + i < VIEW_W; ++i){
      unsigned c2 = line[i];
      if (c2 & 0xF000) continue;
      if (t->kind == FLAT_ADD) pic[i] = (unsigned short)sum(pic[i], t->fade ? mixed(c2, 0, t->fade) : c2);
      else {
        if (t->colour & FLAT_FULL) c2 = t->colour & 0xFFF;
        else if (t->colour) c2 = mixed(0, (unsigned)t->colour, fx_min(16, (int)(c2 >> 4 & 15) + 1));
        pic[i] = (unsigned short)(t->fade ? mixed(c2, pic[i], t->fade) : c2);
      }
    }
  }
}

/* Map ink indices 1..9 select a colour and paper opacity. Zero leaves the picture alone. */
#define INKS 10
static unsigned short sheet_colour[INKS] = {0, 0x434, 0x767, 0x33B, 0xCB9, 0x9BD, 0xACD, 0x8AC, 0xBDE, 0xA62};
static char sheet_fade[INKS] = {16, 2, 6, 3, 2, 4, 4, 4, 4, 2};

/* Skip four transparent points at once and clip both ends of a sliding map. */
static void sheet(int down, int row0, int row1){
  if (!g_sheet) return;
  for (int row = fx_max(row0, down); row < fx_min(row1,down+VIEW_H); ++row){
    unsigned* four = (unsigned*)(g_sheet + (row - down) * VIEW_W);
    unsigned short* pic = g_pic + row * VIEW_W;
    for (int x = 0; x < VIEW_W; x += 4){
      if (!*four++) continue;
      unsigned char* at = (unsigned char*)four - 4;
      for (int i = 0; i < 4; ++i){
        int what = at[i];
        if (!what || what >= INKS) continue;
        int fade = sheet_fade[what];
        pic[x + i] = (unsigned short)mixed(sheet_colour[what], pic[x + i], fade);
      }
    }
  }
}

/* A photograph of the album, each of its points once or as a square of two by two. */
static void photo(struct Flat* t, int row0, int row1){
  unsigned short* from = g_album + t->what * PHOTO_WIDE * PHOTO_HIGH;
  int k = fx_clamp((int)t->w, 1, 2);
  if (t->fade >= 16) return;
  for (int row = fx_max(row0, t->y); row < fx_min(row1, t->y + PHOTO_HIGH * k); ++row){
    unsigned short* line = from + (row - t->y) / k * PHOTO_WIDE;
    unsigned short* pic = g_pic + row * VIEW_W + t->x;
    for (int x = fx_max(0, -t->x); x < PHOTO_WIDE * k && t->x + x < VIEW_W; ++x){
      unsigned c = line[x / k];
      pic[x] = (unsigned short)(t->fade ? mixed(c, pic[x], t->fade) : c);
    }
  }
}

/* Dim two pixels per word. Four bits between adjacent channels keep
 * every product independent, including across the half-word boundary. */
static void dim_pairs(unsigned* p, int count, unsigned k){
  while (count-- > 0){
    unsigned c = *p;
    *p++ = (((c & 0x0f0f0f0f)*k >> 4) & 0x0f0f0f0f) | (((c & 0x00f000f0)*k >> 4) & 0x00f000f0);
  }
}

/* The same towards any colour: k sixteenths of the picture stay. */
static void veil_pairs(unsigned* p, int count, unsigned ink, unsigned k){
  ink |= ink << 16;
  unsigned rb = (ink & 0x0f0f0f0f) * (16 - k);
  unsigned g = (ink & 0x00f000f0) * (16 - k);
  while (count-- > 0){
    unsigned c = *p;
    *p++ = (((c & 0x0f0f0f0f) * k + rb) >> 4 & 0x0f0f0f0f) | (((c & 0x00f000f0) * k + g) >> 4 & 0x00f000f0);
  }
}

/* One row of a box; what is odd at its ends is done by itself. */
static void box_row(unsigned short* p, int n, unsigned ink, int k){
  if ((unsigned)p & 2 && n > 0){
    *p = (unsigned short)mixed(ink, *p, k);
    ++p;
    --n;
  }
  if (n & 1) p[n - 1] = (unsigned short)mixed(ink, p[n - 1], k);
  if (!k) fill_words((unsigned*)p, ink | ink << 16, n >> 1);
  else if (!ink) dim_pairs((unsigned*)p, n >> 1, (unsigned)k);
  else veil_pairs((unsigned*)p, n >> 1, ink, (unsigned)k);
}

/* Dark glass over a row: an eighth of what is behind it and the glass's own colour. The share leaves room for the sum, so
 * nothing carries into the next channel. */
static void glass_row(unsigned short* p, int n, unsigned own){
  unsigned mask = 0x01110111;
  own |= own << 16;
  if ((unsigned)p & 2 && n > 0){
    *p = (unsigned short)((*p >> 3 & mask) + own);
    ++p;
    --n;
  }
  if (n & 1) p[n - 1] = (unsigned short)((p[n - 1] >> 3 & mask) + own);
  unsigned* q = (unsigned*)p;
  for (n >>= 1; n >= 4; n -= 4){
    q[0] = (q[0] >> 3 & mask) + own;
    q[1] = (q[1] >> 3 & mask) + own;
    q[2] = (q[2] >> 3 & mask) + own;
    q[3] = (q[3] >> 3 & mask) + own;
    q += 4;
  }
  for (; n > 0; --n){
    *q = (*q >> 3 & mask) + own;
    ++q;
  }
}

/* A pane of glass whose sides lean like the lettering, a bright line above and a faint one below. `what` is the glass's own
 * colour, `colour` that of the line. */
static void pane(struct Flat* t, int row0, int row1){
  int faint = (t->colour >> 1 & 0x777) + 0x111;
  for (int y = fx_max(row0, t->y); y < fx_min(row1, t->y + t->h); ++y){
    int up = t->y + t->h - 1 - y, x = t->x + (t->fade ? up >> 2 : 0);
    int a = fx_max(x, 0), b = fx_min(x + t->w, VIEW_W);
    if (a >= b) continue;
    unsigned short* row = g_pic + y * VIEW_W + a;
    if (t->colour && (y == t->y || !up)) box_row(row, b - a, y == t->y ? t->colour : faint, 0);
    else glass_row(row, b - a, (unsigned)t->what);
  }
}

/* A leaning bar: what is there, what has just been lost, the empty rest, with a notch every few pixels. The caller keeps it
 * inside the picture from side to side. */
static void gauge(struct Flat* t, int row0, int row1){
  int w = t->w & 1023, notch = t->w >> 10;
  int full = fx_clamp((int)t->what, 0, w), lost = fx_clamp((int)t->fade, full, w);
  int light = (t->colour >> 1 & 0x777) + 0x777;
  for (int y = fx_max(row0, t->y); y < fx_min(row1, t->y + t->h); ++y){
    unsigned short* p = g_pic + y * VIEW_W + t->x + ((t->y + t->h - 1 - y) >> 2);
    if (full) box_row(p, full, y == t->y ? light : t->colour, 0);
    if (lost > full) box_row(p + full, lost - full, 0x39F, 0);
    if (w > lost) box_row(p + lost, w - lost, 0x423, 0);
    if (notch) for (int x = notch - 1; x < w; x += notch) p[x] = 0x211;
  }
}

/* The plan of a lap that has been painted into g_plan. */
static void plan(struct Flat* t, int row0, int row1){
  for (int y = fx_max(row0, t->y); y < fx_min(row1, t->y + PLAN_SIDE); ++y){
    unsigned short* from = g_plan + (y - t->y) * PLAN_SIDE;
    unsigned short* to = g_pic + y * VIEW_W + t->x;
    /* Most of it is empty: two points at a time are passed over. */
    unsigned* two = (unsigned*)from;
    for (int i = 0; i < PLAN_SIDE; i += 2){
      unsigned c = *two++;
      if (c == 0xF000F000) continue;
      if (!(c & 0xF000)) to[i] = (unsigned short)c;
      if (!(c >> 28)) to[i + 1] = (unsigned short)(c >> 16);
    }
  }
}

/* A low setting crops just the corners. At full strength only the
 * central ellipse remains bright. Walk from both ends to the clear span. */
static void edges(unsigned short* row, int y, int strength){
  unsigned* p = (unsigned*)row;
  int dy = 2*y+1-VIEW_H;
  int limit = 372-strength;
  int base = (dy*dy >> 8)-limit;
  for (int x = 0; x < VIEW_W/2; x += 4){
    int dx = VIEW_W/2-x-2;
    int dark = ((base+(dx*dx >> 7))*strength+1024) >> 11;
    if (dark <= 0) return;
    int k = fx_max(0,16-dark);
    dim_pairs(p+x/2,2,k);
    dim_pairs(p+(VIEW_W-x-4)/2,2,k);
  }
}

/* A torn line shifts a few pixels sideways, leaving snow at its end.
 * Traverse in the opposite direction to preserve the source pixels. */
static void crackle(unsigned short* row, int y, int strength, unsigned clock){
  unsigned seed = (clock*1171+y)*2654435761u;
  int phase = (y-clock*3) & 127;
  if (phase < (strength >> 4) || (int)(seed >> 24) < (strength >> 4)){
    int dx = 1+((seed >> 16 & 31)*strength >> 8);
    int start = seed & 8 ? 0 : VIEW_W-1;
    int step = start ? -1 : 1;
    for (int x = start; (unsigned)x < VIEW_W; x += step){
      int from = x+dx*step;
      row[x] = (unsigned)from < VIEW_W ? row[from] : (x & 1 ? 0xeee : 0x212);
    }
  }
  int count = ((seed >> 21 & 31)*strength >> 9);
  for (int j = 0; j < count; ++j){
    seed = seed*1664525u+1013904223u;
    int x = (seed >> 9) % VIEW_W;
    row[x] = ((seed >> 3) & 15)*0x111;
  }
}

/* The final fade includes the instruments and map. */
void flats_draw(struct Frame* f, int row0, int row1){
  if (f->edges || f->crackle) for (int y = row0; y < row1; ++y){
    unsigned short* row = g_pic+y*VIEW_W;
    if (f->edges) edges(row,y,f->edges);
    if (f->crackle) crackle(row,y,f->crackle,f->scene.time);
  }
  if (f->tint_by) box_row(g_pic + row0 * VIEW_W, (row1 - row0) * VIEW_W, (unsigned)f->tint, 16 - f->tint_by);
  for (int i = 0; i < f->flats; ++i){
    struct Flat* t = &f->flat[i];
    if (t->kind == FLAT_ICON || t->kind == FLAT_ADD){
      if (t->fade < 16) icon(t, row0, row1);
      continue;
    }
    if (t->kind == FLAT_SHEET){
      sheet(t->y, row0, row1);
      continue;
    }
    if (t->kind == FLAT_PHOTO){
      photo(t, row0, row1);
      continue;
    }
    if (t->kind == FLAT_GLASS){
      pane(t, row0, row1);
      continue;
    }
    if (t->kind == FLAT_GAUGE){
      gauge(t, row0, row1);
      continue;
    }
    if (t->kind == FLAT_PLAN){
      plan(t, row0, row1);
      continue;
    }
    int left = fx_max(0, t->x), wide = fx_min(VIEW_W, t->x + t->w) - left;
    if (wide > 0) for (int row = fx_max(row0, t->y); row < fx_min(row1, t->y + t->h); ++row)
      box_row(g_pic + row * VIEW_W + left, wide, t->kind == FLAT_DIM ? 0u : (unsigned)t->colour, t->fade);
  }
  if (f->fade) box_row(g_pic + row0 * VIEW_W, (row1 - row0) * VIEW_W, (unsigned)f->fade_to, 16 - f->fade);
}
