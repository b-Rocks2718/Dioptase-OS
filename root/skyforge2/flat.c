/* Everything drawn in screen coordinates after the world. The mapped
 * DICN directory and the shared sheet and album are stable while the
 * hands own their disjoint row bands. No overlay alters scene depth. */
#include "span.h"
#include "plat.h"
#include "photo.h"

#define ICONS_MAGIC 0x4e434944       /* DICN, tools/icons.py */
#define CLEAR 0xf000

/* The count is followed immediately by that many directory entries. */
struct IconsHead {
  int magic;
  int count;
};

/* Width and height are also the advance and line box of a letter.
 * The hot point of a map symbol is its centre, in image pixels. */
struct Icon {
  unsigned short w; unsigned short h;
  int at;
  unsigned short x; unsigned short y;
};

/* Only the directory is owned here. A game may reuse a photo buffer
 * once the last picture which referred to its pixels has drained. */
struct Photo {
  unsigned short* pixels;
  int w; int h;
};

/* A command is read only by the workers whose 16-row jobs it touches.
 * The parent fills the sorted lists before the first crew barrier. */
#define OVERLAY_BANDS 15
struct Orders {
  struct Photo photo[PHOTO_SLOTS];
  int count[OVERLAY_BANDS];
  unsigned short index[OVERLAY_BANDS][FLATS_MAX];
};
static struct Orders* orders;
static struct Orders* banks;

/* Select the row lists and the captured photo references for this process. */
void overlay_bank(int slot){
  orders = banks+slot;
}
static struct IconsHead* icons;
static struct Photo* album;
unsigned short* g_sheet;

/* The full map slides on as it is being filled. Start with clear rows. */
int overlay_init(void){
  if (!orders) orders = banks = (struct Orders*)plat_shared_pages(2*sizeof(struct Orders));
  if (!orders) return -1;
  if (!g_sheet){
    g_sheet = (unsigned short*)plat_shared_pages(VIEW_W*VIEW_H*2);
    if (!g_sheet) return -1;
    fill_words((unsigned*)g_sheet,0xf000f000u,VIEW_W*VIEW_H/2);
  }
  if (!album) album = (struct Photo*)plat_shared_alloc(PHOTO_SLOTS*sizeof(struct Photo));
  return album ? 0 : -1;
}

/* Reject truncated directories, odd offsets and out-of-file images. */
int icons_load(char* path){
  int bytes = 0;
  struct IconsHead* h = (struct IconsHead*)plat_map_file(path,&bytes);
  int ok = h && bytes >= 8 && h->magic == ICONS_MAGIC && h->count > 0 && h->count <= (bytes-8)/12;
  if (ok){
    struct Icon* entry = (struct Icon*)(h+1);
    for (int i = 0; i < h->count; ++i){
      struct Icon* t = entry+i;
      if (t->at < 8+12*h->count || t->at > bytes || (t->at & 1) || !t->h ||
          t->w > (bytes-t->at)/2/t->h){ ok = 0; break; }
    }
  }
  if (!ok){
    int args[6];
    args[0] = (int)path; args[1] = bytes;
    plat_log("skyforge2: expected a DICN directory and complete icon pixels in %s, read %d bytes\n",args);
    return -1;
  }
  icons = h;
  return overlay_init();
}

/* Invalid names and absent catalogues take no space. */
int icon_width(int what){
  if (!icons || (unsigned)what >= (unsigned)icons->count) return 0;
  return ((struct Icon*)(icons+1))[what].w;
}

/* Only the parent uses this directory. Each preparation snapshots the
 * referenced entries, so a new registration cannot retarget a reader. */
int photo_set(int number, unsigned short* pixels, int width, int height){
  if (!album || (unsigned)number >= PHOTO_SLOTS) return -1;
  if (pixels && (width < 1 || width > VIEW_W || height < 1 || height > VIEW_H)) return -1;
  struct Photo* p = album+number;
  p->pixels = pixels; p->w = width; p->h = height;
  return 0;
}

