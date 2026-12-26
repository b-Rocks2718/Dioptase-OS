/* Lit wall textures: material times light, once, before they are needed.
 *
 * A texel is albedo * light + dither, all in display gamma: both factors are
 * stored gamma encoded, and for a power law the product of two encoded numbers
 * is the encoded product. The dither is a blue noise tile that travels in the
 * same word as the green of each material texel, so it costs no extra load.
 * The smaller levels are averages of the finished first one, dithered again.
 *
 * Walls differ in density. A material has one at which it shows texel by texel;
 * where a wall has another, its texels are doubled or averaged.
 *
 * Marks on the walls (decals) are painted on top. Those that belong to a
 * signal show the picture that many places on in the sheet, and are painted
 * again when it changes. */
#include "level.h"
#include "fx.h"
#include "plat.h"
#include "surf.h"

#define TEX_SIDE 64                  /* texels of a picture of a material */
#define TEX_WORDS 8192               /* two words each */
#define ROW_WORDS 128                /* of a row of a picture */
#define RUN 8                        /* texels per luxel */
#define STRIP 32                     /* rows painted by one job */
#define BORDER 4                     /* texels repeated around each wall, as in mklevel */
#define ROW_CORNERS 130              /* two words per luxel corner, for walls as wide as the atlas */

#define WALLS_MAGIC 0x32574C43       /* "CLW2" */
#define MAX_TEXTURES 96
#define MAX_PICTURES 320             /* of all textures together */

#define DECAL_SIDE 32
#define DECAL_MAX 336                /* pictures */
#define DECAL_CLEAR 61440            /* top four bits set: nothing painted here */
#define DECAL_BRIGHT 32768           /* shines by itself, whatever the light */

#define JOB_PICTURE 0                /* unpack picture r0 of the materials */
#define JOB_PAINT 1
#define JOB_TURN 2                   /* the transposed copy of a floor or ceiling */

/* A texture of data/walls.dat: `across` squared pictures side by side make a
 * pattern, or if that is 1 there are `count` of them to choose from. */
struct Texture {
  int first;
  int across;
  int count;
  int spare;
};

/* Its beginning; the noise and the pictures follow. */
struct WallsFile {
  int magic;
  int npictures;
  int ntextures;
  int spare;
  struct Texture texture[MAX_TEXTURES];
};

int surf_mip_col[4];
unsigned char* surf_noise;
struct SurfList* surf_lists;
unsigned short* surf_sky[SLOTS];

static struct WallsFile* walls;
static unsigned* materials;          /* [picture] tiles of TEX_WORDS */
static unsigned char* ready;         /* [picture]: has been unpacked */
static char* atlas[SLOTS];

static unsigned short* decal_pic;    /* DECAL_SIDE squared each, lowest row first */
static int decal_count;
static int decal_box[DECAL_MAX][4];  /* the part of each that is painted on */
static unsigned char* decal_on[SLOTS];       /* one byte per decal: its signal's value as last painted */

/* Read the decal sheet and find what part of each picture is painted on. */
static int load_decals(void){
  int n = 0;
  int* raw = (int*)plat_map_file("/cleave2/data/decals.dat", &n);
  decal_count = n > 4 ? raw[0] : 0;
  if (decal_count < 1 || decal_count > DECAL_MAX || n != 4 + decal_count * DECAL_SIDE * DECAL_SIDE * 2){
    plat_log("cleave2: cannot read /cleave2/data/decals.dat\n", 0);
    return -1;
  }
  decal_pic = (unsigned short*)(raw + 1);
  for (int i = 0; i < decal_count; i++){
    unsigned short* p = decal_pic + i * DECAL_SIDE * DECAL_SIDE;
    int* b = decal_box[i];
    b[0] = DECAL_SIDE;
    b[1] = DECAL_SIDE;
    b[2] = 0;
    b[3] = 0;
    for (int y = 0; y < DECAL_SIDE; y++) for (int x = 0; x < DECAL_SIDE; x++){
      if ((*p++ & DECAL_CLEAR) == DECAL_CLEAR) continue;
      b[0] = fx_min(b[0], x);
      b[1] = fx_min(b[1], y);
      b[2] = fx_max(b[2], x + 1);
      b[3] = fx_max(b[3], y + 1);
    }
  }
  return 0;
}

