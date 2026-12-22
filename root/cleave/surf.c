/* Lit wall textures: material times light, once, before they are needed.
 *
 * A texel is albedo * light + dither, all in display gamma: both factors are
 * stored gamma encoded, and for a power law the product of two encoded numbers
 * is the encoded product. The dither is a blue noise tile that travels in the
 * same word as the green of each material texel, so it costs no extra load.
 * The smaller levels are averages of the finished first one, dithered again.
 *
 * Marks on the walls (decals) are painted on top. Those that belong to a
 * signal show the picture that many places on in the sheet, and are painted
 * again when it changes. */
#include "level.h"
#include "fx.h"
#include "plat.h"
#include "surf.h"

#define TEX_SIDE 64                  /* texels per material tile side, 2 m */
#define TEX_WORDS 8192               /* two words each */
#define TILE 32                      /* texels per cell */
#define RUN 8                        /* texels per luxel */
#define VARIANTS 4
#define BORDER 4                     /* texels repeated around each wall, as in mklevel */
#define MAX_JOBS 1024
#define ROW_CORNERS 1026             /* two words per luxel corner, for walls of up to 128 m */

#define DECAL_SIDE 32
#define DECAL_MAX 96                 /* pictures */
#define DECAL_CLEAR 61440            /* top four bits set: nothing painted here */
#define DECAL_BRIGHT 32768           /* shines by itself, whatever the light */

/* A strip of one wall, as handed to surf_job. */
struct SurfJob {
  int surf;
  int turned;                        /* the transposed copy of a floor or ceiling */
  int r0;                            /* rows, texels of the first level */
  int r1;
};

char* surf_mip_base[4];
int surf_mip_col[4];
unsigned char* surf_noise;

static unsigned char* raw_walls;     /* data/walls.dat */
static unsigned* materials;          /* [material * VARIANTS + variant] tiles of TEX_WORDS */
static struct SurfJob* jobs;
static int njobs;
static int self_lit[MAT_COUNT];      /* light a material gives itself, 0..255 */

static unsigned short* decal_pic;    /* DECAL_SIDE squared each, lowest row first */
static int decal_count;
static int decal_box[DECAL_MAX][4];  /* the part of each that is painted on */
static unsigned char* decal_on;      /* one byte per decal: its signal's value as last painted */

