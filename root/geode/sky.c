#include "game.h"
#include "plat.h"

/*
 * Things added to the picture of the view by the processes that present it
 * (parallel.c): the sun, the moon, and the stars, which go only where the
 * view shows sky, so terrain hides them the way it hides the sky; and the
 * outline of the block the player is aiming at.
 *
 * They are worked out as pixels of the view. The lights are put where the
 * view's pixels come from. For most rows that is the fan: view pixel (x, y)
 * shows one fan pixel (struct View's warp tables), so setting that one sets
 * it, and a light belongs there exactly when that fan pixel is unfilled
 * (SKY_BIT). This happens after the frame is rendered and before its rows
 * are presented. Rows that render_present fills with sky without reading
 * the fan (those above its sky_from) get theirs drawn straight onto the
 * finished rows instead.
 *
 * The outline is hidden by nothing, so it is always drawn onto the finished
 * rows. (In the fan its lines came out ragged: where a row shows a fan
 * column twice, so it showed a line's pixel.) It is black, or light grey on
 * a block too dark for black to show.
 *
 * Points are projected as the renderer projects them (geode.h, "View"): a
 * point `depth` forward of the camera, `side` to its right and `up` above
 * it, all level and upright, is first turned by the pitch into the camera's
 * own frame,
 *   ahead = depth * cos(pitch) + up * sin(pitch)
 *   above = up * cos(pitch) - depth * sin(pitch),
 * and then shows at
 *   column = VIEW_W / 2 + FOCAL * side / ahead
 *   row    = VIEW_H / 2 - FOCAL * above / ahead.
 */

#define STAR_COUNT 110
#define SUN_RADIUS 9
#define MOON_RADIUS 7

/* A disc in the sky for this frame. */
struct Disc {
  int on;
  int col;
  int row;
};
static struct Disc sun;
static struct Disc moon;
static int sun_color;

/* Star directions (16.16, roughly unit length) and how bright each is. */
static int star_x[STAR_COUNT];
static int star_y[STAR_COUNT];
static int star_z[STAR_COUNT];
static unsigned char star_level[STAR_COUNT];
static int stars_made;

/* Stars in view this frame. */
static short shown_col[STAR_COUNT];
static short shown_row[STAR_COUNT];
static unsigned short shown_color[STAR_COUNT];
static int shown_count;

/* A point relative to a camera, in the camera's own frame (16.16): how far
 * ahead along its line of sight, to its right, and above that line. */
struct Seen {
  int ahead;
  int side;
  int above;
};

