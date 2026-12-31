/* The renderer: from the world to the fan, from the fan to the picture.
 *
 * Each column of the fan (geo.h, "the view") is one ray across the map, stepped from
 * column of blocks to column of blocks so that every border is crossed exactly. In
 * each the rows of the fan that are still free meet what stands there: the floor eats
 * the lowest of them from below, the ceiling the highest from above, and whatever is
 * in between is met by the general path. Rows that hit something are drawn and never
 * touched again, so the fan is filled from front to back and nothing is drawn twice.
 * Which rows hit is read from the ray table instead of projecting heights: the
 * marching is all compares, adds and loads.
 *
 * For a run of solid blocks [a, b) in a column of the map entered at distance d_in
 * and left at d_out, a descending row (below the horizon) hits it when its ray is
 * below b at d_out and not below a at d_in: its front wall if it is below b already
 * at d_in, else its top. An ascending row hits it when its ray is below b at d_in and
 * not below a at d_out: the wall if it is not below a at d_in, else its bottom.
 * "Distance" is always the ray's own parameter d, in the units of its band.
 *
 * Light. A face has a brightness and an openness at each of its corners (geo.h); a
 * strip of a face gets them where it begins and where it ends, there the light of the
 * player's lamp is added by distance, and in between brightness runs evenly from row
 * to row. The threshold that turns it into one of 32 levels differs in a pattern of
 * two by two pixels.
 *
 * This file is the C version of everything; gfx.s takes over the hot paths with
 * identical arithmetic. */
#include "geo.h"
#include "plat.h"
#include "assets.h"
#include "terra.h"

unsigned short* g_fan;
unsigned short* g_depth;
int g_render_plain;
int g_render_step;
int render_twins;
int defer_twins;

/* Move the boundary for borrowing the neighbour's colour and depth.
 * Keep mip, texture, fog and horizon distances independent of motion.
 * Underwater the view range is halved, with a three-block near field. */
static int air_share[DETAIL_STEPS] = {AIR_TEX_DIST, 16 * FIX_ONE, 8 * FIX_ONE, 3 * FIX_ONE};
static int water_share[DETAIL_STEPS] = {WATER_TEX_DIST, 8 * FIX_ONE, 4 * FIX_ONE, 3 * FIX_ONE};
static int share_from;
/* Fade the bed out over a band eight blocks wide. From higher up,
 * bring that band four blocks closer per block climbed, stopping
 * where textures give way to their mean colour. */
#define SEA_FADE_SHIFT 19
#define SEA_APPROACH 4
static int sea_distance;
static int sea_rows;
static unsigned short sea_palette[SHADE_LEVELS];

/* Separate stretches of free rows that a column of the fan can have. */
#define IV_MAX 14
#define WET_CELLS 5                  /* longest continuous water strip, in cells */
/* A ray whose part along an axis is smaller than this never crosses that axis's
 * borders: its reciprocal would not fit. */
#define RAY_AXIS_MIN 64
/* From here on, in true distance, faces are drawn from the pictures at half size. */
#define MIP_DISTANCE 720896          /* 11 blocks */
/* The darkest and the brightest a pixel gets, of 0..255: what the levels, their
 * threshold and the rounding of the steps need to stay inside 32 levels. */
#define DIM 4
#define BRIGHT 248

/* What is drawn right now: the constants of picture and band, one ray, its free
 * rows. */
struct Col {
  int cam_x;
  int cam_y;
  int cam_z;
  int split;                         /* rows from here on descend */
  int row_lo;                        /* the band's rows */
  int row_hi;
  int cos_pitch;
  int sin_pitch;
  unsigned depth_scale;
  /* The ray. */
  int col;                           /* column of the fan */
  int rx;                            /* its direction, 16.16 */
  int rz;
  int length;                        /* true distance per unit of d, 16.16 */
  int lamp_reach;                    /* index into Lighting.lamp per unit of d, for MULH */
  int max_dist;
  int tex_dist;
  int mip_dist;
  int side_x;                        /* distance to the next border along x, along z */
  int side_z;
  int delta_x;                       /* and from one to the next */
  int delta_z;
  int step_x;                        /* to the next cell */
  int step_z;
  int jump_x;                        /* from a border entry to the same place in the next tile */
  int jump_z;
  /* For the pictures of floors: the way inside a cell is measured along the axis the
   * ray moves faster on, where a cell is one block across in every band. rx8 and rz8
   * are the direction over its larger part, in 1/128; flat_scale is that larger part
   * times 128, so that MULHU(distance, flat_scale) is the way in 1/128 blocks. */
  int rx8;
  int rz8;
  int flat_scale;
  /* Where it is. */
  int cell;
  int d_entry;
  int d_exit;
  int entered;                       /* -1 the first cell, 0 through an x face, 1 through a z face */
  /* The free rows: stretches [iv_top[i], iv_bot[i]) for i from `lowest`, the one
   * nearest to the bottom of the view, to `highest`. */
  int lowest;
  int highest;
  int iv_top[IV_MAX];
  int iv_bot[IV_MAX];
  /* Where its pixels and their depths go. */
  unsigned short* out;
  unsigned short* deep;
  /* The surface of water the ray is over or under: its height, 0 for none, where and
   * at what distance that began, and for how many cells it has gone on. */
  int wet;
  int wet_d;
  int wet_cell;
  int wet_cells;
};

/* What belongs to the process. */
#define TABLE_WORDS 306              /* space left for two byte tables or four arrays of cached plane words */
#define HOT_TILES (TABLE_WORDS * 2)
#define PLANE_SLOTS 64
struct Hot {
  struct Col col;
  struct Lighting light;
  /* The threshold of a pixel by the last bits of its column and row. */
  int dither[4];
  unsigned scratch[16];             /* assembly strip temporaries, private to this worker */
  int sea_cut;                      /* first distant sea cell, or beyond the horizon */
  unsigned char* mean_base;
  unsigned char* shine_base;
  unsigned* ray_base;               /* plane zero of this worker's view */
  /* Avoid walking pages of global variables for every strip. A packed
   * block descriptor is side tile | two-wide flag << 10 | solid << 11
   * | look << 12. The fast wall loop needs one bit for solidity. The
   * transparent pass needs the full blend or cutout classification. */
  void* march;
  void* shade;
  void* fog;
  void* view;
  void* vert;
  void* day;
  unsigned char* vox;
  void* textures;
  void* mips;
  void* face;
  unsigned short sides[256];
  /* 256 + entry (0..128) + displacement (-255..255) fits in 640 bytes. */
  unsigned char sat_u[640];
  unsigned char sat_v[640];
  unsigned tables[TABLE_WORDS];
  unsigned* planes;
  struct Block* blocks;
  unsigned char* source;
  int range_limit;                   /* actual horizon after a sharing stop */
  unsigned short* far;              /* air cache, NULL for underwater shades */
  unsigned short* lite;             /* air light for mid-distance sides */
  unsigned char* pairs;             /* run lists for the complex path */
  int plain;                        /* C or diagnostic pass for this picture */
  unsigned short* fan;
  unsigned short* depth;
  unsigned short* sky;
};
static struct Hot* hot;

/* The live Col is always the first field of this worker's Hot. Get
 * these bases from the same page as the ray instead of the separate
 * pages containing the world and view globals. */
#define WORK(c) ((struct Hot*)(c))
#define LOOK_AT(c,b) (WORK(c)->sides[b] >> 12)
#define REACH_AT(c,r,h) (WORK(c)->ray_base[((h) << RAY_ROWS_SHIFT) + (r)])
#include "gfx_defs.h"
#include "far.h"

#ifndef GEO_HOST
/* Refuse a mismatched assembly object before an offset can become a bad store. */
static int check_layout(void){
  int i = 0;
  if (gfx_layout[i++] != (int)&hot->col.cam_x - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.cam_y - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.cam_z - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.split - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.row_lo - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.row_hi - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.cos_pitch - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.sin_pitch - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.depth_scale - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.col - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.rx - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.rz - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.length - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.lamp_reach - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.max_dist - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.tex_dist - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.mip_dist - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.side_x - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.side_z - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.delta_x - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.delta_z - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.step_x - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.step_z - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.jump_x - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.jump_z - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.rx8 - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.rz8 - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.flat_scale - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.cell - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.d_entry - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.d_exit - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.entered - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.lowest - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.highest - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.iv_top - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.iv_bot - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.out - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.deep - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.wet - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->col.wet_cells - (int)hot) return -1;
  if (gfx_layout[i++] != WET_CELLS) return -1;
  if (gfx_layout[i++] != (int)&hot->light.sun_hue - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->light.lamp_scale - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->light.tex_dist - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->light.fog_shift - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->light.sun - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->light.glow - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->light.open - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->light.lamp - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->dither - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->scratch - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->sea_cut - (int)hot) return -1;
  if (gfx_layout[i++] != TERRA_SEA) return -1;
  if (gfx_layout[i++] != (int)&hot->ray_base - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->march - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->shade - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->fog - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->view - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->vert - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->day - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->vox - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->textures - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->mips - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->face - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->sides - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->sat_u - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->sat_v - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->mean_base - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->shine_base - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->far - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->range_limit - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->lite - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->pairs - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->planes - (int)hot) return -1;
  if (gfx_layout[i++] != (int)&hot->blocks - (int)hot) return -1;
  if (gfx_layout[i++] != PLANE_SLOTS || 4 * PLANE_SLOTS > TABLE_WORDS) return -1;
  if (gfx_layout[i++] != sizeof(struct Block)) return -1;
  if (gfx_layout[i++] != (int)&g_blocks[0].many - (int)g_blocks) return -1;
  if (gfx_layout[i++] != VIEW_H * 4 || gfx_layout[i] != 1 << FAN_COL_SHIFT) return -1;
  return 0;
}
#endif