int surf_init(void){
  int n = 0;
  walls = (struct WallsFile*)plat_map_file("/cleave2/data/walls.dat", &n);
  int texels = TEX_SIDE * TEX_SIDE;
  if (n < (int)sizeof(struct WallsFile) || walls->magic != WALLS_MAGIC || walls->npictures > MAX_PICTURES || walls->ntextures > MAX_TEXTURES
      || n != (int)sizeof(struct WallsFile) + texels + walls->npictures * texels * 2){
    plat_log("cleave2: cannot read /cleave2/data/walls.dat\n", 0);
    return -1;
  }
  surf_noise = (unsigned char*)(walls + 1);
  materials = (unsigned*)plat_shared_pages(walls->npictures * TEX_WORDS * 4);
  ready = (unsigned char*)plat_shared_alloc(MAX_PICTURES);
  surf_lists = (struct SurfList*)plat_shared_pages(SLOTS * sizeof(struct SurfList));
  if (!materials || !ready || !surf_lists) return -1;
  for (int k = 0; k < SLOTS; k++){
    atlas[k] = (char*)plat_shared_pages(ATLAS_BYTES);
    surf_sky[k] = (unsigned short*)plat_shared_pages(SKY_BYTES);
    decal_on[k] = (unsigned char*)plat_shared_alloc(MAX_DECALS);
    if (!atlas[k] || !surf_sky[k] || !decal_on[k]) return -1;
  }
  surf_mip_col[0] = 0;
  surf_mip_col[1] = 0;
  surf_mip_col[2] = 256;
  surf_mip_col[3] = 384;
  return load_decals();
}

/* Unpack one picture into the form span_lit() wants. */
static void unpack(int picture){
  int texels = TEX_SIDE * TEX_SIDE;
  unsigned short* from = (unsigned short*)(surf_noise + texels) + picture * texels;
  unsigned char* noise = surf_noise;
  unsigned* out = materials + picture * TEX_WORDS;
  /* Expanded to 8 bits but kept at or below 240, so that colour * light +
   * noise * 16 stays below 65536 and its top four bits are the display level. */
  unsigned level5[32];
  unsigned level6[64];
  for (int i = 0; i < 32; i++) level5[i] = (i * 240) / 31;
  for (int i = 0; i < 64; i++) level6[i] = (i * 240) / 63;
  for (int i = texels; i > 0; i--){
    int c = *from++;
    out[0] = level5[c & 31] | (level5[c >> 11] << 16);
    out[1] = level6[(c >> 5) & 63] | ((unsigned)*noise++ << 20);
    out += 2;
  }
  ready[picture] = 1;
}

/* Another job at the end of a list. Returns 0 if there is no room. */
static int add_job(struct SurfList* l, int kind, struct LevelSurface* surf, int r0, int r1){
  if (l->njobs == SURF_JOBS) return 0;
  struct SurfJob* j = &l->job[l->njobs++];
  j->kind = kind;
  j->surf = surf;
  j->r0 = r0;
  j->r1 = r1;
  return 1;
}

/* Strips that cover the walls of a slot, or only those that change with the
 * lamps. */
static int add_strips(struct SurfList* l, struct Slot* s, int all){
  int room = 1;
  for (int turned = 0; turned < 2; turned++){
    for (int i = 0; i < s->h->nsurf; i++){
      struct LevelSurface* f = &s->surfs[i];
      if ((turned && f->tcol < 0) || (!all && !f->light2)) continue;
      int rows = (turned ? f->w : f->h) * TEXELS_PER_M(f->dens);
      for (int r = 0; r < rows; r += STRIP) room &= add_job(l, turned ? JOB_TURN : JOB_PAINT, f, r, fx_min(r + STRIP, rows));
    }
    l->end[1 + turned] = l->njobs;
  }
  return room;
}

int surf_begin(int slot){
  int args[3];
  struct Slot* s = &slots[slot];
  struct LevelHeader* h = s->h;
  struct SurfList* l = &surf_lists[slot];
  if (h->atlas_rows > ATLAS_ROWS_MAX || h->ndecal > MAX_DECALS){
    args[0] = s->region;
    args[1] = h->atlas_rows;
    args[2] = h->ndecal;
    plat_log("cleave2: region %d is too big: %d atlas rows, %d decals\n", args);
    return -1;
  }
  s->mip[0] = atlas[slot];
  for (int m = 1; m < MIP_COUNT; m++) s->mip[m] = atlas[slot] + h->atlas_rows * ATLAS_PITCH;
  s->lamps = 0;
  for (int i = 0; i < h->ndecal; i++) decal_on[slot][i] = 0;
  l->njobs = 0;
  int room = 1;
  for (int m = 1; m < MAX_MATS; m++){
    int tex = h->mat[m].tex;
    if (tex < 0 || tex >= walls->ntextures) tex = 0;
    struct Texture* t = &walls->texture[tex];
    for (int i = 0; i < t->count; i++) if (!ready[t->first + i]){
      ready[t->first + i] = 1;       /* or it would be listed twice; no strip runs before it is true */
      room &= add_job(l, JOB_PICTURE, 0, t->first + i, 0);
    }
  }
  l->end[0] = l->njobs;
  room &= add_strips(l, s, 1);
  if (!room){
    args[0] = s->region;
    args[1] = SURF_JOBS;
    plat_log("cleave2: region %d needs more than %d strips of wall\n", args);
    return -1;
  }
  return 0;
}