/* Turn the offset (dx, dy, dz) from `cam` into the camera's frame. */
static void camera_frame(struct Camera* cam, int dx, int dy, int dz, struct Seen* out){
  int sin_yaw = g_sin[cam->yaw & ANGLE_MASK] << SIN_TO_FIX;
  int cos_yaw = g_sin[(cam->yaw + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX;
  int sin_pitch = g_sin[cam->pitch & ANGLE_MASK] << SIN_TO_FIX;
  int cos_pitch = g_sin[(cam->pitch + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX;
  int depth = fx_mul(dx, cos_yaw) + fx_mul(dz, sin_yaw);
  out->side = fx_mul(dz, cos_yaw) - fx_mul(dx, sin_yaw);
  out->ahead = fx_mul(depth, cos_pitch) + fx_mul(dy, sin_pitch);
  out->above = fx_mul(dy, cos_pitch) - fx_mul(depth, sin_pitch);
}

/* Where a point `ahead` of the camera shows on the view: `to_side` is its
 * `side` or its `above`, and the result pixels right of or above the view's
 * middle. In sixteenths, to stay in range out to the island's far side. */
static int on_view(int to_side, int ahead){
  int scale = ahead >> 4;
  return (to_side >> 4) * FOCAL / (scale == 0 ? 1 : scale);
}

int camera_project(struct Camera* cam, int dx, int dy, int dz, int* col, int* row){
  struct Seen seen;
  camera_frame(cam, dx, dy, dz, &seen);
  /* Behind, or so far off to one side that the division would overflow. */
  if (seen.ahead < 1024) return 0;
  int limit = seen.ahead * 8;
  if (limit < 0 || seen.side > limit || seen.side < -limit || seen.above > limit || seen.above < -limit) return 0;
  *col = VIEW_W / 2 + on_view(seen.side, seen.ahead);
  *row = VIEW_H / 2 - on_view(seen.above, seen.ahead);
  return 1;
}

/* Scatter the stars over the upper half of the sky, from a fixed seed so
 * that every process and every night has the same ones. */
static void make_stars(void){
  unsigned rng = 0x51A7B00Bu;
  for (int i = 0; i < STAR_COUNT; ++i){
    rng = rng * 1664525u + 1013904223u;
    int x = (int)((rng >> 8) & 0x1FFFF) - FIX_ONE;
    rng = rng * 1664525u + 1013904223u;
    int z = (int)((rng >> 8) & 0x1FFFF) - FIX_ONE;
    rng = rng * 1664525u + 1013904223u;
    int y = 6000 + (int)((rng >> 8) & 0xFFFF);
    star_x[i] = x;
    star_y[i] = y;
    star_z[i] = z;
    star_level[i] = (unsigned char)(6 + ((rng >> 26) & 7) + ((i & 15) == 0 ? 3 : 0));
  }
  stars_made = 1;
}

/* Where plot() puts pixels: rows [clip_row0, clip_row1) of `rows_out`, a
 * picture of the view, or of the fan if that is NULL. */
static unsigned short* rows_out;
static int clip_row0;
static int clip_row1;

/* Where view pixel (col, row) is drawn from, when that is the fan. */
#define FAN_SOURCE(col, row) \
  FAN_PIXEL((g_view->warp_start[row] + (unsigned)(col) * g_view->warp_step[row]) >> FIX_SHIFT, row)

/* Set view pixel (col, row), if it is in the rows being drawn. With
 * `on_sky` set and the fan the target, only where the fan is unfilled. */
static void plot(int col, int row, int color, int on_sky){
  if (col < 0 || col >= VIEW_W || row < clip_row0 || row >= clip_row1) return;
  if (rows_out != NULL){
    rows_out[row * VIEW_W + col] = (unsigned short)color;
    return;
  }
  unsigned short* p = FAN_SOURCE(col, row);
  if (!on_sky || *p == SKY_BIT) *p = (unsigned short)color;
}

/* Draw a disc on the sky: a bright core and a ring of `rim`. With `bite`
 * set, a second disc offset from the first is left out, which makes a
 * crescent. */
static void draw_disc(struct Disc* d, int radius, int core, int rim, int bite){
  if (!d->on || d->row + radius < clip_row0 || d->row - radius >= clip_row1) return;
  int r2 = radius * radius;
  int core2 = (radius - 2) * (radius - 2);
  for (int dy = -radius; dy <= radius; ++dy){
    for (int dx = -radius; dx <= radius; ++dx){
      int dist2 = dx * dx + dy * dy;
      if (dist2 > r2) continue;
      if (bite && (dx - 4) * (dx - 4) + (dy + 2) * (dy + 2) < r2 - 6) continue;
      plot(d->col + dx, d->row + dy, dist2 <= core2 ? core : rim, 1);
    }
  }
}

/* Draw the stars. */
static void draw_stars(void){
  for (int i = 0; i < shown_count; ++i) plot(shown_col[i], shown_row[i], shown_color[i], 1);
}

void sky_to_fan(int row0, int row1){
  rows_out = NULL;
  clip_row0 = row0;
  clip_row1 = row1;
  /* The discs first: a star then finds their pixels filled and stays
   * behind them. */
  draw_disc(&moon, MOON_RADIUS, 0x0EEE, 0x0CBB, 1);
  draw_disc(&sun, SUN_RADIUS, sun_color, 0x07CF, 0);
  draw_stars();
}

void sky_to_rows(unsigned short* out, int row0, int row1){
  rows_out = out;
  clip_row0 = row0;
  clip_row1 = row1;
  /* Nothing here says which pixels a disc has, so the discs go over the
   * stars instead. */
  draw_stars();
  draw_disc(&moon, MOON_RADIUS, 0x0EEE, 0x0CBB, 1);
  draw_disc(&sun, SUN_RADIUS, sun_color, 0x07CF, 0);
}

/* Mark the rows [row - radius, row + radius] of the view that are above row
 * `below` in `rows`. */
static void cover(unsigned char* rows, int row, int radius, int below){
  for (int y = row - radius; y <= row + radius; ++y){
    if (y >= 0 && y < below) rows[y] = 1;
  }
}

void sky_cover(unsigned char* rows, int below){
  for (int i = 0; i < shown_count; ++i) cover(rows, shown_row[i], 0, below);
  if (moon.on) cover(rows, moon.row, MOON_RADIUS, below);
  if (sun.on) cover(rows, sun.row, SUN_RADIUS, below);
}

void sky_set_frame(struct Camera* cam, int time_of_day, int daylight){
  if (!stars_made) make_stars();

  /* The sun rises in the +x direction at time 0, is overhead a quarter of
   * the cycle later, and sets toward -x; the moon is opposite it. Both lean
   * a little toward +z so they do not pass straight overhead. */
  int angle = (time_of_day * ANGLE_COUNT) / DAY_LENGTH;
  int sx = g_sin[(angle + ANGLE_QUARTER) & ANGLE_MASK] << SIN_TO_FIX;
  int sy = g_sin[angle & ANGLE_MASK] << SIN_TO_FIX;
  sun.on = sy > -4000 && camera_project(cam, sx, sy, 20000, &sun.col, &sun.row);
  moon.on = sy < 4000 && camera_project(cam, -sx, -sy, 20000, &moon.col, &moon.row);
  /* The sun reddens toward the horizon. */
  sun_color = sy > 30000 ? 0x0CFF : (sy > 12000 ? 0x08EF : 0x05BF);

  /* Stars come out as the daylight goes. */
  shown_count = 0;
  int night = 150 - daylight;                       /* above 0 once dusk is well along */
  if (night > 0){
    if (night > 90) night = 90;
    for (int i = 0; i < STAR_COUNT; ++i){
      int col;
      int row;
      if (!camera_project(cam, star_x[i], star_y[i], star_z[i], &col, &row)) continue;
      if (col < 0 || col >= VIEW_W || row < 0 || row >= VIEW_H) continue;
      int level = (star_level[i] * night) / 90;
      if (level < 3) continue;
      if (level > 15) level = 15;
      shown_col[shown_count] = (short)col;
      shown_row[shown_count] = (short)row;
      shown_color[shown_count] = (unsigned short)(level | (level << 4) | (level << 8));
      shown_count += 1;
    }
  }
}

/* ---- Target outline ---- */

/* Draw a line between two view positions on the picture rows_out. Only the
 * stretch of it in the rows being drawn is walked: every process that
 * presents draws every line, each for its own rows. */
static void draw_line(int col0, int row0, int col1, int row1, int color){
  int dx = col1 - col0;
  int dy = row1 - row0;
  int steps = dx < 0 ? -dx : dx;
  int tall = dy < 0 ? -dy : dy;
  if (tall > steps) steps = tall;
  if (steps == 0){
    plot(col0, row0, color, 0);                     /* rows_out is set: plot() draws there */
    return;
  }
  if (steps > 2000) return;                         /* a corner all but beside the eye */
  int first = 0;
  int last = steps;
  if (dy == 0){
    if (row0 < clip_row0 || row0 >= clip_row1) return;
  } else {
    /* Step i is on row row0 + i * dy / steps, give or take a rounding: keep
     * the steps whose row is within one of the rows wanted. */
    int a = ((clip_row0 - 1 - row0) * steps) / dy;
    int b = ((clip_row1 - row0) * steps) / dy;
    int low = a < b ? a : b;
    int high = a < b ? b : a;
    if (low - 1 > first) first = low - 1;
    if (high + 1 < last) last = high + 1;
    if (first > last) return;
  }
  int col_step = (dx << FIX_SHIFT) / steps;
  int row_step = (dy << FIX_SHIFT) / steps;
  int col = (col0 << FIX_SHIFT) + FIX_HALF + first * col_step;
  int row = (row0 << FIX_SHIFT) + FIX_HALF + first * row_step;
  /* The same as plot() for every step, with what does not change from one
   * step to the next looked up once. */
  unsigned short* out = rows_out;
  int low = clip_row0;
  int high = clip_row1;
  for (int i = first; i <= last; ++i){
    int x = col >> FIX_SHIFT;
    int y = row >> FIX_SHIFT;
    col += col_step;
    row += row_step;
    if (x < 0 || x >= VIEW_W || y < low || y >= high) continue;
    out[y * VIEW_W + x] = (unsigned short)color;
  }
}

#define NEAR_AHEAD 3277             /* 0.05 blocks: edges are cut off this close to the eye */

/* The outline of the frame being rendered: view-space segments (col0, row0,
 * col1, row1) and the rows they span. */
#define OUTLINE_SEGMENTS 24          /* six faces of four edges */
static int outline_seg[96];          /* OUTLINE_SEGMENTS * 4 */
static int outline_count;
/* The outline is black, except on a block that black would not show on: one
 * that is dark itself (obsidian) or is seen in the dark (a shaft, the
 * night), where it is light grey. Darkness is the block's mean color times
 * the light on the brightest face in view: under OUTLINE_DARK of a possible
 * 1920 (stone in full daylight is about 900). Every process that presents
 * works this out from its own copy of the world, and the copies are equal
 * (parallel.c), so the rows they draw agree. */
#define OUTLINE_DARK 300
static int outline_color;
static int outline_min_row;
static int outline_max_row;

/* Note the edge between two corners, cut where it passes behind the eye. */
static void add_edge(struct Seen* a, struct Seen* b){
  struct Seen p = *a;
  struct Seen q = *b;
  if (p.ahead < NEAR_AHEAD && q.ahead < NEAR_AHEAD) return;
  if (p.ahead < NEAR_AHEAD || q.ahead < NEAR_AHEAD){
    /* Move the corner behind the plane along the edge onto it. */
    struct Seen* behind = p.ahead < NEAR_AHEAD ? &p : &q;
    struct Seen* front = p.ahead < NEAR_AHEAD ? &q : &p;
    int span = front->ahead - behind->ahead;
    int t = ((front->ahead - NEAR_AHEAD) << 8) / (span >> 8 == 0 ? 1 : span >> 8);   /* 0..65536 */
    behind->side = front->side + fx_mul(behind->side - front->side, t);
    behind->above = front->above + fx_mul(behind->above - front->above, t);
    behind->ahead = NEAR_AHEAD;
  }
  int* seg = &outline_seg[outline_count * 4];
  seg[0] = VIEW_W / 2 + on_view(p.side, p.ahead);
  seg[1] = VIEW_H / 2 - on_view(p.above, p.ahead);
  seg[2] = VIEW_W / 2 + on_view(q.side, q.ahead);
  seg[3] = VIEW_H / 2 - on_view(q.above, q.ahead);
  int low = seg[1] < seg[3] ? seg[1] : seg[3];
  int high = seg[1] < seg[3] ? seg[3] : seg[1];
  if (low < outline_min_row) outline_min_row = low;
  if (high > outline_max_row) outline_max_row = high;
  outline_count += 1;
}

void outline_clear(void){
  outline_count = 0;
}

void outline_set(struct Camera* cam, int x, int y, int z){
  outline_count = 0;
  outline_min_row = VIEW_H;
  outline_max_row = -1;
  /* The eight corners; bit 0 of the index is +x, bit 1 +y, bit 2 +z. */
  struct Seen corner[8];
  for (int i = 0; i < 8; ++i){
    int dx = ((x + (i & 1)) << FIX_SHIFT) - cam->x;
    int dy = ((y + ((i >> 1) & 1)) << FIX_SHIFT) - cam->y;
    int dz = ((z + ((i >> 2) & 1)) << FIX_SHIFT) - cam->z;
    camera_frame(cam, dx, dy, dz, &corner[i]);
  }
  /* A face is drawn if the camera is on its outer side. Each face is four
   * corners in order around it. */
  int cx = cam->x >> FIX_SHIFT;
  int cy = cam->y >> FIX_SHIFT;
  int cz = cam->z >> FIX_SHIFT;
  int seen[6];
  seen[0] = cam->x < (x << FIX_SHIFT);
  seen[1] = cx > x;
  seen[2] = cam->y < (y << FIX_SHIFT);
  seen[3] = cy > y;
  seen[4] = cam->z < (z << FIX_SHIFT);
  seen[5] = cz > z;
  static unsigned char face_corner[24] = {
    0, 2, 6, 4,   1, 3, 7, 5,                       /* -x, +x */
    0, 1, 5, 4,   2, 3, 7, 6,                       /* -y, +y */
    0, 1, 3, 2,   4, 5, 7, 6                        /* -z, +z */
  };
  /* The cell each face looks into, whose light is the face's, and which
   * row of the light map that kind of face reads. */
  static signed char face_step[18] = {-1, 0, 0,  1, 0, 0,  0, -1, 0,  0, 1, 0,  0, 0, -1,  0, 0, 1};
  static unsigned char face_kind[6] = {FACE_SIDE_X, FACE_SIDE_X, FACE_BOTTOM, FACE_TOP, FACE_SIDE_Z, FACE_SIDE_Z};
  int brightest = 0;
  for (int f = 0; f < 6; ++f){
    if (!seen[f]) continue;
    for (int e = 0; e < 4; ++e){
      add_edge(&corner[face_corner[f * 4 + e]], &corner[face_corner[f * 4 + ((e + 1) & 3)]]);
    }
    int nx = x + face_step[f * 3];
    int ny = y + face_step[f * 3 + 1];
    int nz = z + face_step[f * 3 + 2];
    int light = 0;
    if (ny >= WORLD_H) light = LIGHT_FULL_SKY;
    else if (nx >= 0 && nz >= 0 && nx < WORLD_W && nz < WORLD_W && ny >= 0){
      light = g_light[(CELL(nx, nz) << COLUMN_SHIFT) + ny];
    }
    int level = g_lightmap[light * 4 + face_kind[f]] % SHADE_LEVELS;
    if (level > brightest) brightest = level;
  }
  unsigned mean = g_tex_avg[g_blocks[world_get(x, y, z)].tex_side];
  int luma = (int)(mean & 15) + 2 * (int)((mean >> 4) & 15) + (int)((mean >> 8) & 15);
  outline_color = luma * (brightest + 1) < OUTLINE_DARK ? 0x0BBB : 0x0000;
}

void outline_to_rows(unsigned short* out, int row0, int row1){
  if (outline_count == 0 || outline_max_row < row0 || outline_min_row >= row1) return;
  rows_out = out;
  clip_row0 = row0;
  clip_row1 = row1;
  for (int i = 0; i < outline_count; ++i){
    int* seg = &outline_seg[i * 4];
    draw_line(seg[0], seg[1], seg[2], seg[3], outline_color);
  }
}
