/* loops.h in C: used on the development machine, and by the guest test
 * firedamp_guest, which compares it with the assembly in loops.s. */
#include "../../loops.h"

#define TONE_WHOLE_ 0x3FCFF3FC       /* TONE_WHOLE of look.h */

void copy_picture(unsigned short* screen, unsigned short* src, int rows){
  for (int y = 0; y < rows; y++, src += PICTURE_W - 320)
    for (int x = 0; x < 320; x++) *screen++ = *src++;
}

void clear_words(void* dst, int n){
  unsigned* p = (unsigned*)dst;
  while (n--) *p++ = 0;
}

void copy_words(void* dst, void* src, int n){
  unsigned* to = (unsigned*)dst;
  unsigned* from = (unsigned*)src;
  for (int i = 0; i < n; i++) to[i] = from[i];
}

void land_paint(unsigned short* out, unsigned char* pixels, unsigned short* colours){
  for (int i = 0; i < 8; i++) out[i] = colours[pixels[i]];
}

/* A tone as a screen colour. */
static int colour_of(unsigned tone, unsigned* table, int noise){
  unsigned char* t = (unsigned char*)table + noise;
  int r = t[tone >> 20 & 0x3FC];
  int g = t[(tone >> 10 & 0x3FC) + 1];
  int b = *(unsigned short*)(t + (tone & 0x3FC) + 2);
  return r | g | b;
}

/* The light a quarter, half or three quarters of the way down. */
static unsigned between(unsigned top, unsigned low, int fy){
  return (top + ((int)(low - top) >> 2) * fy) & TONE_WHOLE_;
}

/* Is there nothing in the 4 cells of a run, nor behind them? */
static int nothing(struct ShadeRow* s, int at){
  for (int k = 0; k < 4; k++) if (s->cell[at + k] | s->wall[at + k]) return 0;
  return 1;
}

/* A row of the picture from its cells, or from the far view where there are none, in
 * the light at both ends of each run of four. */
void shade_run(struct ShadeRow* s){
  unsigned* palette = s->tones + s->slants[0] * 1024;
  unsigned light = between(s->top[0], s->low[0], s->fy);
  int far = 0;                       /* the pixel before was one of the far view */
  for (int run = 0; run < s->runs; run++){
    unsigned next = between(s->top[run + 1], s->low[run + 1], s->fy);
    int at = run * 4;
    unsigned* shades = s->table - SHADE_FAR;
    if (far && nothing(s, at)){
      int from = (s->far_at + at) & 511;
      palette = s->tones + s->slants[run] * 1024;
      light = between(s->top[run], s->low[run], s->fy);
      if (from <= 508){
        for (int k = 0; k < 4; k++) s->out[at + k] = shades[((s->noise[at + k] - s->base) >> 2) + s->beyond[from + k]];
        palette = s->tones + s->slants[run + 1] * 1024;
        light = next;
        continue;
      }
    }
    unsigned slope = (int)(next - light) >> 2;
    for (int k = 0; k < 4; k++, light += slope){
      if (k == 2) palette = s->tones + s->slants[run + 1] * 1024;
      int colour = s->cell[at + k] >> 6;
      far = !colour && !s->wall[at + k];
      if (far){
        s->out[at + k] = shades[((s->noise[at + k] - s->base) >> 2) + s->beyond[(s->far_at + at + k) & 511]];
        continue;
      }
      unsigned t = light;
      int wet = 0;
      if (colour){
        wet = palette[colour] & 1;
        t += palette[colour];
      }
      if (!(t & 0x80000000)){
        int wall = wet ? s->wet[at + k] : s->wall[at + k];
        t += wall ? palette[wall] : s->far_tones[s->beyond[(s->far_at + at + k) & 511]] - light;
      }
      s->out[at + k] = colour_of(t, s->table, s->noise[at + k] - s->base);
    }
  }
}

/* Light goes along a row or a column of the grid: it gets on through what is open and
 * is shared out among the squares beside it. way: 1 right, -1 left. */