/* The source rectangle is independent of the worker. Count a scaled
 * album photo at its displayed size and centre symbols by their hot spot. */
void overlay_prepare(struct Frame* f){
  for (int i = 0; i < OVERLAY_BANDS; ++i) orders->count[i] = 0;
  for (int i = 0; i < f->flats; ++i){
    struct Flat* t = f->flat+i;
    if (t->fade >= 16 && t->kind != FLAT_GAUGE) continue;
    int y = t->y, h = t->h;
    if (t->kind == FLAT_ICON || t->kind == FLAT_ADD){
      if (!icons || (unsigned)t->what >= (unsigned)icons->count) continue;
      struct Icon* c = (struct Icon*)(icons+1)+t->what;
      y -= c->y; h = c->h;
    } else if (t->kind == FLAT_PHOTO){
      if ((unsigned)t->what >= PHOTO_SLOTS) continue;
      orders->photo[t->what] = album[t->what];
      h = album[t->what].h << (t->w == 2);
    } else if (t->kind == FLAT_SHEET) h = VIEW_H;
    int end = y+h;
    if (end > VIEW_H) end = VIEW_H;
    if (y < 0) y = 0;
    if (y >= end) continue;
    for (int j = y>>4; j <= (end-1)>>4; ++j) orders->index[j][orders->count[j]++] = i;
  }
}

#ifndef HOST_BUILD
/* Copy clipped DICN pixels into the current worker's rows, no scaling. */
void ink_blit(unsigned short* dst, unsigned short* src, int pitch, int width, int rows, int colour);
#endif

/* Clip before forming any source or destination pointer, including
 * glyphs scrolled left of the screen. Only photos can be doubled. */