void surf_lamps(int slot, int lamps){
  struct Slot* s = &slots[slot];
  s->lamps = lamps;
  s->probes = (unsigned char*)s->h + (lamps && s->h->off_probes2 ? s->h->off_probes2 : s->h->off_probes);
}

void surf_relight(int slot, int lamps){
  struct SurfList* l = &surf_lists[slot];
  surf_lamps(slot, lamps);
  l->njobs = 0;
  l->end[0] = 0;
  add_strips(l, &slots[slot], 0);
}

/* First texel of a wall at one level, or of its transposed copy. */
static unsigned short* atlas_at(struct LevelSurface* s, int turned, int mip){
  int row = (turned ? s->trow : s->row) >> mip;
  int col = ((turned ? s->tcol : s->col) >> mip) + surf_mip_col[mip];
  return (unsigned short*)(slots[((struct LevelBox*)s->box)->slot].mip[mip] + row * ATLAS_PITCH) + col;
}

#define ATLAS_ROW 512                /* ATLAS_PITCH in texels */

/* The baked light of a wall that the lamps of its slot give now. */
static unsigned char* light_of(struct LevelSurface* s){
  return (unsigned char*)(s->light2 && slots[((struct LevelBox*)s->box)->slot].lamps ? s->light2 : s->light);
}

/* A row of luxels, from run k0 on, n corners. */
static void luxel_row(unsigned char* l, int n, unsigned* out){
  while (n > 0){
    out[0] = (l[0] << 16) | l[2];
    out[1] = l[1] << 16;
    out += 2;
    l += 3;
    n--;
  }
}

/* n texels of a texture, from texel (u, v) of the wall on, for a wall whose
 * density is `up` steps above that of the texture, or below. The noise is that of
 * the wall's own texels. */
static void resample(struct Texture* t, int u, int v, int up, int n, unsigned* out);

/* The picture that has texel (u, v) of a texture, for walls on side dir. */
static unsigned* picture_at(struct Texture* t, int u, int v, int dir){
  int pu = u >> 6;
  int pv = v >> 6;
  int pick;
  if (t->across == 1) pick = (pu * 7 + pv * 13 + ((pu * pv) >> 1) + dir * 3) & (t->count - 1);
  else pick = (pv & (t->across - 1)) * t->across + (pu & (t->across - 1));
  return materials + (t->first + pick) * TEX_WORDS;
}

static void resample(struct Texture* t, int u, int v, int up, int n, unsigned* out){
  unsigned char* noise = surf_noise + (v & 63) * TEX_SIDE;
  if (up > 0){
    int y = v >> up;
    for (; n > 0; n--){
      int x = u >> up;
      unsigned* p = picture_at(t, x, y, 0) + (((y & 63) << 6) + (x & 63)) * 2;
      out[0] = p[0];
      out[1] = (p[1] & 255) | ((unsigned)noise[u & 63] << 20);
      out += 2;
      u++;
    }
    return;
  }
  /* The average of 2 x 2 texels, the outermost of the many that it stands for. */
  int far = (1 << -up) - 1;
  for (; n > 0; n--){
    unsigned rb = 0;
    unsigned g = 0;
    for (int k = 0; k < 4; k++){
      int x = (u << -up) + ((k & 1) ? far : 0);
      int y = (v << -up) + ((k & 2) ? far : 0);
      unsigned* p = picture_at(t, x, y, 0) + (((y & 63) << 6) + (x & 63)) * 2;
      rb += p[0];
      g += p[1] & 255;
    }
    out[0] = (rb >> 2) & 0xFF00FF;
    out[1] = (g >> 2) | ((unsigned)noise[u & 63] << 20);
    out += 2;
    u++;
  }
}

/* Light and draw rows r0..r1 and runs k0..k1 of the first level. r0 and r1 are
 * multiples of RUN. */