/* The camera's level axes, and the ray of the fan's column 0 in the band that is set. */
static int forward_x;
static int forward_z;
static int ray_step_x;
static int ray_step_z;
static int ray0_x;
static int ray0_z;
static int band_set;
static int heading_from;             /* of the piece of work in hand: where its first column looks */
static int heading_step;             /* and by how much the one after its last looks elsewhere */

void render_blocks(void){
  if (!hot) return;
  for (int i = 0; i < 256; ++i){
    hot->sides[i] = (unsigned short)(g_blocks[i].tile[1] | ((g_blocks[i].many & 2) << 9) |
                                   (DRAWN(i) ? 2048 : 0) | (g_look[i] << 12));
  }
}

/* Allocate a private working page and shared fan and depth buffers. */
int render_init(void){
  hot = (struct Hot*)plat_alloc(sizeof(struct Hot));
  g_fan = (unsigned short*)plat_shared_pages(FAN_BYTES);
  g_depth = (unsigned short*)plat_shared_pages(FAN_BYTES);
  if (!hot || !g_fan || !g_depth) return -1;
#ifndef GEO_HOST
  if (sizeof(struct Hot) > 4096 || check_layout()){
    plat_log("geode2 render_init: verify Hot and View offsets in gfx.s\n", NULL);
    return -1;
  }
#endif
  render_blocks();
  for (int i = 0; i < 640; ++i){
    int texel = fx_clamp((i - 256) >> 3, 0, 15);
    hot->sat_u[i] = (unsigned char)(texel << 4);
    hot->sat_v[i] = (unsigned char)texel;
  }
  hot->dither[0] = 64;
  hot->dither[1] = 320;
  hot->dither[2] = 448;
  hot->dither[3] = 192;
  return 0;
}

/* ---- light on a strip ---- */

/* Between two pairs of brightness | openness << 16, t of 256. */
#define BLEND(a, b, t) ((((((a) << 8) + ((b) - (a)) * (unsigned)(t))) >> 8) & 0x00FF00FF)

/* A corner of g_face as brightness | openness << 16 for a face looking that way. */
static unsigned face_word(unsigned byte, int face){
  return (byte & 0xFC) | (unsigned)hot->light.open[face * 4 + (byte & 3)] << 16;
}

/* The same from a corner of g_vert, and the hue of its light. */
static unsigned vert_word(int v, int day, int face, int* hue){
  int glow = hot->light.glow[VERT_GLOW(v)];
  int sun = hot->light.sun[VERT_SUN(v)] * day >> 8;
  int bright;
  if (sun > glow){
    *hue = hot->light.sun_hue;
    bright = sun + (glow >> 1);
  } else {
    *hue = VERT_HUE(v);
    bright = glow + (sun >> 1);
  }
  return (unsigned)fx_min(bright, 255) | (unsigned)hot->light.open[face * 4 + VERT_OPEN(v)] << 16;
}

/* The brightness of the light in the air of a cell, and its hue. */
static int air_light(int cell, int y, int* hue){
  int lite = g_lite[(cell << COLUMN_SHIFT) + y];
  if (lite & LITE_BLOCKED) return 0;
  return (int)(vert_word(LITE_GLOW(lite) * 2 | LITE_HUE(lite) << 6 | LITE_SUN(lite) << 10, g_day[cell], FACE_TOP, hue) & 255);
}

/* The player's lamp at a place d along the ray, dy above or below the eye (16.16). */
static int lamp_at(struct Col* c, int d, int dy){
  int out = MULH(d, c->lamp_reach);
  int up = (fx_abs(dy) >> 13) * hot->light.lamp_scale >> 8;
  int i = out > up ? out + (up >> 2) + (up >> 3) : up + (out >> 2) + (out >> 3);
  return i > 255 ? 0 : hot->light.lamp[i];
}

/* What is seen of a light of brightness | openness << 16 together with the lamp's. */
static int lit(unsigned word, int lamp){
  int b = (int)(word & 255);
  int sum = b > lamp ? b + (lamp >> 1) : lamp + (b >> 1);
  int seen = sum * (int)(word >> 16) >> 8;
  return seen < DIM ? DIM : seen > BRIGHT ? BRIGHT : seen;
}

/* The shade rows for a light of this hue of which the lamp is so much: its share in
 * thirds, rounded up in one column and down in the next. */
static unsigned short* shade_for(struct Col* c, int hue, int bright, int lamp){
  int share = c->col & 1 ? lamp + (lamp >> 1) : lamp - (lamp >> 2);
  int mix = share * 5 < bright ? 0 : share < bright ? 1 : share < bright * 5 ? 2 : 3;
  return g_shade + ((mix * HUES + hue) << 13);
}

/* A number that is the same whenever this block's face is drawn: 0..255. */
static int grain(int cell, int y){
  unsigned h = ((unsigned)cell << 7 | (unsigned)y) * 2654435761u;
  h = (h ^ (h >> 15)) * 2246822519u;
  return (int)(h >> 24);
}

/* Distance is the only view-dependent part of a cached air colour. */
static int fogged(struct Col* c, int colour){
  int fog = (FXMUL(c->d_entry, c->length) - hot->light.tex_dist) >> hot->light.fog_shift;
  if (fog <= 0) return colour;
  return g_fog[(fx_min(fog, FOG_LEVELS - 1) << 12) + colour];
}

/* The one colour of a face that is far away. */
static int far_colour(struct Col* c, int bright, int hue, int tile, int y){
  int chance = grain(c->cell, y);
  int level = fx_min((bright + (chance & 7)) >> 3, SHADE_LEVELS - 1);
  int texel = g_tile_mean[tile];
  if (g_tile_shine[tile] && (chance & 0x30) == 0) texel = g_tile_shine[tile];
  int colour = g_shade[((hue * SHADE_LEVELS + level) << 8) + texel];
  return fogged(c, colour);
}

/* A colour that tells every face apart (g_render_plain = 2). */
static int face_colour(int cell, int y, int face){
  unsigned h = (unsigned)cell * 2654435761u + (unsigned)y * 40503u + (unsigned)face * 9176u;
  return (int)((h >> 12) & 0x0FFF);
}

/* ---- drawing strips ---- */

/* One colour and one depth for rows r0, r0 - 1, ... */
static void fill(struct Col* c, int r0, int n, int colour, int d){
  unsigned short* dst = c->out + r0;
  unsigned short* deep = c->deep + r0;
  int depth = d >> DEPTH_SHIFT;
  for (; n > 0; --n){
    *dst-- = (unsigned short)colour;
    *deep-- = (unsigned short)depth;
  }
}

/* A floor or a ceiling at height `plane` in rows r0, r0 - 1, ...: the light of its
 * four corners (as in g_face), its tile and the hue of its light. */
static void flat(struct Col* c, int r0, int n, int plane, int top, unsigned corners, int tile, int hue){
#ifndef GEO_HOST
  if (!WORK(c)->plain){
    gfx_flat(c, r0, n, plane, top, corners, tile, hue);
    return;
  }
#endif
  int face = top ? FACE_TOP : FACE_BOTTOM;
  /* The deep under the world and the sky over it are not drawn. */
  if (plane == 0 || plane == MARCH_SKY) return;
  if (g_render_plain == 2){
    fill(c, r0, n, face_colour(c->cell, top ? plane - 1 : plane, face), c->d_entry);
    return;
  }
  if (c->d_entry >= c->tex_dist){
    int bright = (int)(corners & 0xFC) * hot->light.open[face * 4 + (int)(corners & 3)] >> 8;
    fill(c, r0, n, far_colour(c, bright, hue, tile, plane), c->d_entry);
    return;
  }

  /* Where the ray came into the cell, in 1/128 blocks. */
  int ex;
  int ez;
  if (c->entered == 0){
    ex = c->step_x > 0 ? 0 : 128;
    ez = ((c->cam_z + FXMUL(c->d_entry, c->rz)) & FIX_MASK) >> 9;
  } else if (c->entered == 1){
    ex = ((c->cam_x + FXMUL(c->d_entry, c->rx)) & FIX_MASK) >> 9;
    ez = c->step_z > 0 ? 0 : 128;
  } else {
    ex = (c->cam_x & FIX_MASK) >> 9;
    ez = (c->cam_z & FIX_MASK) >> 9;
  }

  /* Light at the first row and at the last; of a short strip only in its middle. */
  unsigned w0 = face_word(corners & 255, face);
  unsigned w1 = face_word((corners >> 8) & 255, face);
  unsigned w2 = face_word((corners >> 16) & 255, face);
  unsigned w3 = face_word(corners >> 24, face);
  unsigned* reach = &RAY_AT(r0, plane);
  int dy = (plane << FIX_SHIFT) - c->cam_y;
  int level = 0;
  int slope = 0;
  unsigned short* shade = NULL;
  for (int end = 0; end < 2; ++end){
    int at = n <= 3 ? n >> 1 : end == 0 ? 0 : n - 1;
    int d = (int)reach[-at];
    int way = (int)MULHU((unsigned)(d - c->d_entry), (unsigned)c->flat_scale) & 255;
    int x = fx_clamp(ex + ((way * c->rx8) >> 7), 0, 128) << 1;
    int z = fx_clamp(ez + ((way * c->rz8) >> 7), 0, 128) << 1;
    unsigned near = BLEND(w0, w1, x);
    unsigned far = BLEND(w2, w3, x);
    unsigned word = BLEND(near, far, z);
    int lamp = lamp_at(c, d, dy);
    int seen = lit(word, lamp) << 6;
    if (end == 0){
      level = seen;
      shade = shade_for(c, hue, (int)(word & 255), lamp);
      if (n <= 3) break;
    } else slope = (seen - level) / (n - 1);
  }

  unsigned short* dst = c->out + r0;
  unsigned short* deep = c->deep + r0;
  int small = c->d_entry >= c->mip_dist;
  unsigned char* texels = small ? g_mips + tile * 64 : g_textures + tile * 256;
  int* threshold = &hot->dither[(c->col & 1) * 2];
  for (int i = 0; i < n; ++i){
    int d = (int)*reach;
    int way = (int)MULHU((unsigned)(d - c->d_entry), (unsigned)c->flat_scale) & 255;
    int u = hot->sat_u[256 + ex + ((way * c->rx8) >> 7)];
    int v = hot->sat_v[256 + ez + ((way * c->rz8) >> 7)];
    int texel = small ? texels[((u >> 2) & 0x38) + (v >> 1)] : texels[u + v];
    *dst = shade[(((level + threshold[(r0 - i) & 1]) & 0x3E00) >> 1) + texel];
    *deep = (unsigned short)(d >> DEPTH_SHIFT);
    dst -= 1;
    deep -= 1;
    reach -= 1;
    level += slope;
  }
}