static int beam(struct Beam* b, int way){
  int any = 0;
  int behind = b->behind;
  int share = b->share;
  for (int i = 0; i < b->near + b->far; i++){
    int at = i * way;
    if (i < b->near){
      int straight = b->before[at];
      share = straight + ((behind - straight) * b->slope[i] >> 8);
      behind = straight;
    } else {
      share = share + ((behind - share) * b->slope[i] >> 8);
      behind = b->before[at];
    }
    share = share * b->passes[b->block[at] >> 27] >> 8;
    b->row[at] = share;
    any |= share;
    int strength = b->fade[b->distance[i]] * share >> 11;
    if (strength == 0) continue;
    b->glim[at].lamp_rb += strength * b->rb >> 4 & 0x0FFF0FFF;
    b->glim[at].lamp_g += strength * b->g >> 4;
  }
  return any;
}

int light_beam_right(struct Beam* b){ return beam(b, 1); }
int light_beam_left(struct Beam* b){ return beam(b, -1); }

/* A pass of the light that has no direction: each square takes the mean of its
 * neighbours, less a little, and what is solid gives back a part of the light that
 * falls on it. */
static void spread(struct Glim* p, unsigned* block, int n, int way){
  while (n--){
    unsigned what = *block;
    unsigned a = (p[-1].flood_rb + p[1].flood_rb + p[-GRID_W].flood_rb + p[GRID_W].flood_rb) >> 2 & 0x3FFF3FFF;
    unsigned g = (p[-1].flood_g + p[1].flood_g + p[-GRID_W].flood_g + p[GRID_W].flood_g) >> 2;
    int solid = what >> 29 != 0;
    if (!solid){
      a -= a >> 6 & 0x03FF03FF;
      g -= g >> 6;
    } else {
      a -= a >> 3 & 0x1FFF1FFF;
      g -= g >> 3;
      a += p->lamp_rb >> 3 & 0x1FFF1FFF;
      g += p->lamp_g >> 3;
    }
    if (solid || (what & 0x7FFFFFF)){
      a += (what >> 18 & 511) << 17 | (what & 511) << 1;
      g += (what >> 9 & 511) << 1;
      if (a & 0xC0000000) a = (a & 0xFFFF) | 0x3FFF0000;
      if (a & 0xC000) a = (a & 0xFFFF0000) | 0x3FFF;
      if (g > 0x3FFF) g = 0x3FFF;
    }
    p->flood_rb = a;
    p->flood_g = g;
    p += way;
    block += way;
  }
}

void light_spread_right(struct Glim* p, unsigned* block, int n){ spread(p, block, n, 1); }
void light_spread_left(struct Glim* p, unsigned* block, int n){ spread(p, block, n, -1); }


void light_develop(struct Glim* p, unsigned* block, unsigned* open, unsigned* tone, unsigned short* bright, int n, unsigned char* logs){
  while (n--){
    unsigned* there = open + (*block++ >> 27) * 2;
    unsigned rb = there[0] + p->flood_rb + p->lamp_rb;
    unsigned green = there[1] + p->flood_g + p->lamp_g;
    int r = logs[rb >> 16];
    int g = logs[green];
    int b = logs[rb & 0xFFFF];
    int most = r < g ? g : r;
    int glare = (most < b ? b : most) - LIGHT_GLARE;
    if (glare > 0){
      glare -= glare >> 2;
      r = r < glare ? 0 : r - glare;
      g = g < glare ? 0 : g - glare;
      b = b < glare ? 0 : b - glare;
    }
    int seen = (r >> 1) + g - LIGHT_DIM;
    *bright++ = seen < 0 ? 0 : seen;
    *tone++ = r << 22 | g << 12 | b << 2;
    p++;
  }
}

void light_slants(unsigned short* bright, unsigned char* lean, unsigned char* slant, int n){
  while (n--){
    *slant++ = lean[256 + bright[1] - bright[-1]] + lean[768 + bright[GRID_W] - bright[-GRID_W]];
    bright++;
  }
}

void light_clear(struct Glim* p, int n){
  for (; n; n--, p++){
    p->lamp_rb = 0;
    p->lamp_g = 0;
  }
}

void light_move_up(struct Glim* dst, struct Glim* src, int n){
  for (int i = 0; i < n; i++){
    dst[i].flood_rb = src[i].flood_rb;
    dst[i].flood_g = src[i].flood_g;
  }
}