static void light_rows(struct LevelSurface* s, int r0, int r1, int k0, int k1){
  static unsigned below[ROW_CORNERS];
  static unsigned above[ROW_CORNERS];
  static unsigned light[ROW_CORNERS];
  static unsigned made[ROW_WORDS];
  unsigned own[18];
  int n = k1 - k0 + 1;
  int dens = s->dens;
  int cell = TEXELS_PER_M(dens);
  int per = LUXELS_PER_M(dens);      /* runs to a cell */
  struct Slot* slot = &slots[((struct LevelBox*)s->box)->slot];
  struct LevelMat* mat = slot->h->mat;
  int across = (s->w * per + 1) * 3;           /* bytes in a row of luxels */
  unsigned char* lux = light_of(s) + k0 * 3;
  unsigned short* line = atlas_at(s, 0, 0) + r0 * ATLAS_ROW;
  /* Texel 0 of the wall, counted from the corner of the region. */
  int u0 = (s->b0 - (s->b == 0 ? slot->x0 : 0)) * cell;
  int v0 = s->c0 * cell;
  for (int r = r0; r < r1; r++){
    int fy = 2 * (r & (RUN - 1)) + 1;            /* sixteenths of a luxel */
    if (fy == 1){
      luxel_row(lux + (r / RUN) * across, n, below);
      luxel_row(lux + (r / RUN + 1) * across, n, above);
    }
    span_mix(light, below, above, 16 - fy, fy, 2 * n);
    unsigned char* mats = (unsigned char*)s->tiles + (r / cell) * s->w;
    int v = v0 + r;
    int k = k0;
    while (k < k1){
      int tu = k / per;
      int end = fx_min((tu + 1) * per, k1);
      struct LevelMat* m = &mat[mats[tu]];
      unsigned short* dst = line + k * RUN;
      if (!mats[tu] || (m->kind == MATK_SKY && !slot->h->sky)){
        /* An opening: only a stray pixel along its rim can ever show it. */
        for (int i = (end - k) * RUN; i > 0; i--) *dst++ = 0;
      } else {
        struct Texture* t = &walls->texture[m->tex];
        int u = u0 + k * RUN;
        unsigned* src;
        if (m->dens == dens){
          /* Up to the edge of the picture. */
          end = fx_min(end, k + (TEX_SIDE - (u & 63)) / RUN);
          src = picture_at(t, u, v, s->dir) + (((v & 63) << 6) + (u & 63)) * 2;
        } else {
          end = fx_min(end, k + TEX_SIDE / RUN);
          resample(t, u, v, dens - m->dens, (end - k) * RUN, made);
          src = made;
        }
        unsigned* from = light + (k - k0) * 2;
        if (m->self){
          unsigned l = m->self;
          for (int i = 0; i < 18; i += 2){
            own[i] = (l << 24) | (l << 8);
            own[i+1] = l << 24;
          }
          from = own;
        }
        span_lit(dst, src, from, end - k);
      }
      k = end;
    }
    line += ATLAS_ROW;
  }
}

/* Paint the marks that touch rows r0..r1 and runs k0..k1 of a wall. */
static void paint_decals(struct LevelSurface* s, int r0, int r1, int k0, int k1){
  int slot = ((struct LevelBox*)s->box)->slot;
  struct LevelDecal* d = slots[slot].decals;
  unsigned char* on = decal_on[slot];
  int across = (s->w * LUXELS_PER_M(s->dens) + 1) * 3;
  int u0 = k0 * RUN;
  int u1 = k1 * RUN;
  for (int i = slots[slot].h->ndecal; i > 0; i--){
    struct LevelDecal* mark = d++;
    int now = *on++;
    if (mark->surf != (int)s) continue;
    int scale = mark->scale;                     /* in halves */
    int half = (DECAL_SIDE / 2) * scale / 2;
    if (mark->c + half <= r0 || mark->c - half >= r1 || mark->b + half <= u0 || mark->b - half >= u1) continue;
    int which = mark->pic + (mark->when ? 0 : now);
    if (which >= decal_count || (mark->when && !now)) continue;
    unsigned short* pic = decal_pic + which * DECAL_SIDE * DECAL_SIDE;
    int* box = decal_box[which];
    int rot = mark->rot;
    int last = fx_min(r1, mark->c + half);
    for (int r = fx_max(r0, mark->c - half); r < last; r++){
      unsigned short* dst = atlas_at(s, 0, 0) + r * ATLAS_ROW;
      unsigned char* lux = light_of(s) + ((r + RUN/2) / RUN) * across;
      for (int u = fx_max(u0, mark->b - half); u < fx_min(u1, mark->b + half); u++){
        /* Back to the picture as it was drawn. */
        int x = (u - mark->b + half) * 2 / scale;
        int y = (r - mark->c + half) * 2 / scale;
        if (mark->flip) x = DECAL_SIDE - 1 - x;
        for (int k = 0; k < rot; k++){
          int t = x;
          x = y;
          y = DECAL_SIDE - 1 - t;
        }
        if (x < box[0] || y < box[1] || x >= box[2] || y >= box[3]) continue;
        int c = pic[y * DECAL_SIDE + x];
        if ((c & DECAL_CLEAR) == DECAL_CLEAR) continue;
        if (mark->ink) c = mark->ink;
        if (!(c & DECAL_BRIGHT)){
          unsigned char* l = lux + ((u + RUN/2) / RUN) * 3;
          int noise = surf_noise[(r & 63) * TEX_SIDE + (u & 63)] << 4;
          int red = ((c & 15) * 16 * l[0] + noise) >> 12;
          int green = (((c >> 4) & 15) * 16 * l[1] + noise) >> 12;
          int blue = (((c >> 8) & 15) * 16 * l[2] + noise) >> 12;
          c = red | (green << 4) | (blue << 8);
        }
        dst[u] = c & 4095;
      }
    }
  }
}