/* The cell the ray was in before this one. */
static int cell_before(struct Col* c){
  int back = c->cell - (c->entered == 0 ? c->step_x : c->step_z);
  /* The ray entered from inside the world. Along the crossing axis
   * the two border indices can only be tile guards, never world edges. */
  int edge = (c->entered == 0 ? back : back / TILE_STRIDE) & (TILE_STRIDE - 1);
  if (!edge || edge == TILE_STRIDE - 1) back = c->entered == 0 ? JUMP_X(back, -c->jump_x) : JUMP_Z(back, -c->jump_z);
  return back;
}

/* The front wall of the current cell in rows r0, r0 - 1, ... It belongs to a run that
 * spans the heights [lo, hi). */
static void wall(struct Col* c, int r0, int n, int lo, int hi){
#ifndef GEO_HOST
  if (!WORK(c)->plain){
    gfx_wall(c, r0, n, lo, hi);
    return;
  }
#endif
  int cell = c->cell;
  int d = c->d_entry;
  int d3 = d << 3;
  int face = c->entered == 0 ? FACE_X : FACE_Z;
  if (c->entered < 0){
    /* The eye is inside this run: there is nothing to see. */
    fill(c, r0, n, 0, d);
    return;
  }
  if (hi <= lo) return;
  if (g_render_plain != 2 && d >= c->tex_dist && hot->far &&
      !(g_face[(cell << FACE_SHIFT) + 2] & FACE_COLOUR)){
    fill(c, r0, n, fogged(c, 0), d);
    return;
  }
  int lo_fix = lo << FIX_SHIFT;
  int hi_fix = (hi << FIX_SHIFT) - 1;
  int before = cell_before(c);
  unsigned char* vox = g_vox + (cell << COLUMN_SHIFT);
  unsigned char* front = g_vox + (before << COLUMN_SHIFT);
  int day = g_day[before];

  /* Along the wall: the place in the block, 0..255, and whether the block is an odd
   * one, for the pictures that cover two. That is read from the cell's number, for
   * the place may be rounded over the edge into the next block; then it is held. */
  int along = c->entered == 0 ? c->cam_z + FXMUL(d, c->rz) : c->cam_x + FXMUL(d, c->rx);
  int odd = (c->entered == 0 ? cell >> 5 : cell) & 1 ^ 1;
  int in = (along >> 8) & 255;
  if (((along >> FIX_SHIFT) & 1) != odd) in = in < 128 ? 255 : 0;
  int u = in >> 4;
  int part = odd;
  /* The pictures run from the viewer's left to right on every face. */
  if (c->entered == 0 ? c->step_x < 0 : c->step_z > 0){
    u = 15 - u;
    part ^= 1;
  }
  /* The corners of the face: two columns of g_vert. */
  int first = cell;
  if (c->entered == 0 ? c->step_x < 0 : c->step_z < 0) first += c->entered == 0 ? 1 : TILE_STRIDE;
  unsigned short* left = g_vert + (first << COLUMN_SHIFT);
  unsigned short* right = g_vert + ((first + (c->entered == 0 ? TILE_STRIDE : 1)) << COLUMN_SHIFT);

  /* Use the same ray slope for the endpoints and every wall sample. A ray
   * gets here through air, so an endpoint rounded into solid ground
   * in front belongs to the nearest block that is free. */
  int far = d >= c->tex_dist;
  int end = r0 - n;
  int h = c->cam_y + MULH(d3, g_view->tau[r0]);
  int y = fx_clamp(h, lo_fix, hi_fix) >> FIX_SHIFT;
  while (DRAWN(front[y]) && y < hi - 1) y += 1;
  int last = end + 1;
  h = c->cam_y + MULH(d3, g_view->tau[last]);
  int y_end = fx_clamp(h, lo_fix, hi_fix) >> FIX_SHIFT;
  while (y_end > y && DRAWN(front[y_end])) y_end -= 1;

  unsigned short* dst = c->out + r0;
  unsigned short* deep = c->deep + r0;
  int depth = d >> DEPTH_SHIFT;
  int r = r0;
  if (far || g_render_plain == 2){
    int colour = 0;
    int shown = -1;
    for (; r > end; --r){
      h = c->cam_y + MULH(d3, g_view->tau[r]);
      while (y < y_end && h >= (y + 1) << FIX_SHIFT) y += 1;
      if (y != shown){
        shown = y;
        if (g_render_plain == 2) colour = face_colour(cell, y, face);
        else if (hot->far) colour = fogged(c, hot->far[(cell << COLUMN_SHIFT) + y]);
        else {
          int hue;
          unsigned word = vert_word(left[y], day, face, &hue);
          struct Block* b = &g_blocks[vox[y]];
          int tile = b->tile[1] + (b->many & 2 ? part + 2 * ((y & 1) ^ 1) : 0);
          colour = far_colour(c, (int)(word & 255) * (int)(word >> 16) >> 8, hue, tile, y);
        }
      }
      *dst-- = (unsigned short)colour;
      *deep-- = (unsigned short)depth;
    }
    return;
  }

  /* Block by block upwards. `low` is what is seen at the block's bottom edge, `high`
   * at its top edge. */
  int small = d >= c->mip_dist;
  /* A mipmapped wall block uses one air sample and the lamp at its
   * centre. Keep the face orientation and texture, including cutouts.
   * Round down so an unlit ordinary block stays black. */
  if (small){
    unsigned short* air = g_lite + (before << COLUMN_SHIFT);
    while (r > end){
      int hue = 0;
      unsigned word = vert_word(((air[y] & 0x1FFF) << 1) | 0xC000, day, face, &hue);
      int lamp = lamp_at(c, d, (y << FIX_SHIFT) + FIX_HALF - c->cam_y);
      int level = lit(word, lamp) >> 3;
      unsigned short* shade = shade_for(c, hue, (int)(word & 255), lamp) + level * 256;
      struct Block* block = &g_blocks[vox[y]];
      int tile = block->tile[1] + (block->many & 2 ? part + 2 * ((y & 1) ^ 1) : 0);
      unsigned char* texels = g_mips + tile * 64 + (u >> 1) * 8;
      while (r > end){
        int in_block = c->cam_y + MULH(d3, g_view->tau[r]) - (y << FIX_SHIFT);
        if (y < y_end && in_block >= FIX_ONE) break;
        int v = 7 - (fx_clamp(in_block, 0, FIX_MASK) >> 13);
        *dst-- = shade[texels[v]];
        *deep-- = (unsigned short)depth;
        r -= 1;
      }
      y += 1;
    }
    return;
  }
  int* threshold = &hot->dither[(c->col & 1) * 2];
  int hue = 0;
  int hue2 = 0;
  int lamp = lamp_at(c, d, (y << FIX_SHIFT) - c->cam_y);
  unsigned a = vert_word(left[y], day, face, &hue);
  unsigned b = vert_word(right[y], day, face, &hue2);
  unsigned word = BLEND(a, b, in);
  int low = lit(word, lamp);
  while (r > end){
    int top_y = y + 1;
    int next_lamp = lamp_at(c, d, (top_y << FIX_SHIFT) - c->cam_y);
    int next_hue = 0;
    int next_hue2 = 0;
    a = vert_word(left[top_y & 127], day, face, &next_hue);
    b = vert_word(right[top_y & 127], day, face, &next_hue2);
    unsigned next_word = BLEND(a, b, in);
    int high = lit(next_word, next_lamp);
    /* Light of two colours: the nearer corner decides, the lower one in every other
     * column. */
    int shown = c->col & 1 ? (in < 128 ? hue : hue2) : (in < 128 ? next_hue : next_hue2);
    unsigned short* shade = shade_for(c, shown, (int)((word & 255) + (next_word & 255)) >> 1, (lamp + next_lamp) >> 1);
    struct Block* block = &g_blocks[vox[y]];
    int tile = block->tile[1] + (block->many & 2 ? part + 2 * ((y & 1) ^ 1) : 0);
    unsigned char* texels = g_textures + tile * 256 + u * 16;
    int base = y << FIX_SHIFT;
    /* The exact fraction also bounds the light between its two endpoints.
     * No segment slopes, accumulated rounding or brightness clamp needed. */
    while (r > end){
      int in_block = c->cam_y + MULH(d3, g_view->tau[r]) - base;
      if (y < y_end && in_block >= FIX_ONE) break;
      int frac = fx_clamp(in_block, 0, FIX_MASK);
      int level = (low << 6) + (((high - low) * frac) >> 10);
      int v = 15 - (frac >> 12);
      int texel = texels[v];
      *dst-- = shade[(((level + threshold[r & 1]) & 0x3E00) >> 1) + texel];
      *deep-- = (unsigned short)depth;
      r -= 1;
    }
    y += 1;
    low = high;
    word = next_word;
    lamp = next_lamp;
    hue = next_hue;
    hue2 = next_hue2;
  }
}

/* The floor of the current cell, or its ceiling, from what is kept ready for it. */
static void own_flat(struct Col* c, int r0, int n, int plane, int top){
#ifndef GEO_HOST
  if (!WORK(c)->plain){
    gfx_own(c, r0, n, plane, top);
    return;
  }
#endif
  unsigned* face = g_face + (c->cell << FACE_SHIFT);
  if (hot->far && c->d_entry >= c->tex_dist && g_render_plain != 2){
    if (plane && plane != MARCH_SKY){
      int colour = top ? (int)(face[3] & 4095) : (int)(face[3] >> 16);
      fill(c, r0, n, fogged(c, colour), c->d_entry);
    }
    return;
  }
  if (top) flat(c, r0, n, plane, 1, face[0], (int)(face[2] & 1023), (int)(face[2] >> 20) & 15);
  else flat(c, r0, n, plane, 0, face[1], (int)(face[2] >> 10) & 1023, (int)(face[2] >> 24) & 15);
}