/* Read the decal sheet and find what part of each picture is painted on. */
static int load_decals(void){
  int n = 0;
  int* raw = (int*)plat_map_file("/cleave/data/decals.dat", &n);
  decal_count = n > 4 ? raw[0] : 0;
  if (decal_count < 1 || decal_count > DECAL_MAX || n != 4 + decal_count * DECAL_SIDE * DECAL_SIDE * 2){
    plat_log("cleave: cannot read /cleave/data/decals.dat\n", 0);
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
  int bytes = 8 + TEX_SIDE * TEX_SIDE + MAT_COUNT * VARIANTS * TEX_SIDE * TEX_SIDE * 2;
  char* atlas = (char*)plat_shared_pages(ATLAS_BYTES);
  materials = (unsigned*)plat_shared_pages(MAT_COUNT * VARIANTS * TEX_WORDS * 4);
  jobs = (struct SurfJob*)plat_shared_alloc(MAX_JOBS * sizeof(struct SurfJob));
  decal_on = (unsigned char*)plat_shared_alloc(MAX_DECALS);
  if (!atlas || !materials || !jobs || !decal_on) return -1;
  int n = 0;
  raw_walls = (unsigned char*)plat_map_file("/cleave/data/walls.dat", &n);
  if (n != bytes){
    plat_log("cleave: cannot read /cleave/data/walls.dat\n", 0);
    return -1;
  }
  surf_noise = raw_walls + 8;
  surf_mip_base[0] = atlas;
  surf_mip_col[0] = 0;
  surf_mip_col[1] = 0;
  surf_mip_col[2] = 256;
  surf_mip_col[3] = 384;
  self_lit[MAT_LAMP] = 255;
  self_lit[MAT_AMBER] = 255;
  self_lit[MAT_CRYSTAL] = 170;
  self_lit[MAT_VOID] = 200;
  return load_decals() ? -1 : MAT_COUNT * VARIANTS;
}

/* Unpack one material tile into the form span_lit() wants. */
void surf_prepare(int job){
  int texels = TEX_SIDE * TEX_SIDE;
  unsigned short* from = (unsigned short*)(surf_noise + texels) + job * texels;
  unsigned char* noise = surf_noise;
  unsigned* out = materials + job * TEX_WORDS;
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
}

void surf_bind(void){
  char* base = surf_mip_base[0] + lv->atlas_rows * ATLAS_PITCH;
  for (int m = 1; m < MIP_COUNT; m++) surf_mip_base[m] = base;
}

/* Add strips that cover `rows` rows. Returns 0 if there is no room. */
static int add_jobs(int surf, int turned, int rows){
  for (int r = 0; r < rows; r += TILE){
    if (njobs == MAX_JOBS) return 0;
    struct SurfJob* j = &jobs[njobs++];
    j->surf = surf;
    j->turned = turned;
    j->r0 = r;
    j->r1 = r + TILE;
  }
  return 1;
}

int surf_begin(int* before){
  int args[2];
  if (lv->atlas_rows > ATLAS_ROWS_MAX || lv->ndecal > MAX_DECALS){
    args[0] = lv->atlas_rows;
    args[1] = lv->ndecal;
    plat_log("cleave: chamber too big: %d atlas rows, %d decals\n", args);
    return -1;
  }
  surf_bind();
  for (int i = 0; i < lv->ndecal; i++) decal_on[i] = 0;
  njobs = 0;
  int room = 1;
  for (int i = 0; i < lv->nsurf; i++) room &= add_jobs(i, 0, lv_surfs[i].h * TILE);
  *before = njobs;
  for (int i = 0; i < lv->nsurf; i++) if (lv_surfs[i].tcol >= 0) room &= add_jobs(i, 1, lv_surfs[i].w * TILE);
  if (!room){
    args[0] = MAX_JOBS;
    plat_log("cleave: chamber needs more than %d strips of wall\n", args);
    return -1;
  }
  return njobs;
}

/* First texel of a wall at one level, or of its transposed copy. */
static unsigned short* atlas_at(struct LevelSurface* s, int turned, int mip){
  int row = (turned ? s->trow : s->row) >> mip;
  int col = ((turned ? s->tcol : s->col) >> mip) + surf_mip_col[mip];
  return (unsigned short*)(surf_mip_base[mip] + row * ATLAS_PITCH) + col;
}

#define ATLAS_ROW 512                /* ATLAS_PITCH in texels */

/* The baked light at a row of luxels, from run k0 on, n corners. */
static void luxel_row(struct LevelSurface* s, int ly, int k0, int n, unsigned* out){
  unsigned char* l = lv_light + s->light + (ly * (s->w * LUXELS_PER_M + 1) + k0) * 3;
  while (n > 0){
    out[0] = (l[0] << 16) | l[2];
    out[1] = l[1] << 16;
    out += 2;
    l += 3;
    n--;
  }
}

/* Light and draw rows r0..r1 and runs k0..k1 of the first level. r0 and r1 are
 * multiples of RUN. */
static void light_rows(struct LevelSurface* s, int r0, int r1, int k0, int k1){
  static unsigned below[ROW_CORNERS];
  static unsigned above[ROW_CORNERS];
  static unsigned light[ROW_CORNERS];
  unsigned own[10];
  int n = k1 - k0 + 1;
  unsigned short* line = atlas_at(s, 0, 0) + r0 * ATLAS_ROW;
  for (int r = r0; r < r1; r++){
    int fy = 2 * (r & (RUN - 1)) + 1;            /* sixteenths of a luxel */
    if (fy == 1){
      luxel_row(s, r / RUN, k0, n, below);
      luxel_row(s, r / RUN + 1, k0, n, above);
    }
    span_mix(light, below, above, 16 - fy, fy, 2 * n);
    int tv = r / TILE;
    unsigned char* mats = lv_tiles + s->tiles + tv * s->w;
    int v_cell = s->c0 + tv;
    int vv = v_cell >> 1;
    int tex_row = ((v_cell & 1) * TILE + (r & (TILE - 1))) * TEX_SIDE;
    int k = k0;
    while (k < k1){
      int tu = k / LUXELS_PER_M;
      int end = fx_min((tu + 1) * LUXELS_PER_M, k1);
      int mat = mats[tu];
      unsigned short* dst = line + k * RUN;
      if (mat == MAT_NONE){
        /* An opening: only a stray pixel along its rim can ever show it. */
        for (int i = (end - k) * RUN; i > 0; i--) *dst++ = 0;
      } else {
        int uu = (s->b0 + tu) >> 1;
        int pick = (uu * 7 + vv * 13 + ((uu * vv) >> 1) + s->dir * 3) & (VARIANTS - 1);
        int tex_col = ((s->b0 + tu) & 1) * TILE + (k & (LUXELS_PER_M - 1)) * RUN;
        unsigned* src = materials + (mat * VARIANTS + pick) * TEX_WORDS + (tex_row + tex_col) * 2;
        unsigned* from = light + (k - k0) * 2;
        if (self_lit[mat]){
          unsigned l = self_lit[mat];
          for (int i = 0; i < 10; i += 2){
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
static void paint_decals(int surf, int r0, int r1, int k0, int k1){
  struct LevelSurface* s = &lv_surfs[surf];
  int u0 = k0 * RUN;
  int u1 = k1 * RUN;
  for (int i = 0; i < lv->ndecal; i++){
    struct LevelDecal* d = &lv_decals[i];
    if (d->surf != surf) continue;
    int scale = d->scale;
    int half = (DECAL_SIDE / 2) * scale;
    if (d->c + half <= r0 || d->c - half >= r1 || d->b + half <= u0 || d->b - half >= u1) continue;
    int which = d->pic + decal_on[i];
    if (which >= decal_count) continue;
    unsigned short* pic = decal_pic + which * DECAL_SIDE * DECAL_SIDE;
    int* box = decal_box[which];
    int rot = d->rot;
    for (int r = fx_max(r0, d->c - half); r < fx_min(r1, d->c + half); r++){
      unsigned short* dst = atlas_at(s, 0, 0) + r * ATLAS_ROW;
      unsigned char* lux = lv_light + s->light + ((r + RUN/2) / RUN) * (s->w * LUXELS_PER_M + 1) * 3;
      for (int u = fx_max(u0, d->b - half); u < fx_min(u1, d->b + half); u++){
        /* Back to the picture as it was drawn. */
        int x = (u - d->b + half) / scale;
        int y = (r - d->c + half) / scale;
        if (d->flip) x = DECAL_SIDE - 1 - x;
        for (int k = 0; k < rot; k++){
          int t = x;
          x = y;
          y = DECAL_SIDE - 1 - t;
        }
        if (x < box[0] || y < box[1] || x >= box[2] || y >= box[3]) continue;
        int c = pic[y * DECAL_SIDE + x];
        if ((c & DECAL_CLEAR) == DECAL_CLEAR) continue;
        if (d->ink) c = d->ink;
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
  int rows = s->h * TILE;
  int cols = s->w * TILE;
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
  for (int m = 0; m < MIP_COUNT; m++){
    unsigned short* from = atlas_at(s, 0, m);
    unsigned short* to = atlas_at(s, 1, m);
    int a0 = u0 >> m;
    int a1 = u1 >> m;
    int b0 = v0 >> m;
    int b1 = v1 >> m;
    int n = TILE >> m;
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
    draw_border(to, m, (s->w * TILE) >> m, (s->h * TILE) >> m, a0, a1, b0, b1);
  }
}

void surf_job(int job){
  struct SurfJob* j = &jobs[job];
  struct LevelSurface* s = &lv_surfs[j->surf];
  if (j->turned){
    turn(s, j->r0, j->r1, 0, s->h * TILE);
    return;
  }
  int runs = s->w * LUXELS_PER_M;
  light_rows(s, j->r0, j->r1, 0, runs);
  paint_decals(j->surf, j->r0, j->r1, 0, runs);
  draw_levels(s, j->r0, j->r1, 0, runs);
}

/* Redraw the part of a wall that a mark covers with either of two pictures. */
static void repaint(struct LevelDecal* d, int was, int now){
  struct LevelSurface* s = &lv_surfs[d->surf];
  /* How far the painted part reaches from its middle, however it is turned. */
  int reach = 0;
  for (int k = 0; k < 2; k++){
    int* box = decal_box[k ? now : was];
    for (int i = 0; i < 2; i++) reach = fx_max(reach, fx_max(DECAL_SIDE/2 - box[i], box[i+2] - DECAL_SIDE/2));
  }
  reach *= d->scale;
  int r0 = fx_max(d->c - reach, 0) & ~15;
  int r1 = fx_min((d->c + reach + 15) & ~15, s->h * TILE);
  int k0 = (fx_max(d->b - reach, 0) & ~15) / RUN;
  int k1 = fx_min((d->b + reach + 15) & ~15, s->w * TILE) / RUN;
  if (r0 >= r1 || k0 >= k1) return;
  light_rows(s, r0, r1, k0, k1);
  paint_decals(d->surf, r0, r1, k0, k1);
  draw_levels(s, r0, r1, k0, k1);
  if (s->tcol >= 0) turn(s, k0 * RUN, k1 * RUN, r0, r1);
}

int surf_signals(int* on, int most){
  for (int i = 0; i < lv->ndecal; i++){
    struct LevelDecal* d = &lv_decals[i];
    if (!d->signal) continue;
    int was = decal_on[i];
    int now = on[d->signal];
    if (was == now || now < 0 || d->pic + now >= decal_count) continue;
    if (most-- == 0) return 1;
    decal_on[i] = now;
    repaint(d, d->pic + was, d->pic + now);
  }
  return 0;
}