/* Repeat the outermost texels of a wall into the border around it, where the
 * region r0..r1, u0..u1 of level `mip` touches it. */
static void draw_border(unsigned short* base, int mip, int rows, int cols, int r0, int r1, int u0, int u1){
  int edge = (BORDER >> mip) + (mip > 2);
  if (u0 == 0 || u1 == cols){
    unsigned short* line = base + r0 * ATLAS_ROW;
    for (int r = r0; r < r1; r++){
      if (u0 == 0) for (int i = 1; i <= edge; i++) line[-i] = line[0];
      if (u1 == cols) for (int i = 0; i < edge; i++) line[cols + i] = line[cols - 1];
      line += ATLAS_ROW;
    }
  }
  if (u0 == 0) u0 = -edge;
  if (u1 == cols) u1 += edge;
  if (r0 == 0){
    for (int i = 1; i <= edge; i++) for (int u = u0; u < u1; u++) base[u - i * ATLAS_ROW] = base[u];
  }
  if (r1 == rows){
    unsigned short* last = base + (rows - 1) * ATLAS_ROW;
    for (int i = 1; i <= edge; i++) for (int u = u0; u < u1; u++) last[u + i * ATLAS_ROW] = last[u];
  }
}

/* Bring the smaller levels and the borders up to date with a region of the
 * first level: rows r0..r1 and runs k0..k1, in multiples of 16 texels. */
static void draw_levels(struct LevelSurface* s, int r0, int r1, int k0, int k1){
  int u0 = k0 * RUN;
  int u1 = k1 * RUN;
  int rows = s->h * TEXELS_PER_M(s->dens);
  int cols = s->w * TEXELS_PER_M(s->dens);
  draw_border(atlas_at(s, 0, 0), 0, rows, cols, r0, r1, u0, u1);
  for (int m = 1; m < MIP_COUNT; m++){
    unsigned short* from = atlas_at(s, 0, m-1) + r0 * ATLAS_ROW + u0;
    unsigned short* base = atlas_at(s, 0, m);
    r0 >>= 1;
    r1 >>= 1;
    u0 >>= 1;
    u1 >>= 1;
    unsigned short* to = base + r0 * ATLAS_ROW + u0;
    for (int r = r0; r < r1; r++){
      span_half(to, from, from + ATLAS_ROW, u1 - u0, r & 1);
      to += ATLAS_ROW;
      from += 2 * ATLAS_ROW;
    }
    draw_border(base, m, rows >> m, cols >> m, r0, r1, u0, u1);
  }
}

/* Copy a region of all levels into the transposed copy: texels u0..u1 and
 * v0..v1 of the first one, in multiples of 16. */