/* A floor or a ceiling of something in between: its corners are worked out here. */
static void render_other(struct Col* c, int r0, int n, int plane, int top){
#ifndef GEO_HOST
  if (!WORK(c)->plain){
    gfx_other(c, r0, n, plane, top);
    return;
  }
#endif
  static int corner[4] = {0, 128, 4096, 4224};
  int base = c->cell << COLUMN_SHIFT;
  struct Block* b = &g_blocks[WORK(c)->vox[base + (top ? plane - 1 : plane)]];
  int part = ((c->cell & 1) ^ 1) + (((c->cell >> 5) & 1) ^ 1) * 2;
  int tile = b->tile[top ? 0 : 2] + (b->many & (top ? 1 : 4) ? part : 0);
  unsigned short* v = g_vert + base + plane;
  int day = g_day[c->cell];
  int hue = 0;
  unsigned corners = 0;
  for (int i = 0; i < 4; ++i){
    unsigned w = vert_word(v[corner[i]], day, FACE_TOP, &hue);
    corners |= ((w & 0xFC) | (unsigned)VERT_OPEN(v[corner[i]])) << (i * 8);
  }
  flat(c, r0, n, plane, top, corners, tile, hue);
}

/* ---- columns with nothing between floor and ceiling ---- */

/* Let the floor, whose top is at height `top`, take the lowest free rows. */
static void meet_floor(struct Col* c, int top){
  int split = c->split;
  unsigned d_in = (unsigned)c->d_entry;
  unsigned d_out = (unsigned)c->d_exit;
  while (c->lowest <= c->highest){
    int i = c->lowest;
    int r = c->iv_bot[i] - 1;
    int first = c->iv_top[i];
    unsigned* reach = &RAY_AT(r, top);
    int r0 = r;
    if (r >= split){
      if (*reach >= d_out) return;
      while (r >= first && r >= split && *reach < d_in){
        r -= 1;
        reach -= 1;
      }
    }
    /* A wall that reaches the horizon goes on into the ascending rows. */
    if (r < split){
      while (r >= first && *reach > d_in){
        r -= 1;
        reach -= 1;
      }
    }
    if (r0 > r) wall(c, r0, r0 - r, 0, top);
    r0 = r;
    while (r >= first && r >= split && *reach < d_out){
      r -= 1;
      reach -= 1;
    }
    if (r0 > r) own_flat(c, r0, r0 - r, top, 1);
    c->iv_bot[i] = r + 1;
    if (r >= first) return;
    c->lowest = i + 1;
  }
}

/* Let the ceiling, whose underside is at height `low`, take the highest free rows. */
static void meet_ceiling(struct Col* c, int low){
  int split = c->split;
  unsigned d_in = (unsigned)c->d_entry;
  unsigned d_out = (unsigned)c->d_exit;
  while (c->lowest <= c->highest){
    int i = c->highest;
    int r = c->iv_top[i];
    int end = c->iv_bot[i];
    unsigned* reach = &RAY_AT(r, low);
    int r0 = r;
    if (r < split){
      if (d_out < *reach) return;
      while (r < end && r < split && d_in >= *reach){
        r += 1;
        reach += 1;
      }
    }
    if (r >= split){
      while (r < end && d_in <= *reach){
        r += 1;
        reach += 1;
      }
    }
    if (r > r0 && low != MARCH_SKY) wall(c, r - 1, r - r0, low, WORLD_H);
    r0 = r;
    while (r < end && r < split && d_out >= *reach){
      r += 1;
      reach += 1;
    }
    if (r > r0) own_flat(c, r - 1, r - r0, low, 0);
    c->iv_top[i] = r;
    if (r < end) return;
    c->highest = i - 1;
  }
}

/* ---- columns with something in between ---- */

/* Whether the ray of row r is below height h at distance d. */
static int below(struct Col* c, int h, int r, int d){
  unsigned reach = REACH_AT(c, r, h);
  return r >= c->split ? (unsigned)d > reach : (unsigned)d < reach;
}

/* The first row of the band whose ray is below height h at distance d, or the one
 * after its last; every row from there on is below it too. The place is estimated by
 * projecting the point and then settled by the ray table, so that it does not depend
 * on how good the estimate is. */
static int projected_row(struct Col* c, int h, int d){
  if (h >= WORLD_H) return c->row_lo;
  /* In 1/512 blocks, so that the products with 2.14 sines fit. */
  int rise = ((h << FIX_SHIFT) - c->cam_y) >> 7;
  int depth = (int)(MULHU((unsigned)d << 1, c->depth_scale) >> 7);
  int over = depth * c->cos_pitch + rise * c->sin_pitch;
  int r;
  if (over <= 0){
    r = c->sin_pitch < 0 ? c->row_lo : c->row_hi;
  } else {
    int scale = over / FOCAL;
    r = VIEW_H / 2 - (rise * c->cos_pitch - depth * c->sin_pitch) / (scale == 0 ? 1 : scale);
  }
  r = fx_clamp(r, c->row_lo, c->row_hi);
  while (r > c->row_lo && below(c, h, r - 1, d)) r -= 1;
  while (r < c->row_hi && !below(c, h, r, d)) r += 1;
  return r;
}

/* The assembly projection requires a positive distance and an actual ray plane. */
static int row_below(struct Col* c, int h, int d){
#ifndef GEO_HOST
  if (!WORK(c)->plain && d > 0 && h < WORLD_H) return gfx_row(c, h, d);
#endif
  return projected_row(c, h, d);
}

/* The runs of the current cell, and where each meets the view, as rows:
 *   under  rows from here on pass under the run without touching it
 *   over   rows before this one pass over it, or are stopped by the run above first
 * so that the rows [over, under) hit it; and within those
 *   a_in   rows from here on are below its bottom on entering the cell: ascending
 *          ones hit its underside
 *   b_in   rows from here on are below its top on entering: they hit its front wall,
 *          descending rows before it its top. */
#define RUNS_LIST 68
struct Run {
  int a;
  int b;
  int under;
  int over;
  int a_in;
  int b_in;
};
#ifndef GEO_HOST
/* Project up to eight stored pairs, plus implicit ground and sky. */
int gfx_runs(struct Col* c, struct Run* dst, unsigned char* pairs, unsigned char* limit);
#endif
static struct Run runs[RUNS_LIST];
static int run_count;

/* The stretches of rows that stay free, being collected, the lowest first. */
static int new_top[IV_MAX];
static int new_bot[IV_MAX];
static int new_count;

/* Rows [top, bot) stay free. If there are too many stretches the last ones are given
 * up and show the sky; that takes a column seen through a dozen gaps. */
static void keep_free(int top, int bot){
  if (top >= bot || new_count == IV_MAX) return;
  new_top[new_count] = top;
  new_bot[new_count] = bot;
  new_count += 1;
}

/* ---- what one sees through ----
 *
 * Glass, water, gratings: their strips are noted while the ray goes on behind them,
 * and drawn when all the rest of the column is there, the farthest first. Each is drawn
 * like any other strip into a column that belongs to the process alone and from there
 * laid over the column of the fan, where nothing nearer stands. */
#define LATE_MAX 48
#define LATE_WALL 0
#define LATE_TOP 1
#define LATE_BOTTOM 2
#define LATE_WATER 3
struct Late {
  int kind;
  int r0;
  int n;
  int lo;                            /* the wall's run, or the height of the face */
  int hi;
  int cell;
  int entered;
  int d_entry;
  int d_exit;
  int end_cell;                      /* where a surface of water ends */
};
/* The first ray may still need to lay its near surfaces over the fan
 * after the second has copied the distant background. Both lists belong
 * to this worker, and are consumed before it starts the next pair. */
static struct Late first_list[LATE_MAX];
static struct Late second_list[LATE_MAX];
static struct Late* late;
static struct Col first_ray;
static int pending;
static int water_start;
static int late_count;
static unsigned short late_out[RAY_ROWS];
static unsigned short late_deep[RAY_ROWS];

/* Keep these comparisons in the caller's instruction page. Use only
 * already computed operands, since the selected value is read twice. */
#define LESSER(a,b) ((a) < (b) ? (a) : (b))
#define GREATER(a,b) ((a) > (b) ? (a) : (b))

/* Note a strip in rows [top, bot), as far as some of them are still free. */
static void note_late(struct Col* c, int kind, int top, int bot, int lo, int hi){
  if (c->lowest > c->highest) return;
  top = GREATER(top, c->iv_top[c->highest]);
  bot = LESSER(bot, c->iv_bot[c->lowest]);
  if (top >= bot || late_count == LATE_MAX) return;
  struct Late* l = &late[late_count];
  late_count += 1;
  l->kind = kind;
  l->r0 = bot - 1;
  l->n = bot - top;
  l->lo = lo;
  l->hi = hi;
  l->cell = c->cell;
  l->entered = c->entered;
  l->d_entry = c->d_entry;
  l->d_exit = c->d_exit;
}

/* Lay the strip that stands in late_out over the column: what is a hole, or behind
 * something, is not seen; a picture with holes covers, everything else is half
 * see-through. */