void light_move_down(struct Glim* dst, struct Glim* src, int n){
  for (int i = n - 1; i >= 0; i--){
    dst[i].flood_rb = src[i].flood_rb;
    dst[i].flood_g = src[i].flood_g;
  }
}

void light_row(unsigned* out, unsigned* top, unsigned* low, int fy, int runs){
  unsigned light = between(top[0], low[0], fy);
  for (int run = 1; run <= runs; run++){
    unsigned next = between(top[run], low[run], fy);
    unsigned slope = (int)(next - light) >> 2;
    for (int k = 0; k < 4; k++, light += slope) *out++ = light;
  }
}

/* A row of a ball or a limb, from the bulge of its surface at every pixel; what is
 * nearer to the viewer stays. */
void skin_ball_row(struct BallRow* b){
  int ox = b->ox;
  int across = b->across;
  for (int i = 0; i < b->n; i++, ox += 16, across += b->across_step){
    int bulge = b->rest - ox * ox;
    if (bulge <= 0) continue;
    unsigned d = bulge | b->over;
    if (d <= b->depth[i]) continue;
    b->depth[i] = d;
    b->paint[i] = ((ox * b->inverse >> 16) + b->lean) << 8 | (b->strip ? b->strip[across >> 17] : b->colour);
  }
}

/* A row of a painted part that may be turned and stretched: walk through its picture
 * in a straight line. */
void skin_part_row(struct PartRow* p){
  int u = p->u;
  int v = p->v;
  for (int i = 0; i < p->n; i++, u += p->au, v += p->av){
    if ((unsigned)(u >> 16) >= (unsigned)p->w || (unsigned)(v >> 16) >= (unsigned)p->h) continue;
    int c = p->from[(v >> 16) * p->w + (u >> 16)];
    if (!c || p->depth[i] > p->over) continue;
    p->depth[i] = p->over;
    p->paint[i] = p->lean[c >> 8] << 8 | c & 255;
  }
}

/* Set the bits of a disc, row by row. */
void skin_disc_rows(struct DiscRows* d){
  int at = d->at;
  for (int j = 0; j < d->n; j++, at += d->step){
    int far = (at < 0 ? -at : at) >> 16;
    if (far > 255) continue;
    int w = d->half[far] * d->r >> 8;
    int from = d->cx - w + 7 >> 4;
    int to = d->cx + w + 8 >> 4;
    if (from < 0) from = 0;
    if (to > DISC_WORDS * 32) to = DISC_WORDS * 32;
    for (int i = from; i < to; i++) d->bits[j * DISC_WORDS + (i >> 5)] |= 1u << (i & 31);
  }
}

/* Give the pixels of the discs in a row their colours, the innermost level first, and
 * clear the bits. */
void skin_pool_row(struct PoolRow* p){
  for (int i = 0; i < p->n * 32; i++){
    unsigned bit = 1u << (i & 31);
    int level = -1;
    for (int k = 0; k < 3; k++){
      unsigned* w = p->bits + k * 16 * DISC_WORDS + (i >> 5);
      if (*w & bit) level = k;
      *w &= ~bit;
    }
    if (level == 1 && p->even) p->out[i] = p->pair;
    else if (level >= 0) p->out[i] = p->colours[level * 16 + ((p->noise[i] - p->base) >> 10)];
  }
}

int skin_row_span(unsigned* depth, int n, int* end){
  int from = 0;
  while (from < n && !(depth[from] | depth[from + 1] | depth[from + 2] | depth[from + 3])) from += 4;
  *end = 0;
  if (from >= n) return 0;
  while (!(depth[n - 1] | depth[n - 2] | depth[n - 3] | depth[n - 4])) n -= 4;
  *end = n;
  return from;
}

/* Put a row of a finished creature into the picture, in the light that is there. */
void skin_lay_row(struct LayRow* l){
  for (int i = 0; i < l->n; i++){
    if (!l->depth[i]) continue;
    l->depth[i] = 0;
    int block = (l->part + i) >> 2;
    unsigned t = l->tones[l->paint[i] & 255];
    if (!(t & 0x40000000)) t += l->light[i] + l->relief[block][l->paint[i] >> 8];
    l->out[i] = colour_of(t + l->bright, l->table, l->noise[i] - l->base);
  }
}