static void image(struct Flat* t, int first, int last){
  unsigned short* pixels;
  int x = t->x, y = t->y, w, h, shift = 0;
  if (t->kind == FLAT_PHOTO){
    if (!album || (unsigned)t->what >= PHOTO_SLOTS) return;
    struct Photo* p = orders->photo+t->what;
    if (!p->pixels) return;
    pixels = p->pixels; w = p->w; h = p->h;
    shift = t->w == 2;
  } else if (t->kind == FLAT_SHEET){
    if (!g_sheet) return;
    pixels = g_sheet; w = VIEW_W; h = VIEW_H;
    x = 0;
  } else {
    if (!icons || (unsigned)t->what >= (unsigned)icons->count) return;
    struct Icon* c = (struct Icon*)(icons+1)+t->what;
    pixels = (unsigned short*)((char*)icons+c->at);
    x -= c->x; y -= c->y; w = c->w; h = c->h;
  }
  if (y >= last || y+(h << shift) <= first) return;
  int left = fx_max(0,x), right = fx_min(VIEW_W,x+(w << shift));
  if (left >= right) return;
  int end = fx_min(last,y+(h << shift));
  int start = fx_max(first,y);
#ifndef HOST_BUILD
  if (!t->fade && t->kind == FLAT_ICON){
    ink_blit(g_pic+start*VIEW_W+left,pixels+(start-y)*w+left-x,w,right-left,end-start,t->colour);
    return;
  }
#endif
  for (int row = start; row < end; ++row){
    unsigned short* dst = g_pic+row*VIEW_W;
    unsigned short* src = pixels+((row-y) >> shift)*w;
    if (t->kind == FLAT_SHEET && !t->fade){
      for (int i = 0; i < VIEW_W; ++i) if (src[i] != CLEAR) dst[i] = src[i];
      continue;
    }
    for (int i = left; i < right; ++i){
      int c = src[(i-x) >> shift];
      if (c == CLEAR) continue;
      if (t->kind == FLAT_ADD){
        dst[i] = light_add(dst[i],t->fade ? mix_ink(c,0,t->fade) : c);
        continue;
      }
      if (t->kind == FLAT_ICON && t->colour){
        if (t->colour & FLAT_FULL) c = t->colour & 4095;
        else c = mix_ink(0,t->colour,(c >> 4 & 15)+1);
      }
      dst[i] = t->fade ? mix_ink(c,dst[i],t->fade) : c;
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

/* Blend two pixels in each word. A full fade can use a single fill. */
static void veil(int first, int last, unsigned ink, unsigned k){
  unsigned* dst = (unsigned*)(g_pic+first*VIEW_W);
  int n = (last-first)*VIEW_W/2;
  ink |= ink << 16;
  if (k == 16){ fill_words(dst,ink,n); return; }
  unsigned rb = (ink & 0x0f0f0f0f)*k+0x08080808;
  unsigned g = (ink & 0x00f000f0)*k+0x00800080;
  for (int i = 0; i < n; ++i){
    unsigned c = dst[i];
    dst[i] = ((((c & 0x0f0f0f0f)*(16-k)+rb) >> 4) & 0x0f0f0f0f) |
      ((((c & 0x00f000f0)*(16-k)+g) >> 4) & 0x00f000f0);
  }
}

/* Handle unaligned halfword ends separately. The interior can use
 * the machine's aligned word stores, including at the screen edge. */
static void solid_box(unsigned short* p, int width, unsigned ink){
  if ((unsigned)p & 2){ *p++ = ink; --width; }
  if (width & 1) p[width-1] = ink;
  fill_words((unsigned*)p,ink|(ink<<16),width>>1);
}

/* Dark glass over a row: a quarter of what is behind it (an eighth, if deep) and the glass's own colour, two pixels a word.
 * The shares leave room for the sum, so nothing carries into the next channel. */
static void glass_row(unsigned short* p, int n, unsigned own, int deep){
  unsigned mask = deep ? 0x01110111 : 0x03330333;
  int k = deep ? 3 : 2;
  own |= own << 16;
  if ((unsigned)p & 2 && n > 0){
    *p = (unsigned short)((*p >> k & mask) + own);
    ++p;
    --n;
  }
  if (n & 1) p[n-1] = (unsigned short)((p[n-1] >> k & mask) + own);
  unsigned* q = (unsigned*)p;
  for (n >>= 1; n >= 8; n -= 8){
    q[0] = (q[0] >> k & mask) + own;
    q[1] = (q[1] >> k & mask) + own;
    q[2] = (q[2] >> k & mask) + own;
    q[3] = (q[3] >> k & mask) + own;
    q[4] = (q[4] >> k & mask) + own;
    q[5] = (q[5] >> k & mask) + own;
    q[6] = (q[6] >> k & mask) + own;
    q[7] = (q[7] >> k & mask) + own;
    q += 8;
  }
  for (; n > 0; --n){
    *q = (*q >> k & mask) + own;
    ++q;
  }
}

/* A pane of glass with cut corners and, if it has a colour, a rim of one pixel. */
static void pane(struct Flat* t, int first, int last){
  unsigned own = t->what & GLASS_RED ? 0x103 : t->what & GLASS_LIT ? 0x640 : t->what & GLASS_DEEP ? 0x210 : 0x310;
  int y = fx_max(first,t->y), stop = fx_min(last,t->y+t->h);
  int what = t->what, size = what >> 4 & 31, rim = t->colour, down = y-t->y, up = t->h-1-down;
  unsigned short* row = g_pic+y*VIEW_W;
  for (; y < stop; ++y){
    int l = t->x, r = l+t->w;
    /* Upper corners give way row by row, lower ones come back; a pane is taller than two cuts. */
    if (down < size){
      if (what & GLASS_TL) l += size-down;
      if (what & GLASS_TR) r -= size-down;
    } else if (up < size){
      if (what & GLASS_BL) l += size-up;
      if (what & GLASS_BR) r -= size-up;
    }
    int a = l < 0 ? 0 : l, b = r > VIEW_W ? VIEW_W : r;
    if (a < b){
      if (rim && (!down || !up)) solid_box(row+a,b-a,rim);
      else {
        glass_row(row+a,b-a,own,what & GLASS_DEEP);
        if (rim){
          if (l >= 0) row[l] = rim;
          if (r <= VIEW_W) row[r-1] = rim;
        }
      }
    }
    row += VIEW_W;
    ++down;
    --up;
  }
}

/* A leaning bar: what is there, what has just been lost, the empty rest, with a dark notch every few pixels. Its first row
 * is lit. The caller keeps it inside the picture from side to side. */
#define GAUGE_LOST 0x29f
#define GAUGE_EMPTY 0x532
#define GAUGE_NOTCH 0x210
static void gauge_draw(struct Flat* t, int first, int last){
  int w = t->w & 1023, pitch = t->w >> 10;
  int full = fx_clamp(t->what,0,w), lost = fx_clamp(t->fade,full,w);
  int light = (t->colour >> 1 & 0x777)+0x777;
  int stop = fx_min(last,t->y+t->h);
  for (int y = fx_max(first,t->y); y < stop; ++y){
    unsigned short* p = g_pic+y*VIEW_W+t->x+((t->y+t->h-1-y) >> 1);
    if (full) solid_box(p,full,y == t->y ? light : t->colour);
    if (lost > full) solid_box(p+full,lost-full,GAUGE_LOST);
    if (w > lost) solid_box(p+lost,w-lost,GAUGE_EMPTY);
    if (pitch) for (int x = pitch-1; x < w; x += pitch) p[x] = GAUGE_NOTCH;
  }
}

/* A rectangle at a share of its light, two pixels a word. */
static void dim_box(unsigned short* p, int n, int k){
  if ((unsigned)p & 2 && n > 0){
    *p = (unsigned short)mix_ink(0,*p,k);
    ++p;
    --n;
  }
  if (n & 1) p[n-1] = (unsigned short)mix_ink(0,p[n-1],k);
  dim_pairs((unsigned*)p,n >> 1,(unsigned)k);
}

/* Clip within the draw job even when the host asks for several jobs. */
static void orders_draw(struct Frame* f, int b, int first, int last){
  for (int i = 0; i < orders->count[b]; ++i){
    struct Flat* t = f->flat+orders->index[b][i];
    if (t->kind == FLAT_GLASS){ pane(t,first,last); continue; }
    if (t->kind == FLAT_GAUGE){ gauge_draw(t,first,last); continue; }
    if (t->kind != FLAT_DIM && t->kind != FLAT_BOX){ image(t,first,last); continue; }
    int stop = fx_min(last,t->y+t->h), right = fx_min(VIEW_W,t->x+t->w);
    int left = fx_max(0,t->x);
    if (right <= left) continue;
    int ink = t->kind == FLAT_DIM ? 0 : t->colour;
    for (int y = fx_max(first,t->y); y < stop; ++y){
      unsigned short* p = g_pic+y*VIEW_W;
      if (!t->fade) solid_box(p+left,right-left,ink);
      else if (!ink) dim_box(p+left,right-left,t->fade);
      else for (int x = left; x < right; ++x) p[x] = mix_ink(ink,p[x],t->fade);
    }
  }
}

/* Tint the world before the sheet and the lettering. The closing fade
 * covers everything, including a menu or photograph. */
void overlay_draw(struct Frame* f, int first, int last){
  if (f->fade == 16){ veil(first,last,f->fade_to,16); return; }
  if (f->edges) for (int y = first; y < last; ++y) edges(g_pic+y*VIEW_W,y,f->edges);
  if (f->tint_by) veil(first,last,f->tint,f->tint_by);
  for (int b = first>>4; b*16 < last; ++b){
    if (orders->count[b]) orders_draw(f,b,fx_max(first,b*16),fx_min(last,b*16+16));
  }
  if (f->fade) veil(first,last,f->fade_to,f->fade);
}