static void lay_over(struct Col* c, int r0, int n, int look){
  unsigned short* out = WORK(c)->fan + FAN_AT(c->col, 0);
  unsigned short* deep = WORK(c)->depth + FAN_AT(c->col, 0);
#ifndef GEO_HOST
  if (!WORK(c)->plain){
    gfx_lay(out + r0, deep + r0, late_out + r0, late_deep + r0,
            WORK(c)->sky + r0 * 4 + (c->col & 3), n, look == LOOK_CUT);
    return;
  }
#endif
  for (int r = r0; r > r0 - n; --r){
    int pixel = late_out[r];
    if ((pixel & SKY_BIT) || late_deep[r] > deep[r]) continue;
    if (look == LOOK_CUT){
      out[r] = (unsigned short)pixel;
      deep[r] = late_deep[r];
      continue;
    }
    int under = out[r];
    if (under & SKY_BIT) under = g_sky_pix[r * 4 + (c->col & 3)];
    out[r] = (unsigned short)(((pixel & 0xEEE) + (under & 0xEEE)) >> 1);
  }
}

/* Collect the runs of the current cell. The ground is always the first and the roof
 * of the world the last, be they without any height, so that no ray gets past them. */
static void collect_runs(struct Col* c){
  unsigned char* list = g_runs + c->cell * RUN_BYTES;
  run_count = 0;
  if (list[0] != RUNS_MORE){
    if (list[0] != 0 || list[1] == 0){
      runs[0].a = 0;
      runs[0].b = 0;
      run_count = 1;
    }
    for (int i = 0; i < RUNS_MAX && list[i * 2 + 1]; ++i){
      runs[run_count].a = list[i * 2];
      runs[run_count].b = list[i * 2 + 1];
      run_count += 1;
    }
  } else {
    unsigned char* col = g_vox + (c->cell << COLUMN_SHIFT);
    int y = 0;
    if (!DRAWN(col[0])){
      runs[0].a = 0;
      runs[0].b = 0;
      run_count = 1;
    }
    while (y < WORLD_H){
      while (y < WORLD_H && !DRAWN(col[y])) y += 1;
      if (y == WORLD_H) break;
      runs[run_count].a = y;
      while (y < WORLD_H && DRAWN(col[y])) y += 1;
      runs[run_count].b = y;
      run_count += 1;
    }
  }
  if (runs[run_count - 1].b < WORLD_H){
    runs[run_count].a = MARCH_SKY;
    runs[run_count].b = WORLD_H;
    run_count += 1;
  }
}

/* Meet one stretch of free rows [yt, yb) with every run, the lowest first. Rows under
 * a run stay free, for the runs above it are higher still; rows into it are drawn;
 * rows over it are tried against the next. */
static void meet_runs(struct Col* c, int yt, int yb, int floor, int ceil){
  int lo = yb;                       /* rows [yt, lo) are not sorted yet */
  for (int k = 0; k < run_count && lo > yt; ++k){
    struct Run* run = &runs[k];
    if (run->over >= lo) continue;
    if (run->under <= yt) break;
    int hit_bot = LESSER(run->under, lo);
    int hit_top = GREATER(run->over, yt);
    keep_free(hit_bot, lo);
    if (hit_top >= hit_bot){
      lo = hit_bot;
      continue;
    }
    /* Going up: underside, front wall, top. */
    int r = hit_bot;
    int face_top = GREATER(run->a_in, hit_top);
    int face_bot = LESSER(hit_bot, c->split);
    if (face_top < face_bot){
      if (run->a == ceil) own_flat(c, face_bot - 1, face_bot - face_top, run->a, 0);
      else render_other(c, face_bot - 1, face_bot - face_top, run->a, 0);
      r = face_top;
    }
    int front = LESSER(run->b_in, r);
    int wall_top = GREATER(front, hit_top);
    if (wall_top < r && run->a != MARCH_SKY) wall(c, r - 1, r - wall_top, run->a, run->b);
    if (hit_top < wall_top){
      if (run->b == floor) own_flat(c, wall_top - 1, wall_top - hit_top, run->b, 1);
      else if (run->b < WORLD_H) render_other(c, wall_top - 1, wall_top - hit_top, run->b, 1);
    }
    lo = hit_top;
  }
  keep_free(yt, lo);
}

/* The surface of water between two distances is seen in the rows whose rays reach its
 * height in between. */
static void note_surface(int surface, int first, int last, int cell, int end_cell){
  if (first == last) return;
  /* Several bridges may split one stretch of open water into separate
   * map columns. A single interpolation suffices across neighbouring
   * strips within five blocks. Never join across a ray-sharing cut or
   * an intervening layer, and keep lighting local to this part of the
   * surface rather than spreading the lamp all the way to the horizon. */
  if (late_count > water_start){
    struct Late* prev = &late[late_count - 1];
    if (prev->kind == LATE_WATER && prev->lo == surface){
      int low = prev->r0 + 1 - prev->n;
      int high = prev->r0 + 1;
      if ((first == low && last < first) || (first == high && last > first)){
        int near = (int)RAY_AT(last < first ? high - 1 : low, surface);
        int far = (int)RAY_AT(last < first ? last : last - 1, surface);
        if (far - near <= WET_CELLS * FIX_ONE){
          prev->end_cell = end_cell;
          if (last > first) prev->r0 = last - 1;
          prev->n += (first > last ? first - last : last - first);
          return;
        }
      }
    }
  }
  if (late_count == LATE_MAX) return;
  struct Late* l = &late[late_count];
  late_count += 1;
  l->kind = LATE_WATER;
  l->r0 = GREATER(first, last) - 1;
  l->n = (first > last ? first - last : last - first);
  l->lo = surface;
  l->cell = cell;
  l->end_cell = end_cell;
}

/* Note the faces of the see-through runs of the current cell that rays go through,
 * before the solid ones take their rows. A face between two blocks of one kind is
 * none. */
static void meet_clear(struct Col* c, unsigned char* list){
  unsigned char* vox = WORK(c)->vox + (c->cell << COLUMN_SHIFT);
  int eye = c->cam_y >> FIX_SHIFT;
  int bottom = c->iv_bot[c->lowest] - 1;
  int top = c->iv_top[c->highest];
  for (int i = 0; i < RUNS_MAX && list[i * 2 + 1]; ++i){
    int a = list[i * 2];
    int b = list[i * 2 + 1];
    /* Mixed columns can have a dozen submerged boundaries. Reject a
     * run wholly outside the remaining rows before projecting either
     * end or comparing the voxels on the other side of its wall. */
    if (b < WORLD_H && !below(c, b, bottom, bottom >= c->split ? c->d_exit : c->d_entry)) continue;
    if (a && below(c, a, top, top >= c->split ? c->d_entry : c->d_exit)) break;
    int b_in = row_below(c, b, c->d_entry);
    int a_in = a == 0 ? c->row_hi : row_below(c, a, c->d_entry);
    /* The surface of water is seen from below as well. */
    if (b < WORLD_H && vox[b] == BLOCK_AIR && vox[b - 1] == BLOCK_WATER) note_surface(b, b_in, row_below(c, b, c->d_exit), c->cell, c->cell);
    else if (b <= eye && LOOK_AT(c, vox[b]) != LOOK_SOLID) note_late(c, LATE_TOP, row_below(c, b, c->d_exit), b_in, b, b);
    if (a > eye && LOOK_AT(c, vox[a - 1]) != LOOK_SOLID) note_late(c, LATE_BOTTOM, a_in, row_below(c, a, c->d_exit), a, a);
    if (c->entered < 0 || b_in >= a_in) continue;
    unsigned char* front = WORK(c)->vox + (cell_before(c) << COLUMN_SHIFT);
    int y = a;
    while (y < b){
      while (y < b && front[y] == vox[y]) y += 1;
      int from = y;
      while (y < b && front[y] != vox[y]) y += 1;
      if (from == y) break;
      note_late(c, LATE_WALL, y == b ? b_in : row_below(c, y, c->d_entry), from == a ? a_in : row_below(c, from, c->d_entry), from, y);
    }
  }
}

/* The water that the ray goes over, or under, ends here. */
static void wet_end(struct Col* c, int d, int cell){
  note_surface(c->wet, row_below(c, c->wet, c->wet_d), row_below(c, c->wet, d), c->wet_cell, cell);
  c->wet = 0;
}

/* Follow the water of a cell that has nothing else between floor and ceiling. After
 * WET_CELLS a new strip begins, so that lights are seen on it. */
static void meet_water(struct Col* c, int surface){
  if (c->wet && (c->wet != surface || c->wet_cells >= WET_CELLS)) wet_end(c, c->d_entry, c->cell);
  if (c->wet){
    c->wet_cells += 1;
    return;
  }
  c->wet = surface;
  c->wet_d = c->d_entry;
  c->wet_cell = c->cell;
  c->wet_cells = 1;
  /* Does the ray come through its side? */
  if (c->entered < 0) return;
  int before = cell_before(c);
  if (g_vox[(before << COLUMN_SHIFT) + surface - 1] == BLOCK_WATER) return;
  unsigned word = g_march[before];
  int floor = (int)MARCH_FLOOR(g_march[c->cell]);
  int from = fx_max(floor, word & MARCH_WATER ? (int)MARCH_LOW(word) : (int)MARCH_FLOOR(word));
  if (from < surface) note_late(c, LATE_WALL, row_below(c, surface, c->d_entry), row_below(c, from, c->d_entry), from, surface);
}

/* Far out, over deep water, one does not see the ground any more: there the sea is the
 * same as beyond the edge of the world, where the sky's rows show it (tables_sky). The
 * rows that meet it are left as they are, and only their depth is noted, for whatever
 * swims below. Whoever has built something on the floor of the sea sees that from afar.
 * Returns 0 where this is another water. */
static int open_sea(struct Col* c, unsigned word){
  int surface = (int)MARCH_LOW(word);
  if (surface != g_view->sea || c->d_entry < c->tex_dist || WORK(c)->vox[(c->cell << COLUMN_SHIFT) + (int)MARCH_FLOOR(word) - 1] != BLOCK_SEABED) return 0;
  if (c->wet) wet_end(c, c->d_entry, c->wet_cell);
  unsigned d_out = (unsigned)c->d_exit;
  unsigned short depth = (unsigned short)(c->d_exit >> DEPTH_SHIFT);
  while (c->lowest <= c->highest){
    int i = c->lowest;
    int r = c->iv_bot[i] - 1;
    int first = fx_max(c->iv_top[i], c->split);
    unsigned* reach = &RAY_AT(r, surface);
    while (r >= first && *reach < d_out){
      c->deep[r] = depth;
      r -= 1;
      reach -= 1;
    }
    c->iv_bot[i] = r + 1;
    if (r >= c->iv_top[i]) return 1;
    c->lowest = i + 1;
  }
  return 1;
}

