/* Icons, lettering, veils: what lies flat over the picture. */
#include "fx.h"
#include "plat.h"
#include "frame.h"

#define ICONS_MAGIC 0x4E434944       /* "DICN" */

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

/* Allocate the shared-memory buffer backing g_sheet for full-screen map and book pages; returns 0 or -1. */
int flats_init(void){
  g_sheet = (unsigned char*)plat_shared_pages(VIEW_W * VIEW_H);
  return g_sheet ? 0 : -1;
}

int icons_load(char* path){
  int bytes;
  icons = (struct IconsHead*)plat_map_file(path, &bytes);
  if (icons && icons->magic != ICONS_MAGIC) icons = 0;
  return icons ? 0 : -1;
}

int icon_width(int what){ return icons && what >= 0 && what < icons->count ? ((struct Icon*)(icons + 1))[what].size & 65535 : 0; }
int icon_height(int what){ return icons && what >= 0 && what < icons->count ? ((struct Icon*)(icons + 1))[what].size >> 16 : 0; }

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

/* Lay an icon over the rows of this process. */
static void icon(struct Flat* t, int row0, int row1){
  if (!icons || t->what < 0 || t->what >= icons->count) return;
  struct Icon* c = (struct Icon*)(icons + 1) + t->what;
  unsigned short* from = (unsigned short*)((char*)icons + c->at);
  int w = c->size & 65535;
  int h = c->size >> 16;
  int x = t->x - (c->hot & 65535);
  int y = t->y - (c->hot >> 16);
  for (int row = fx_max(row0, y); row < fx_min(row1, y + h); ++row){
    unsigned short* pic = g_pic + row * VIEW_W + x;
    unsigned short* line = from + (row - y) * w;
    for (int i = fx_max(0, -x); i < w && x + i < VIEW_W; ++i){
      unsigned c2 = line[i];
      if (c2 & 0xF000) continue;
      if (t->kind == FLAT_ADD) pic[i] = (unsigned short)sum(pic[i], t->fade ? mixed(c2, 0, t->fade) : c2);
      else {
        if (t->colour) c2 = mixed(0, (unsigned)t->colour, fx_min(16, (int)(c2 >> 4 & 15) + 1));
        pic[i] = (unsigned short)(t->fade ? mixed(c2, pic[i], t->fade) : c2);
      }
    }
  }
}

/* The chalk of the sheet: by SHEET_* the colour, and how much of what is under it is seen. */
static unsigned short sheet_colour[9] = {0, 0x877, 0xA99, 0xBA9, 0xC95, 0xEEE, 0xDDC, 0x7E5, 0xDCB};
static char sheet_fade[9] = {16, 13, 6, 11, 8, 1, 6, 0, 4};

/* Lay the sheet over the rows of this process. Floors are hatched, stairs ruled, and dots are
 * every other point; most of the sheet is empty and passed over four points at a time. */
static void sheet(int down, int row0, int row1){
  if (!g_sheet) return;
  for (int row = fx_max(row0, down); row < row1; ++row){
    unsigned* four = (unsigned*)(g_sheet + (row - down) * VIEW_W);
    unsigned short* pic = g_pic + row * VIEW_W;
    for (int x = 0; x < VIEW_W; x += 4){
      if (!*four++) continue;
      unsigned char* at = (unsigned char*)four - 4;
      for (int i = 0; i < 4; ++i){
        int what = at[i];
        int across = x + i + row;
        if (!what || (what == SHEET_DOTS && across & 1)) continue;
        int fade = sheet_fade[what];
        if ((what == SHEET_FLOOR || what == SHEET_WATER) && across & 3) fade += 3;
        if (what == SHEET_STAIR && row - down & 1) fade = 13;
        pic[x + i] = (unsigned short)mixed(sheet_colour[what], pic[x + i], fade);
      }
    }
  }
}

void flats_draw(struct Frame* f, int row0, int row1){
  if (f->tint_by) for (int i = row0 * VIEW_W; i < row1 * VIEW_W; ++i) g_pic[i] = (unsigned short)mixed(g_pic[i], (unsigned)f->tint, f->tint_by);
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
    for (int row = fx_max(row0, t->y); row < fx_min(row1, t->y + t->h); ++row)
      for (int x = fx_max(0, t->x); x < fx_min(VIEW_W, t->x + t->w); ++x){
        unsigned short* p = g_pic + row * VIEW_W + x;
        *p = (unsigned short)mixed(t->kind == FLAT_DIM ? 0u : (unsigned)t->colour, *p, t->fade);
      }
  }
  if (f->fade) for (int i = row0 * VIEW_W; i < row1 * VIEW_W; ++i) g_pic[i] = (unsigned short)mixed(g_pic[i], (unsigned)f->fade_to, f->fade);
}