static void turn(struct LevelSurface* s, int u0, int u1, int v0, int v1){
  int t = TEXELS_PER_M(s->dens);
  for (int m = 0; m < MIP_COUNT; m++){
    unsigned short* from = atlas_at(s, 0, m);
    unsigned short* to = atlas_at(s, 1, m);
    int a0 = u0 >> m;
    int a1 = u1 >> m;
    int b0 = v0 >> m;
    int b1 = v1 >> m;
    int n = 32 >> m;
    for (int b = b0; b < b1; b += n){
      int k = fx_min(n, b1 - b);
      unsigned short* src = from + b * ATLAS_ROW;
      unsigned short* dst = to + a0 * ATLAS_ROW + b;
      if (k & 3){
        for (int a = a0; a < a1; a++){
          for (int i = 0; i < k; i++) dst[i] = src[a + i * ATLAS_ROW];
          dst += ATLAS_ROW;
        }
      } else {
        for (int a = a0; a < a1; a++){
          span_column(dst, src + a, k);
          dst += ATLAS_ROW;
        }
      }
    }
    draw_border(to, m, (s->w * t) >> m, (s->h * t) >> m, a0, a1, b0, b1);
  }
}

/* Rows of a wall of the painted sky, of which its slot keeps the pictures. */
static void paint_sky(struct LevelSurface* s, int r0, int r1){
  int slot = ((struct LevelBox*)s->box)->slot;
  unsigned short* from = surf_sky[slot] + (s->dir * SKY_SIDE + r0) * SKY_SIDE;
  unsigned short* to = atlas_at(s, 0, 0) + r0 * ATLAS_ROW;
  for (int r = r0; r < r1; r++){
    int* a = (int*)to;
    int* b = (int*)from;
    for (int i = SKY_SIDE / 2; i > 0; i--) *a++ = *b++;
    to += ATLAS_ROW;
    from += SKY_SIDE;
  }
}

/* Whether a wall belongs to the hidden box that the painted sky is on, which
 * lies outside of the region. */
static int is_sky(struct LevelSurface* s){
  struct LevelBox* b = (struct LevelBox*)s->box;
  return b->lo[0] - slots[b->slot].x0 >= SKY_CELL;
}

void surf_job(int slot, int job){
  struct SurfJob* j = &surf_lists[slot].job[job];
  struct LevelSurface* s = j->surf;
  if (j->kind == JOB_PICTURE){
    unpack(j->r0);
    return;
  }
  if (j->kind == JOB_TURN){
    turn(s, j->r0, j->r1, 0, s->h * TEXELS_PER_M(s->dens));
    return;
  }
  int runs = s->w * LUXELS_PER_M(s->dens);
  if (is_sky(s)) paint_sky(s, j->r0, j->r1);
  else {
    light_rows(s, j->r0, j->r1, 0, runs);
    paint_decals(s, j->r0, j->r1, 0, runs);
  }
  draw_levels(s, j->r0, j->r1, 0, runs);
}

/* Redraw the part of a wall that a mark covers with either of two pictures. */
static void repaint(struct LevelDecal* d, int was, int now){
  struct LevelSurface* s = (struct LevelSurface*)d->surf;
  int t = TEXELS_PER_M(s->dens);
  /* How far the painted part reaches from its middle, however it is turned. */
  int reach = 0;
  for (int k = 0; k < 2; k++){
    int* box = decal_box[k ? now : was];
    for (int i = 0; i < 2; i++) reach = fx_max(reach, fx_max(DECAL_SIDE/2 - box[i], box[i+2] - DECAL_SIDE/2));
  }
  reach = (reach * d->scale + 1) / 2;
  int r0 = fx_max(d->c - reach, 0) & ~15;
  int r1 = fx_min((d->c + reach + 15) & ~15, s->h * t);
  int k0 = (fx_max(d->b - reach, 0) & ~15) / RUN;
  int k1 = fx_min((d->b + reach + 15) & ~15, s->w * t) / RUN;
  if (r0 >= r1 || k0 >= k1) return;
  light_rows(s, r0, r1, k0, k1);
  paint_decals(s, r0, r1, k0, k1);
  draw_levels(s, r0, r1, k0, k1);
  if (s->tcol >= 0) turn(s, k0 * RUN, k1 * RUN, r0, r1);
}

int surf_signals(int slot, int* on, int most){
  struct Slot* s = &slots[slot];
  for (int i = 0; i < s->h->ndecal; i++){
    struct LevelDecal* d = &s->decals[i];
    if (!d->signal) continue;
    int was = decal_on[slot][i];
    int now = on[d->signal];
    if (was == now || now < 0 || now > 255 || (!d->when && d->pic + now >= decal_count)) continue;
    if (most-- == 0) return 1;
    decal_on[slot][i] = now;
    if (d->when) repaint(d, d->pic, d->pic);
    else repaint(d, d->pic + was, d->pic + now);
  }
  return 0;
}