/* A strip of water: the picture lies over the whole surface and moves. Return one if already blended. */
static int water_strip(struct Col* c, struct Late* l){
  static signed char wave[32] = {0, 1, 1, 2, 2, 2, 3, 3, 3, 3, 3, 2, 2, 2, 1, 1, 0, -1, -1, -2, -2, -2, -3, -3, -3, -3, -3, -2, -2, -2, -1, -1};
  unsigned* reach = &RAY_AT(l->r0, l->lo);
  int time = hot->light.water_time >> 3;
  int hue = 0;
  int end_hue = 0;
  int b_near = air_light(l->cell, l->lo, &hue);
  int b_far = l->n == 1 || l->cell == l->end_cell ? b_near : air_light(l->end_cell, l->lo, &end_hue);
  int dy = (l->lo << FIX_SHIFT) - c->cam_y;
  /* Light at the first row, which is the nearest seen from above and the farthest
   * from below, and at the last. */
  int d_first = (int)reach[0];
  int d_last = (int)reach[1 - l->n];
  int closest = LESSER(d_first, d_last);
  int lamp = lamp_at(c, closest, dy);
  int near = lit((unsigned)b_near | 0xFF0000, lamp) << 6;
  int far = l->n == 1 ? near : lit((unsigned)b_far | 0xFF0000, lamp_at(c, GREATER(d_first, d_last), dy)) << 6;
  int level = d_first <= d_last ? near : far;
  int slope = l->n > 1 ? ((d_first <= d_last ? far : near) - level) / (l->n - 1) : 0;
  unsigned short* shade = shade_for(c, hue, b_near, lamp);
  int* threshold = &hot->dither[(c->col & 1) * 2];
  unsigned char* texels = g_textures + g_blocks[BLOCK_WATER].tile[0] * 256;
  int flat_texel = g_tile_mean[g_blocks[BLOCK_WATER].tile[0]];
  unsigned char* mips = g_mips + g_blocks[BLOCK_WATER].tile[0] * 64;
#ifndef GEO_HOST
  /* The far strip uses the mean texel and one fog level. Keep that case
   * and very short strips on the ordinary late-layer path. */
  if (!hot->plain && closest < c->tex_dist && l->n >= 4){
    int at = FAN_AT(c->col, l->r0);
    hot->scratch[0] = (unsigned)(hot->fan + at);
    hot->scratch[1] = (unsigned)(hot->depth + at);
    hot->scratch[2] = (unsigned)(hot->sky + l->r0 * 4 + (c->col & 3));
    hot->scratch[3] = (unsigned)texels;
    hot->scratch[4] = (unsigned)mips;
    hot->scratch[5] = threshold[l->r0 & 1];
    hot->scratch[6] = threshold[1 - (l->r0 & 1)];
    gfx_water(c, reach, l->n, level, slope, shade, wave, time);
    return 1;
  }
#endif
  int distant = closest >= c->tex_dist;
  int fog = 0;
  if (distant) fog = fx_clamp((FXMUL(closest, c->length) - hot->light.tex_dist) >> hot->light.fog_shift, 0, FOG_LEVELS - 1);
  for (int r = l->r0; r > l->r0 - l->n; --r){
    int d = (int)*reach;
    int texel = flat_texel;
    if (!distant){
      int x = (c->cam_x + MULH(d << 4, c->rx << 12)) >> 12;
      int z = (c->cam_z + MULH(d << 4, c->rz << 12)) >> 12;
      int u = (x + wave[(z + time) & 31]) & 31;
      int v = (z + wave[(x + time * 2) & 31]) & 31;
      int tile = (u >> 4) + (v >> 4) * 2;
      texel = d >= c->mip_dist ? mips[tile * 64 + ((u & 14) << 2) + ((v & 15) >> 1)] : texels[tile * 256 + (u & 15) * 16 + (v & 15)];
    }
    int pixel = shade[(((level + threshold[r & 1]) & 0x3E00) >> 1) + texel];
    late_out[r] = fog ? g_fog[(fog << 12) + (pixel & 0xFFF)] : (unsigned short)pixel;
    late_deep[r] = (unsigned short)(d >> DEPTH_SHIFT);
    reach -= 1;
    level += slope;
  }
  return 0;
}

/* Draw what was noted, the last first. */
static void draw_late(struct Col* c, int stop){
  c->out = late_out;
  c->deep = late_deep;
  while (late_count > stop){
    late_count -= 1;
    struct Late* l = &late[late_count];
    int look = LOOK_BLEND;
    if (l->kind == LATE_WATER){
      if (water_strip(c, l)) continue;
    } else {
      c->cell = l->cell;
      c->entered = l->entered;
      c->d_entry = l->d_entry;
      c->d_exit = l->d_exit;
      int y = l->kind == LATE_TOP ? l->hi - 1 : l->lo;
      look = LOOK_AT(c, WORK(c)->vox[(l->cell << COLUMN_SHIFT) + y]);
      if (l->kind == LATE_WALL) wall(c, l->r0, l->n, l->lo, l->hi);
      else render_other(c, l->r0, l->n, l->lo, l->kind == LATE_TOP);
    }
    lay_over(c, l->r0, l->n, look);
  }
}

/* The general path: every free stretch against every run of the cell. */
static void general(struct Col* c, unsigned word){
  int d_in = c->d_entry;
  int d_out = c->d_exit;
  int eye = c->cam_y >> FIX_SHIFT;
  unsigned char* pairs = WORK(c)->pairs + c->cell * RUN_BYTES;
  if (pairs[RUNS_CLEAR + 1]) meet_clear(c, pairs + RUNS_CLEAR);
#ifndef GEO_HOST
  if (!WORK(c)->plain && d_in > 0 && d_out > 0 && pairs[0] != RUNS_MORE){
    run_count = gfx_runs(c, runs, pairs, pairs + RUNS_CLEAR);
    if (!run_count) return;
  } else
#endif
  {
    collect_runs(c);
    for (int k = 0; k < run_count; ++k){
      runs[k].a_in = runs[k].a == 0 ? c->row_hi : row_below(c, runs[k].a, d_in);
      runs[k].b_in = row_below(c, runs[k].b, d_in);
    }
    for (int k = 0; k < run_count; ++k){
      struct Run* run = &runs[k];
      /* A descending ray that is under the bottom on entering stays under it; an
       * ascending one has to be under it still on leaving. */
      run->under = run->a == 0 ? c->row_hi : run->a > eye ? row_below(c, run->a, d_out) : run->a_in;
      if (run->b > eye){
        /* Only ascending rays pass over a top that is above the eye: those that are
         * above it already on entering. */
        run->over = run->b_in;
      } else {
        /* A descending ray passes over the top if it is above it still on leaving, or if
         * it comes in at the height of the next run, which stops it instead. */
        run->over = row_below(c, run->b, d_out);
        if (k + 1 < run_count && runs[k + 1].a_in > run->over) run->over = runs[k + 1].a_in;
      }
    }
  }
  new_count = 0;
  for (int i = c->lowest; i <= c->highest; ++i) meet_runs(c, c->iv_top[i], c->iv_bot[i], (int)MARCH_FLOOR(word), (int)MARCH_CEIL(word));
  c->lowest = 0;
  c->highest = new_count - 1;
  for (int i = 0; i < new_count; ++i){
    c->iv_top[i] = new_top[i];
    c->iv_bot[i] = new_bot[i];
  }
}

/* Whether any free ray comes between the bottom of the lowest and the top of the
 * highest thing that this cell has between floor and ceiling. Descending rays are
 * lowest when they leave the cell, ascending ones when they enter it. */
static int things_matter(struct Col* c, unsigned word){
  int low_row = c->iv_bot[c->lowest] - 1;
  int high_row = c->iv_top[c->highest];
  if (!below(c, (int)MARCH_HIGH(word), low_row, low_row >= c->split ? c->d_exit : c->d_entry)) return 0;
  return !below(c, (int)MARCH_LOW(word), high_row, high_row >= c->split ? c->d_entry : c->d_exit);
}

/* Looking down on the distant sea from high above, let the surface
 * hide the bed. Only stop on open water at sea level. A roof, a higher
 * obstacle or a split interval keeps the full march. The colour uses
 * one water texel for the whole sheet, in daylight and fog like the
 * surrounding land. A change of sampling at the blending boundary can
 * close rows already under the surface, at the cell's entry distance. */
static int distant_sea(struct Col* c, unsigned word){
  if (c->highest != c->lowest || MARCH_CEIL(word) != MARCH_SKY) return 0;
  if (word & MARCH_SPECIAL){
    if (MARCH_HIGH(word) != TERRA_SEA ||
        WORK(c)->vox[(c->cell << COLUMN_SHIFT) + TERRA_SEA - 1] != BLOCK_WATER) return 0;
  } else if (!(word & MARCH_WATER) || MARCH_LOW(word) != TERRA_SEA) return 0;
  int last = c->iv_bot[c->lowest] - 1;
  if (!c->wet && (last < c->split || REACH_AT(c, last, TERRA_SEA) >= (unsigned)c->d_exit)){
    meet_ceiling(c, MARCH_SKY);
    return 1;
  }
  /* Keep the transition tied to the map. The same grain breaks up
   * the contours between adjacent levels of air fog. */
  int distance = FXMUL(c->d_entry, c->length);
  int noise = grain(c->cell, TERRA_SEA);
  if (distance - sea_distance < (noise << (SEA_FADE_SHIFT - 8))) return 0;
  if (c->wet) wet_end(c, c->d_entry, c->wet_cell);
  int bot = c->iv_bot[c->lowest];
  int start = bot;
  int top = GREATER(c->iv_top[c->lowest], c->split);
  while (bot > top && REACH_AT(c, bot - 1, TERRA_SEA) < (unsigned)c->d_exit) bot -= 1;
  if (bot < start){
    int sun = hot->light.sun[SUN_MAX] * g_day[c->cell] >> 8;
    int level = lit((unsigned)sun | 0xff0000, 0) >> 3;
    int colour = sea_palette[level];
    int fog = (distance - hot->light.tex_dist + ((255 - noise) << (AIR_FOG_SHIFT - 8))) >> AIR_FOG_SHIFT;
    if (fog > 0) colour = g_fog[(LESSER(fog, FOG_LEVELS - 1) << 12) + colour];
    fill(c, start - 1, start - bot, colour, c->d_entry);
    sea_rows += start - bot;
    c->iv_bot[c->lowest] = bot;
    if (bot == c->iv_top[c->lowest]){
      c->highest = -1;
      return 1;
    }
  }
  meet_ceiling(c, MARCH_SKY);
  return 1;
}

/* ---- the march ---- */
#ifndef GEO_HOST
/* A special cell may have a surface or kelp inside an otherwise simple
 * gap. Record these layers first, leaving all solid clipping to gfx_march.
 * Hand the pair list back in the result register after the C call. */
unsigned char* render_layers(struct Col* c, unsigned char* pairs){
  meet_clear(c, pairs + RUNS_CLEAR);
  return pairs;
}

/* Assembly calls here for water, interfering runs, and intervals split by
 * them. Keep a lone surviving interval in slot zero for the register march. */
void render_complex(struct Col* c, unsigned word){
  if (c->d_entry >= hot->sea_cut && distant_sea(c, word)) return;
  int open = (word & (MARCH_SPECIAL | MARCH_WATER)) == MARCH_WATER && open_sea(c, word);
  if (!open && (word & (MARCH_SPECIAL | MARCH_WATER)) == MARCH_WATER) meet_water(c, (int)MARCH_LOW(word));
  else if (!open && c->wet) wet_end(c, c->d_entry, c->wet_cell);
  /* gfx_march clears SPECIAL on a miss before it calls us. */
  if (open) meet_ceiling(c, (int)MARCH_CEIL(word));
  else if (word & MARCH_SPECIAL) general(c, word);
  else {
    meet_floor(c, (int)MARCH_FLOOR(word));
    meet_ceiling(c, (int)MARCH_CEIL(word));
  }
  if (c->highest == c->lowest && c->lowest){
    c->iv_top[0] = c->iv_top[c->lowest];
    c->iv_bot[0] = c->iv_bot[c->lowest];
    c->lowest = 0;
    c->highest = 0;
  }
}
#endif

/* Each item owns eight consecutive columns. The two columns of a pair
 * are therefore always drawn in order by one process, before models.
 * Record exactly which rows were free at the first column's sharing
 * boundary. Depth alone would mistake glass over distant rock for rock.
 * An edge or solid wall before the boundary leaves no rows to share. */
static int share_top[IV_MAX];
static int share_bot[IV_MAX];
static int share_count;

/* Copy completed distant pixels and their model depths together. */
static void borrow(struct Col* c, int top, int bot){
#ifndef GEO_HOST
  if (!WORK(c)->plain){
    gfx_borrow(c, top, bot);
    return;
  }
#endif
  unsigned short* src = g_fan + FAN_AT(c->col - 1, 0);
  unsigned short* depth = g_depth + FAN_AT(c->col - 1, 0);
  for (int r = top; r < bot; ++r){
    c->out[r] = src[r];
    c->deep[r] = depth[r];
  }
}

/* Called once at the first grid crossing beyond the sharing distance.
 * Only overlapping free rows are safe. Keep the remainder in the usual
 * bottom-to-top order and continue marching it from that grid crossing.
 * End a water strip exactly at the sharing boundary. Its near part
 * must remain transparent over the distant image of either ray. */
void render_cross(struct Col* c){
  c->max_dist = hot->range_limit;
  if (c->wet) wet_end(c, c->d_exit, c->cell);
  if (!(c->col & 1)){
    pending = late_count;
    water_start = late_count;
    for (int i = c->lowest; i <= c->highest; ++i){
      share_top[share_count] = c->iv_top[i];
      share_bot[share_count] = c->iv_bot[i];
      share_count += 1;
    }
    return;
  }
  /* A subtraction can split a free interval. If the worst case won't
   * fit, take the exact path instead of dropping any visible rows. */
  if (c->highest - c->lowest + 1 + share_count > IV_MAX) return;
  new_count = 0;
  for (int i = c->lowest; i <= c->highest; ++i){
    int top = c->iv_top[i];
    int bot = c->iv_bot[i];
    for (int k = 0; k < share_count && bot > top; ++k){
      int a = fx_max(top, share_top[k]);
      int b = fx_min(bot, share_bot[k]);
      if (b <= a) continue;
      keep_free(b, bot);
      borrow(c, a, b);
      bot = a;
    }
    keep_free(top, bot);
  }
  c->lowest = 0;
  c->highest = new_count - 1;
  for (int i = 0; i < new_count; ++i){
    c->iv_top[i] = new_top[i];
    c->iv_bot[i] = new_bot[i];
  }
}

/* Follow the ray until every row is drawn, or it is too far, or the world ends. */
static void march(struct Col* c){
  for (;;){
    int along_x = c->side_x < c->side_z;
    unsigned word = g_march[c->cell];
    c->d_exit = along_x ? c->side_x : c->side_z;
    if (word & MARCH_SPECIAL){
      if (word & MARCH_EDGE) return;
      if (word & MARCH_GUARD){
        c->cell = c->entered == 0 ? JUMP_X(c->cell, c->jump_x) : JUMP_Z(c->cell, c->jump_z);
        continue;
      }
    }
    if (c->d_entry < hot->sea_cut || !distant_sea(c, word)){
      int open = (word & (MARCH_SPECIAL | MARCH_WATER)) == MARCH_WATER && open_sea(c, word);
      if (!open && (word & (MARCH_SPECIAL | MARCH_WATER)) == MARCH_WATER) meet_water(c, (int)MARCH_LOW(word));
      else if (!open && c->wet) wet_end(c, c->d_entry, c->wet_cell);
      if (open) meet_ceiling(c, (int)MARCH_CEIL(word));
      else if ((word & MARCH_SPECIAL) && things_matter(c, word)) general(c, word);
      else {
        meet_floor(c, (int)MARCH_FLOOR(word));
        meet_ceiling(c, (int)MARCH_CEIL(word));
      }
    }
    if (c->lowest > c->highest || c->d_exit >= hot->range_limit) return;
    if (c->d_exit >= c->max_dist){
      render_cross(c);
      if (c->lowest > c->highest) return;
    }
    c->d_entry = c->d_exit;
    if (along_x){
      c->cell += c->step_x;
      c->side_x += c->delta_x;
      c->entered = 0;
    } else {
      c->cell += c->step_z;
      c->side_z += c->delta_z;
      c->entered = 1;
    }
  }
}

/* ---- setting up ---- */

/* Prepare for a band of the view. */
static void band_setup(struct Col* c, int index){
  struct Band* band = &g_view->band[index];
  c->row_lo = band->row0;
  c->row_hi = band->row1;
  c->depth_scale = band->depth_scale;
  ray0_x = fx_mul(forward_x, band->forward) - ray_step_x * (band->cols / 2 - 1) - ray_step_x / 2;
  ray0_z = fx_mul(forward_z, band->forward) - ray_step_z * (band->cols / 2 - 1) - ray_step_z / 2;
  band_set = index;
}

/* Begin a column of the fan at the eye, with rows [row0, row1) free. */
static void column_setup(struct Col* c, int col, int rx, int rz, int row0, int row1){
  int ax = fx_abs(rx);
  int az = fx_abs(rz);
  int frac_x = c->cam_x & FIX_MASK;
  int frac_z = c->cam_z & FIX_MASK;
  int fast = fx_max(ax, az);
  c->col = col;
  c->out = g_fan + FAN_AT(col, 0);
  c->deep = g_depth + FAN_AT(col, 0);
  c->wet = 0;
  c->rx = rx;
  c->rz = rz;
  c->length = fx_hypot(rx, rz);
  int inverse = fx_recip(c->length);
  hot->range_limit = fx_mul(hot->light.view_dist, inverse);
  c->tex_dist = fx_mul(hot->light.tex_dist, inverse);
  /* Diagnostic face IDs always trace both rays independently so truth.c
   * can still compare every fan pixel to the voxel tracer. */
  if (!(col & 1)){
    share_count = 0;
    pending = 0;
  }
  c->max_dist = g_render_plain == 2 || ((col & 1) && !share_count) ? hot->range_limit : fx_mul(share_from, inverse);
  c->mip_dist = fx_mul(MIP_DISTANCE, inverse);
  hot->sea_cut = sea_distance ? fx_mul(sea_distance, inverse) : 0x7fffffff;
  sea_rows = 0;
  c->lamp_reach = (c->length >> 5) * hot->light.lamp_scale;
  c->step_x = rx < 0 ? -1 : 1;
  c->step_z = rz < 0 ? -TILE_STRIDE : TILE_STRIDE;
  /* From a border entry over the other border and the rest of the tile's numbers. */
  c->jump_x = rx < 0 ? -(TILE_RECORDS - TILE_CELLS) : TILE_RECORDS - TILE_CELLS;
  c->jump_z = rz < 0 ? -(WORLD_TILES * TILE_RECORDS - TILE_CELLS * TILE_STRIDE)
                     : WORLD_TILES * TILE_RECORDS - TILE_CELLS * TILE_STRIDE;
  c->delta_x = ax < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_recip(ax);
  c->delta_z = az < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_recip(az);
  c->side_x = ax < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_mul(rx < 0 ? frac_x : FIX_ONE - frac_x, c->delta_x);
  c->side_z = az < RAY_AXIS_MIN ? FX_RECIP_MAX : fx_mul(rz < 0 ? frac_z : FIX_ONE - frac_z, c->delta_z);
  c->rx8 = (rx << 7) / fast;
  c->rz8 = (rz << 7) / fast;
  c->flat_scale = fast << 7;
  c->cell = CELL(c->cam_x >> FIX_SHIFT, c->cam_z >> FIX_SHIFT);
  c->d_entry = 1;
  c->entered = -1;
  c->lowest = 0;
  c->highest = 0;
  c->iv_top[0] = row0;
  c->iv_bot[0] = row1;
}

/* Snapshot the light and camera once per process per picture. */
void render_begin(struct Camera* cam){
  struct Col* c = &hot->col;
  int sin_yaw = fx_sin(cam->yaw);
  int cos_yaw = fx_cos(cam->yaw);
  copy_words((unsigned*)&hot->light, (unsigned*)g_lighting, sizeof(struct Lighting) / 4);
  g_shade = g_shades[hot->light.under];
  g_fog = g_fogs[hot->light.under];
  share_from = hot->light.under ? water_share[g_render_step] : air_share[g_render_step];
  sea_distance = 0;
  int above = cam->y - TERRA_SEA * FIX_ONE;
  if (g_block_set == SET_SAND && !hot->light.under && g_render_plain != 2 && above > FIX_ONE){
    sea_distance = fx_max(hot->light.tex_dist, hot->light.view_dist - above * SEA_APPROACH);
    /* Open water reflects the sky over a dark bed. Cache the mix
     * once per worker since only daylight and distance vary. */
    unsigned short* palette = g_shade + (hot->light.sun_hue << 13);
    int texel = g_tile_mean[g_blocks[BLOCK_WATER].tile[0]];
    for (int i = 0; i < SHADE_LEVELS; ++i){
      int surface = palette[(i << 8) + texel];
      int deep = palette[((i >> 1) << 8) + texel];
      sea_palette[i] = (unsigned short)(((surface & 0xEEE) + (deep & 0xEEE)) >> 1);
    }
  }
  c->cam_x = cam->x;
  c->cam_y = cam->y;
  c->cam_z = cam->z;
  c->split = g_view->split;
  hot->ray_base = g_view->ray;
  hot->far = hot->light.under ? NULL : g_far;
  hot->lite = g_lite;
  hot->plain = g_render_plain;
  hot->fan = g_fan;
  hot->depth = g_depth;
  hot->sky = g_sky_pix;
  hot->pairs = g_runs;
  hot->vox = g_vox;
#ifndef GEO_HOST
  hot->march = g_march;
  hot->shade = g_shade;
  hot->fog = g_fog;
  hot->view = g_view;
  hot->vert = g_vert;
  hot->day = g_day;
  hot->textures = g_textures;
  hot->mips = g_mips;
  hot->face = g_face;
  hot->blocks = g_blocks;
  /* Textures load after render_init and remain immutable. Refresh the
   * private copy if a later load replaces them. */
  if (hot->source != g_tile_mean){
    if (g_tiles <= HOT_TILES){
      hot->planes = NULL;
      hot->mean_base = (unsigned char*)hot->tables;
      hot->shine_base = hot->mean_base + HOT_TILES;
      for (int i = 0; i < g_tiles; ++i){
        hot->mean_base[i] = g_tile_mean[i];
        hot->shine_base[i] = g_tile_shine[i];
      }
    } else {
      hot->planes = hot->tables;
      hot->mean_base = g_tile_mean;
      hot->shine_base = g_tile_shine;
    }
    hot->source = g_tile_mean;
  }
  /* With a large atlas use the spare space for interior planes. Only the
   * tags need clearing. Each worker starts afresh on every picture, so
   * no sample survives edits, changes of light or reuse of a ring slot. */
  if (hot->planes) fill_words(hot->planes, 0, PLANE_SLOTS);
#endif
  c->cos_pitch = g_view->cos_pitch;
  c->sin_pitch = g_view->sin_pitch;
  forward_x = cos_yaw;
  forward_z = sin_yaw;
  /* Right is (-sin, cos): +z is to the right of somebody who looks along +x. */
  ray_step_x = -sin_yaw / FOCAL;
  ray_step_z = cos_yaw / FOCAL;
  band_set = -1;
  defer_twins = 0;
  render_twins = 0;
}

/* In the sandbox a ray through water can shade the surface, kelp and
 * bed separately. Share it in groups of four when submerged, or when
 * at least a fifth of this band's work is water rows. Count layers
 * before drawing them, so a dry view pays only for an empty list.
 * The story and the face-ID diagnostic keep their original sampling. */
#define WATER_GROUP 4
#define WATER_FRACTION 5
static int water_view(int rows){
  if (g_block_set != SET_SAND) return 0;
  if (hot->light.under) return 1;
  int water = sea_rows;
  for (int i = 0; i < late_count; ++i){
    if (late[i].kind == LATE_WATER) water += late[i].n;
  }
  return water * WATER_FRACTION >= rows;
}

/* Each item owns its columns only within the specified band of rows. */
void render_item(int index){
  render_twins = 0;
  struct Col* c = &hot->col;
  struct Item* item = &g_view->item[index];
  if (item->band != band_set) band_setup(c, item->band);
  for (int col = item->chunk * 8; col < item->chunk * 8 + 8; ++col){
    int words = (item->row1 - item->row0) / 2;
    fill_words((unsigned*)(g_fan + FAN_AT(col, item->row0)), SKY_BIT * 0x00010001u, (unsigned)words);
    fill_words((unsigned*)(g_depth + FAN_AT(col, item->row0)), DEPTH_FAR * 0x00010001u, (unsigned)words);
    column_setup(c, col, ray0_x + ray_step_x * col, ray0_z + ray_step_z * col, item->row0, item->row1);
    late = col & 1 ? second_list : first_list;
    late_count = 0;
    water_start = 0;
#ifndef GEO_HOST
    if (!hot->plain) gfx_march(c, hot->ray_base);
    else
#endif
    march(c);
    if (c->wet) wet_end(c, c->d_exit, c->cell);
    if (!g_view->sky_only && g_render_plain != 2){
      /* Between the headings of the piece's two sides the others are evenly spread, nearly. */
      if (col == item->chunk * 8){
        heading_from = fx_atan2(c->rz, c->rx);
        heading_step = (fx_atan2(c->rz + ray_step_z * 8, c->rx + ray_step_x * 8) - heading_from + 6144 & ANGLE_MASK) - 2048;
      }
      far_column(g_view, heading_from + ((col & 7) * heading_step >> 3) & ANGLE_MASK, c->length, c->out, c->deep, item->row0, item->row1, hot->range_limit - (hot->range_limit >> 4) >> DEPTH_SHIFT);
    }
    if (g_render_plain == 2) continue;
    /* Complete the left ray before copying it. No near layers can
     * remain pending for the skipped right ray. Groups start on even
     * columns and stop at this worker's boundary. Keep the four columns
     * at the crosshair independent for aiming and placing blocks. */
    if (!(col & 1) && water_view(item->row1 - item->row0)){
      int middle = g_view->band[item->band].cols / 2;
      int count = LESSER(WATER_GROUP, 8 - (col & 7));
      if (item->row0 > VIEW_H / 2 || item->row1 <= VIEW_H / 2 ||
          col + count <= middle - 2 || col >= middle + 2){
        if (late_count) draw_late(c, 0);
        pending = 0;
        /* Figure projection reads only the even columns of a pair.
         * Leave the odd ones untouched until models_item fills them.
         * A terrain-only or reference draw must fill the whole group. */
        int stride = defer_twins ? 2 : 1;
        int from = FAN_AT(col, item->row0);
        for (int i = stride; i < count; i += stride){
          int to = FAN_AT(col + i, item->row0);
          copy_words((unsigned*)(g_fan + to), (unsigned*)(g_fan + from), words);
          copy_words((unsigned*)(g_depth + to), (unsigned*)(g_depth + from), words);
        }
        for (int i = 1; i < count; i += 2) render_twins |= 1 << ((col + i) & 7);
        col += count - 1;
        continue;
      }
    }
    /* Finish the far background of the first ray now. Its front layers
     * need the original ray direction, distances and lighting after the
     * second ray has borrowed that background. Restore Col at its usual
     * address because assembly accesses Hot relative to it. */
    if (!(col & 1) && pending){
      if (late_count > pending) draw_late(c, pending);
      copy_words((unsigned*)&first_ray, (unsigned*)c, sizeof(struct Col) / 4);
    } else {
      if (late_count) draw_late(c, 0);
      if (pending){
        copy_words((unsigned*)c, (unsigned*)&first_ray, sizeof(struct Col) / 4);
        late = first_list;
        late_count = pending;
        draw_late(c, 0);
      }
    }
  }
}

/* Resolve sky and apply the perspective warp to a completed fan. */
void render_present(unsigned short* out, int row0, int row1){
  out += row0 * VIEW_W;
#ifndef GEO_HOST
  if (!g_render_plain && row0 < row1){
    /* With no tilt build_band uses exactly 320 columns and unit warp. */
    if (g_view->pitch == 0){
      gfx_level(out, g_fan + row0, g_sky_pix + row0 * 4, row1 - row0);
      return;
    }
    gfx_present(out, g_fan + row0, g_view->warp_start + row0, g_sky_pix + row0 * 4, row1 - row0);
    return;
  }
#endif
  for (int r = row0; r < row1; ++r){
    unsigned at = g_view->warp_start[r];
    unsigned step = g_view->warp_step[r];
    unsigned short* sky = &g_sky_pix[r * 4];
    for (int x = 0; x < VIEW_W; ++x){
      unsigned pixel = g_fan[FAN_AT(at >> FIX_SHIFT, r)];
      *out++ = (unsigned short)(pixel == SKY_BIT ? sky[x & 3] : pixel);
      at += step;
    }
  }
}
