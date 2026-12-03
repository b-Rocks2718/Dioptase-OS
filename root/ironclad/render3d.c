#include "ironclad.h"
#include "../crt/string.h"

/*
 * True 3D Z-buffered Gouraud, micro-textured, and translucent polygon renderer
 * with 2-tier crack-free LOD heightfield terrain, dynamic point lights,
 * near-plane Sutherland-Hodgman clipping, and 10-band spatial binning.
 */

struct RenderShare* g_share;

short g_terrain_h[TERRAIN_CELLS];
unsigned char g_terrain_tex[TERRAIN_CELLS];
unsigned char g_terrain_light[TERRAIN_CELLS];
short g_terrain_nx[TERRAIN_CELLS];
short g_terrain_nz[TERRAIN_CELLS];

static struct PointLight active_lights[MAX_POINT_LIGHTS];
static int active_light_count;

/* Temporary staging for translucent triangles so they sort after opaque ones. */
#define MAX_TRANS_TRIS 192
static struct ScreenTri trans_tris[MAX_TRANS_TRIS];
static int trans_tri_count;

/* Intermediate camera-space vertex used during near-plane polygon clipping. */
struct ClipVert {
  int vx;
  int vy;
  int vz;
  int shade;
  int u;
  int v;
};

/* Directional sun vector in world space (normalized 16.16: upper-right-front). */
#define SUN_X 28400
#define SUN_Y 48200
#define SUN_Z -33800

/* Add two 12-bit 0x0BGR colors with per-channel saturation (additive glow). */
static unsigned short add_color12(unsigned short a, unsigned short b) {
  int r = (a & 0xF) + (b & 0xF);
  int g = ((a >> 4) & 0xF) + ((b >> 4) & 0xF);
  int bl = ((a >> 8) & 0xF) + ((b >> 8) & 0xF);
  if (r > 15) r = 15;
  if (g > 15) g = 15;
  if (bl > 15) bl = 15;
  return (unsigned short)((bl << 8) | (g << 4) | r);
}

/* 50% translucent blend of two 12-bit 0x0BGR pixels without channel bleed. */
static unsigned short blend50_color12(unsigned short a, unsigned short b) {
  return (unsigned short)(((a & 0x0EEEu) + (b & 0x0EEEu)) >> 1);
}

/* Register a dynamic 3D point light (plasma bolts, explosions, beacons). */
void render3d_add_light(int x, int y, int z, int radius, int intensity) {
  if (active_light_count >= MAX_POINT_LIGHTS || radius <= FIX_ONE) return;
  struct PointLight* pl = &active_lights[active_light_count++];
  pl->x = x;
  pl->y = y;
  pl->z = z;
  pl->radius = radius;
  int r_int = radius >> FIX_SHIFT;
  if (r_int < 1) r_int = 1;
  pl->inv_rad_sq = r_int * r_int;
  pl->intensity = intensity;
}

/* Compute dynamic point-light contribution (0..28 in 4x shade units) at (wx,wy,wz). */
static int eval_point_lights(int wx, int wy, int wz) {
  int boost = 0;
  for (int i = 0; i < active_light_count; ++i) {
    const struct PointLight* pl = &active_lights[i];
    int dx = wx - pl->x;
    if (dx < -pl->radius || dx > pl->radius) continue;
    int dz = wz - pl->z;
    if (dz < -pl->radius || dz > pl->radius) continue;
    int dy = wy - pl->y;
    if (dy < -pl->radius || dy > pl->radius) continue;

    int ix = dx >> (FIX_SHIFT - 2);
    int iy = dy >> (FIX_SHIFT - 2);
    int iz = dz >> (FIX_SHIFT - 2);
    int d2 = (ix * ix + iy * iy + iz * iz) >> 4;
    if (d2 < pl->inv_rad_sq) {
      int contrib = (pl->intensity * (pl->inv_rad_sq - d2)) / pl->inv_rad_sq;
      boost += contrib;
    }
  }
  if (boost > 28) boost = 28;
  return boost;
}

/* Prepare sky gradients, horizon mountains, and empty bins for a new 3D frame. */
void render3d_begin_frame(const struct Camera* cam, int biome_id, int sky_flash) {
  struct RenderShare* sh = g_share;
  active_light_count = 0;
  trans_tri_count = 0;
  sh->tri_count = 0;
  sh->fx_count = 0;
  for (int b = 0; b < NUM_BANDS; ++b) {
    sh->band_tri_count[b] = 0;
    sh->band_fx_count[b] = 0;
  }

  if (sh->biome_id != biome_id) {
    sh->biome_id = biome_id;
    build_biome_palette(sh, biome_id);
  }
  sh->sky_flash = sky_flash;
  sh->cam_yaw = cam->yaw & ANGLE_MASK;

  /* Camera pitch shifts horizon vertically; camera roll tilts horizon slope. */
  int pitch_s = isin(cam->pitch);
  int pitch_c = icos(cam->pitch);
  if (pitch_c < 8192) pitch_c = 8192;
  sh->horizon_y = VIEW_CY + ((pitch_s >> 4) * FOCAL_PX) / (pitch_c >> 4);
  if (sh->horizon_y < -120) sh->horizon_y = -120;
  if (sh->horizon_y > VIEW_H + 120) sh->horizon_y = VIEW_H + 120;
  sh->roll_slope = isin(cam->roll) >> 8; /* 8.8 pixels per X pixel */

  /* Build vertical sky-to-horizon gradient (indices 0..263, horizon at 132). */
  int top_r, top_g, top_b, hor_r, hor_g, hor_b;
  switch (biome_id) {
    case BIOME_EMERALD:
      top_r = 8;  top_g = 18; top_b = 38;
      hor_r = 28; hor_g = 64; hor_b = 76;
      sh->mountain_col = RGB12(1, 3, 4);
      sh->mountain_lit = RGB12(2, 6, 6);
      sh->moon_col = RGB12(10, 15, 13);
      break;
    case BIOME_ASHFALL:
      top_r = 32; top_g = 10; top_b = 14;
      hor_r = 96; hor_g = 42; hor_b = 28;
      sh->mountain_col = RGB12(3, 1, 1);
      sh->mountain_lit = RGB12(8, 3, 2);
      sh->moon_col = RGB12(15, 9, 4);
      break;
    case BIOME_FROSTBITE:
      top_r = 38; top_g = 68; top_b = 128;
      hor_r = 124; hor_g = 168; hor_b = 214;
      sh->mountain_col = RGB12(5, 7, 10);
      sh->mountain_lit = RGB12(11, 13, 15);
      sh->moon_col = RGB12(14, 15, 15);
      break;
    case BIOME_OBSIDIAN:
      top_r = 4;  top_g = 6;  top_b = 18;
      hor_r = 18; hor_g = 22; hor_b = 46;
      sh->mountain_col = RGB12(1, 1, 2);
      sh->mountain_lit = RGB12(3, 3, 6);
      sh->moon_col = RGB12(11, 12, 15);
      break;
    case BIOME_CALDERA:
      top_r = 12; top_g = 26; top_b = 18;
      hor_r = 44; hor_g = 76; hor_b = 42;
      sh->mountain_col = RGB12(2, 3, 2);
      sh->mountain_lit = RGB12(4, 8, 4);
      sh->moon_col = RGB12(9, 15, 8);
      break;
    default: /* BIOME_CITADEL */
      top_r = 18; top_g = 6;  top_b = 24;
      hor_r = 64; hor_g = 26; hor_b = 48;
      sh->mountain_col = RGB12(2, 1, 2);
      sh->mountain_lit = RGB12(7, 2, 5);
      sh->moon_col = RGB12(15, 5, 7);
      break;
  }

  int flash_boost = sky_flash * 10;
  for (int i = 0; i < VIEW_H + 64; ++i) {
    /* i = 160 represents the horizon line; < 160 is sky, >= 160 is fog ground. */
    int r, g, b;
    if (i < 160) {
      int t = (i * 256) / 160;
      r = ((top_r * (256 - t)) + hor_r * t) >> 8;
      g = ((top_g * (256 - t)) + hor_g * t) >> 8;
      b = ((top_b * (256 - t)) + hor_b * t) >> 8;
    } else {
      int t = ((i - 160) * 256) / 104;
      if (t > 256) t = 256;
      r = (hor_r * (256 - (t >> 1))) >> 8;
      g = (hor_g * (256 - (t >> 1))) >> 8;
      b = (hor_b * (256 - (t >> 1))) >> 8;
    }
    r += flash_boost;
    g += flash_boost;
    b += flash_boost;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    /* Mild deterministic row dither for silky 12-bit sky bands */
    int d = (i & 1) ? 6 : 0;
    int r4 = (r + d) >> 4; if (r4 > 15) r4 = 15;
    int g4 = (g + d) >> 4; if (g4 > 15) g4 = 15;
    int b4 = (b + d) >> 4; if (b4 > 15) b4 = 15;
    sh->sky_rows[i] = (unsigned short)RGB12(r4, g4, b4);
  }

  /* Panoramic mountain ridge height & tilted horizon bounds per screen column. */
  int min_mtn_top = 32767;
  int max_hor_y = -32767;
  for (int x = 0; x < VIEW_W; ++x) {
    int ray_ang = (sh->cam_yaw + ((x - VIEW_CX) * 900) / VIEW_W) & ANGLE_MASK;
    int p1 = isin((ray_ang * 5) & ANGLE_MASK);
    int p2 = isin((ray_ang * 13 + 700) & ANGLE_MASK);
    int p3 = icos((ray_ang * 29) & ANGLE_MASK);
    int h = 14 + ((p1 * 12 + p2 * 7 + (p3 < 0 ? -p3 : p3) * 6) >> 16);
    if (h < 3) h = 3;
    sh->mountain_h[x] = (short)h;

    int hy = sh->horizon_y + (((x - VIEW_CX) * sh->roll_slope) >> 8);
    int mtop = hy - h;
    sh->col_horizon_y[x] = (short)hy;
    sh->col_mtn_top[x] = (short)mtop;
    if (mtop < min_mtn_top) min_mtn_top = mtop;
    if (hy > max_hor_y) max_hor_y = hy;
  }
  sh->sky_flat_top_y = min_mtn_top;
  sh->sky_flat_bot_y = max_hor_y;

  /* Position celestial moon/planet in the sky relative to yaw & horizon. */
  int moon_ang = (640 - sh->cam_yaw) & ANGLE_MASK;
  if (moon_ang > ANGLE_HALF) moon_ang -= ANGLE_COUNT;
  if (moon_ang > -700 && moon_ang < 700) {
    sh->moon_x = VIEW_CX + (moon_ang * VIEW_W) / 900;
    sh->moon_y = sh->horizon_y - 58;
    sh->moon_r = 13;
  } else {
    sh->moon_r = 0;
  }
}

/* Project one post-guardband camera-space vertex to screen (sx, sy) and inv_z. */
static void project_cam_vert(const struct ClipVert* cv, int focal,
                             short* sx, short* sy, unsigned short* inv_z) {
  int vz = cv->vz;
  if (vz < Z_NEAR) vz = Z_NEAR;
  int vz_s = vz >> 4;
  if (vz_s < 1) vz_s = 1;

  int px = VIEW_CX + ((cv->vx >> 4) * focal) / vz_s;
  int py = VIEW_CY - ((cv->vy >> 4) * focal) / vz_s;
  if (px < -2048) px = -2048;
  if (px > 2048) px = 2048;
  if (py < -2048) py = -2048;
  if (py > 2048) py = 2048;

  int iz = INVZ_NUM / vz_s;
  if (iz < 1) iz = 1;
  if (iz > 65535) iz = 65535;

  *sx = (short)px;
  *sy = (short)py;
  *inv_z = (unsigned short)iz;
}

/* Emit one post-clip camera-space triangle into g_share->tris (or trans_tris). */
static void push_clipped_tri(const struct ClipVert* a,
                             const struct ClipVert* b,
                             const struct ClipVert* c,
                             int focal, int mat, int mode, int fog_tier,
                             bool cull_backface) {
  short x0, y0, x1, y1, x2, y2;
  unsigned short z0, z1, z2;
  project_cam_vert(a, focal, &x0, &y0, &z0);
  project_cam_vert(b, focal, &x1, &y1, &z1);
  project_cam_vert(c, focal, &x2, &y2, &z2);

  /* 2D signed screen area (> 0 for clockwise outward-facing triangles). */
  int area2 = ((int)x1 - (int)x0) * ((int)y2 - (int)y0) -
              ((int)y1 - (int)y0) * ((int)x2 - (int)x0);
  if (cull_backface) {
    if (area2 <= 0) return;
  } else {
    if (area2 == 0) return;
    if (area2 < 0) {
      /* Flip v1 <-> v2 so rasterizer always receives positive clockwise winding */
      short tx = x1; x1 = x2; x2 = tx;
      short ty = y1; y1 = y2; y2 = ty;
      unsigned short tz = z1; z1 = z2; z2 = tz;
      const struct ClipVert* tv = b; b = c; c = tv;
    }
  }

  /* Reject triangles completely outside the 320x200 viewport. */
  int min_x = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
  int max_x = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
  if (max_x < 0 || min_x >= VIEW_W) return;

  int min_y = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
  int max_y = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
  if (max_y < 0 || min_y >= VIEW_H) return;

  struct ScreenTri st;
  st.x0 = x0; st.y0 = y0;
  st.x1 = x1; st.y1 = y1;
  st.x2 = x2; st.y2 = y2;
  st.z0 = z0; st.z1 = z1; st.z2 = z2;
  st.l0 = (unsigned char)(a->shade < 0 ? 0 : (a->shade > 63 ? 63 : a->shade));
  st.l1 = (unsigned char)(b->shade < 0 ? 0 : (b->shade > 63 ? 63 : b->shade));
  st.l2 = (unsigned char)(c->shade < 0 ? 0 : (c->shade > 63 ? 63 : c->shade));
  st.mat = (unsigned char)mat;
  st.mode = (unsigned char)mode;
  st.fog_tier = (unsigned char)fog_tier;
  st.u0 = (unsigned char)a->u; st.v0 = (unsigned char)a->v;
  st.u1 = (unsigned char)b->u; st.v1 = (unsigned char)b->v;
  st.u2 = (unsigned char)c->u; st.v2 = (unsigned char)c->v;
  st.pad = 0;

  if (mode == RMODE_TRANSLUCENT) {
    if (trans_tri_count < MAX_TRANS_TRIS) {
      trans_tris[trans_tri_count++] = st;
    }
    return;
  }

  struct RenderShare* sh = g_share;
  if (sh->tri_count >= MAX_SCREEN_TRIS) return;

  int b0 = min_y < 0 ? 0 : (min_y / BAND_H);
  int b1 = max_y >= VIEW_H ? (NUM_BANDS - 1) : (max_y / BAND_H);
  sh->tris[sh->tri_count++] = st;
  for (int band = b0; band <= b1; ++band) {
    sh->band_tri_count[band]++;
  }
}

/* Signed half-space distance for frustum plane `plane` (0=near, 1..4=guardband). */
static int frustum_dist(const struct ClipVert* v, int plane) {
  int z2 = v->vz << 1;
  if (plane == 0) return v->vz - Z_NEAR;
  if (plane == 1) return z2 + v->vx;
  if (plane == 2) return z2 - v->vx;
  if (plane == 3) return z2 + v->vy;
  return z2 - v->vy;
}

/* Interpolate two ClipVerts at signed plane distances da -> db. */
static struct ClipVert lerp_plane(const struct ClipVert* a,
                                  const struct ClipVert* b,
                                  int da, int db, int plane) {
  struct ClipVert out;
  int denom = (da >> 2) - (db >> 2);
  int t = denom != 0 ? fixdiv(da >> 2, denom) : FIX_HALF;
  if (t < 0) t = 0;
  if (t > FIX_ONE) t = FIX_ONE;
  out.vx = a->vx + fixmul(b->vx - a->vx, t);
  out.vy = a->vy + fixmul(b->vy - a->vy, t);
  out.vz = (plane == 0) ? Z_NEAR : (a->vz + fixmul(b->vz - a->vz, t));
  if (out.vz < Z_NEAR) out.vz = Z_NEAR;
  out.shade = a->shade + (((b->shade - a->shade) * (t >> 8)) >> 8);
  out.u = a->u + (((b->u - a->u) * (t >> 8)) >> 8);
  out.v = a->v + (((b->v - a->v) * (t >> 8)) >> 8);
  return out;
}

/* Check whether a camera-space vertex lies strictly inside the 2x guardband. */
static bool vert_inside_guardband(const struct ClipVert* v) {
  if (v->vz < Z_NEAR) return false;
  int z2 = v->vz << 1;
  return (v->vx >= -z2 && v->vx <= z2 && v->vy >= -z2 && v->vy <= z2);
}

/* Clip a camera-space triangle against near + 2x guardband planes and emit fan. */
static void clip_and_emit_tri(const struct ClipVert* v0,
                              const struct ClipVert* v1,
                              const struct ClipVert* v2,
                              int focal, int mat, int mode, bool cull_backface) {
  int max_z = v0->vz > v1->vz ? (v0->vz > v2->vz ? v0->vz : v2->vz)
                              : (v1->vz > v2->vz ? v1->vz : v2->vz);
  if (max_z < Z_NEAR) return;
  int min_z = v0->vz < v1->vz ? (v0->vz < v2->vz ? v0->vz : v2->vz)
                              : (v1->vz < v2->vz ? v1->vz : v2->vz);
  if (min_z > Z_FAR) return;

  /* Select atmospheric fog tier from average triangle depth. */
  int avg_z = (v0->vz + v1->vz + v2->vz) / 3;
  int fog = 0;
  if (avg_z > 74 * FIX_ONE) fog = 3;
  else if (avg_z > 48 * FIX_ONE) fog = 2;
  else if (avg_z > 26 * FIX_ONE) fog = 1;

  /* Fast path: ~98% of triangles lie completely inside near + 2x guardband. */
  if (vert_inside_guardband(v0) && vert_inside_guardband(v1) && vert_inside_guardband(v2)) {
    push_clipped_tri(v0, v1, v2, focal, mat, mode, fog, cull_backface);
    return;
  }

  /* 5-plane Sutherland-Hodgman polygon clip (at most 8 output vertices). */
  struct ClipVert buf_a[10];
  struct ClipVert buf_b[10];
  buf_a[0] = *(struct ClipVert*)v0;
  buf_a[1] = *(struct ClipVert*)v1;
  buf_a[2] = *(struct ClipVert*)v2;
  int count = 3;

  for (int plane = 0; plane < 5; ++plane) {
    struct ClipVert* src = (plane & 1) ? buf_b : buf_a;
    struct ClipVert* dst = (plane & 1) ? buf_a : buf_b;
    int out_n = 0;
    for (int i = 0; i < count; ++i) {
      const struct ClipVert* cur = &src[i];
      const struct ClipVert* nxt = &src[(i + 1 == count) ? 0 : (i + 1)];
      int dc = frustum_dist(cur, plane);
      int dn = frustum_dist(nxt, plane);
      if (dc >= 0 && dn >= 0) {
        if (out_n < 10) dst[out_n++] = *(struct ClipVert*)nxt;
      } else if (dc >= 0 && dn < 0) {
        if (out_n < 10) dst[out_n++] = lerp_plane(cur, nxt, dc, dn, plane);
      } else if (dc < 0 && dn >= 0) {
        if (out_n < 10) dst[out_n++] = lerp_plane(cur, nxt, dc, dn, plane);
        if (out_n < 10) dst[out_n++] = *(struct ClipVert*)nxt;
      }
    }
    count = out_n;
    if (count < 3) return;
  }

  /* Plane 4 (even index) writes final polygon into buf_b. */
  for (int i = 1; i + 1 < count; ++i) {
    push_clipped_tri(&buf_b[0], &buf_b[i], &buf_b[i + 1],
                     focal, mat, mode, fog, cull_backface);
  }
}

/* Sample terrain vertex height & Gouraud shade, welding LOD seam midpoints. */
static void sample_terrain_vert(const struct Camera* cam,
                                int gx, int gz, int dc_x, int dc_z,
                                int lod_radius, struct ClipVert* out) {
  int ix = gx & TERRAIN_MASK;
  int iz = gz & TERRAIN_MASK;
  int h = (int)g_terrain_h[iz * TERRAIN_DIM + ix] << 8;

  /* Weld odd boundary vertices along |dc| == lod_radius so 1x1 meets 2x2 cleanly */
  if ((dc_z == -lod_radius || dc_z == lod_radius) && (gx & 1)) {
    int h0 = (int)g_terrain_h[iz * TERRAIN_DIM + ((gx - 1) & TERRAIN_MASK)] << 8;
    int h1 = (int)g_terrain_h[iz * TERRAIN_DIM + ((gx + 1) & TERRAIN_MASK)] << 8;
    h = (h0 + h1) >> 1;
  } else if ((dc_x == -lod_radius || dc_x == lod_radius) && (gz & 1)) {
    int h0 = (int)g_terrain_h[((gz - 1) & TERRAIN_MASK) * TERRAIN_DIM + ix] << 8;
    int h1 = (int)g_terrain_h[((gz + 1) & TERRAIN_MASK) * TERRAIN_DIM + ix] << 8;
    h = (h0 + h1) >> 1;
  }

  int wx = gx << CELL_SHIFT;
  int wz = gz << CELL_SHIFT;
  struct Vec3 rel;
  rel.x = wx - cam->pos.x;
  rel.y = h - cam->pos.y;
  rel.z = wz - cam->pos.z;
  struct Vec3 cv = mat3_mul_vec(&cam->view, rel);

  out->vx = cv.x;
  out->vy = cv.y;
  out->vz = cv.z;

  int shade = (int)g_terrain_light[iz * TERRAIN_DIM + ix];
  if (dc_x >= -12 && dc_x <= 12 && dc_z >= -12 && dc_z <= 12) {
    shade += eval_point_lights(wx, h, wz);
  }
  if (shade > 62) shade = 62;
  out->shade = shade;
  out->u = 0;
  out->v = 0;
}

/* Per-frame memoization caches so shared terrain grid corners transform once. */
#define LOD1_R 8
#define LOD1_SIDE 17            /* 2 * LOD1_R + 1 */
#define LOD1_VERTS 289          /* 17 * 17 */
#define LOD2_R 20
#define LOD2_SIDE 21            /* 2 * (LOD2_R / 2) + 1 */
#define LOD2_VERTS 441          /* 21 * 21 */

static struct ClipVert lod1_cache[LOD1_VERTS];
static unsigned char lod1_valid[LOD1_VERTS];
static struct ClipVert lod2_cache[LOD2_VERTS];
static unsigned char lod2_valid[LOD2_VERTS];

/* Fetch or compute one cached LOD-1 (1x1 cell) terrain vertex. */
static struct ClipVert* get_lod1_vert(const struct Camera* cam,
                                      int cam_gx, int cam_gz, int dx, int dz) {
  int slot = (dz + LOD1_R) * LOD1_SIDE + (dx + LOD1_R);
  if (!lod1_valid[slot]) {
    sample_terrain_vert(cam, cam_gx + dx, cam_gz + dz, dx, dz, LOD1_R, &lod1_cache[slot]);
    lod1_valid[slot] = 1;
  }
  return &lod1_cache[slot];
}

/* Fetch or compute one cached LOD-2 (2x2 cell) terrain vertex. */
static struct ClipVert* get_lod2_vert(const struct Camera* cam,
                                      int cam_gx, int cam_gz, int dx, int dz) {
  int slot = ((dz + LOD2_R) >> 1) * LOD2_SIDE + ((dx + LOD2_R) >> 1);
  if (!lod2_valid[slot]) {
    sample_terrain_vert(cam, cam_gx + dx, cam_gz + dz, dx, dz, 999, &lod2_cache[slot]);
    lod2_valid[slot] = 1;
  }
  return &lod2_cache[slot];
}

/* Emit frustum-culled 2-tier LOD terrain triangles around the camera. */
void render3d_emit_terrain(const struct Camera* cam) {
  int cam_gx = cam->pos.x >> CELL_SHIFT;
  int cam_gz = cam->pos.z >> CELL_SHIFT;

  memset(lod1_valid, 0, sizeof(lod1_valid));
  memset(lod2_valid, 0, sizeof(lod2_valid));

  /* Camera forward horizontal unit vector for fast half-space cell culling */
  int fwd_x = cam->inv_view.m[0][2];
  int fwd_z = cam->inv_view.m[2][2];

  /* Pass 1: High-detail 1x1 micro-textured terrain within [-LOD1_R, LOD1_R) */
  for (int dz = -LOD1_R; dz < LOD1_R; ++dz) {
    for (int dx = -LOD1_R; dx < LOD1_R; ++dx) {
      /* Keep cells behind camera only within 2 cells so ground under feet renders */
      int dot_f = dx * (fwd_x >> 8) + dz * (fwd_z >> 8);
      if (dot_f < -512) continue;

      int gx = cam_gx + dx;
      int gz = cam_gz + dz;
      struct ClipVert v00 = *get_lod1_vert(cam, cam_gx, cam_gz, dx,     dz);
      struct ClipVert v01 = *get_lod1_vert(cam, cam_gx, cam_gz, dx,     dz + 1);
      struct ClipVert v11 = *get_lod1_vert(cam, cam_gx, cam_gz, dx + 1, dz + 1);
      struct ClipVert v10 = *get_lod1_vert(cam, cam_gx, cam_gz, dx + 1, dz);

      if (v00.vz < Z_NEAR && v01.vz < Z_NEAR && v11.vz < Z_NEAR && v10.vz < Z_NEAR) continue;

      int tex = (int)g_terrain_tex[(gz & TERRAIN_MASK) * TERRAIN_DIM + (gx & TERRAIN_MASK)];
      /* 128 << 10 = 32.0 texels (exact 2x2 seamless micro-texture repeat per cell) */
      v00.u = 0;   v00.v = 0;
      v01.u = 0;   v01.v = 128;
      v11.u = 128; v11.v = 128;
      v10.u = 128; v10.v = 0;

      /* Top (+Y) outward clockwise winding: (0,0)->(0,1)->(1,1) and (0,0)->(1,1)->(1,0) */
      clip_and_emit_tri(&v00, &v01, &v11, cam->fov_focal, tex, RMODE_TERRAIN_TEX, true);
      clip_and_emit_tri(&v00, &v11, &v10, cam->fov_focal, tex, RMODE_TERRAIN_TEX, true);
    }
  }

  /* Pass 2: Outer 2x2 Gouraud terrain ring from LOD1_R out to LOD2_R */
  for (int dz = -LOD2_R; dz < LOD2_R; dz += 2) {
    for (int dx = -LOD2_R; dx < LOD2_R; dx += 2) {
      if (dx >= -LOD1_R && dx < LOD1_R && dz >= -LOD1_R && dz < LOD1_R) continue;
      int dot_f = (dx + 1) * (fwd_x >> 8) + (dz + 1) * (fwd_z >> 8);
      if (dot_f < -380) continue;

      int gx = cam_gx + dx;
      int gz = cam_gz + dz;
      struct ClipVert* p00 = get_lod2_vert(cam, cam_gx, cam_gz, dx,     dz);
      struct ClipVert* p01 = get_lod2_vert(cam, cam_gx, cam_gz, dx,     dz + 2);
      struct ClipVert* p11 = get_lod2_vert(cam, cam_gx, cam_gz, dx + 2, dz + 2);
      struct ClipVert* p10 = get_lod2_vert(cam, cam_gx, cam_gz, dx + 2, dz);

      if (p00->vz < Z_NEAR && p01->vz < Z_NEAR && p11->vz < Z_NEAR && p10->vz < Z_NEAR) continue;

      int tex = (int)g_terrain_tex[(gz & TERRAIN_MASK) * TERRAIN_DIM + (gx & TERRAIN_MASK)];
      int mat = MAT_ROCK_MID;
      if (tex == TTEX_MOSS_ROCK) mat = (g_share->biome_id == BIOME_FROSTBITE) ? MAT_SNOW :
                                       (g_share->biome_id == BIOME_ASHFALL)   ? MAT_SAND_ASH :
                                       (g_share->biome_id == BIOME_EMERALD)   ? MAT_GRASS_MOSS : MAT_ROCK_MID;
      else if (tex == TTEX_CRYSTAL_VEIN) mat = MAT_CRYSTAL_EMERALD;
      else if (tex == TTEX_ASH_LAVA)     mat = MAT_LAVA_GLOW;
      else if (tex == TTEX_GLACIER_ICE)  mat = MAT_ICE_BRIGHT;
      else if (tex == TTEX_STEEL_DECK)   mat = MAT_STEEL_MID;
      else if (tex == TTEX_SCORCHED)     mat = MAT_SCORCH;
      else if (tex == TTEX_ACID_BED)     mat = MAT_ACID_GREEN;

      clip_and_emit_tri(p00, p01, p11, cam->fov_focal, mat, RMODE_GOURAUD, true);
      clip_and_emit_tri(p00, p11, p10, cam->fov_focal, mat, RMODE_GOURAUD, true);
    }
  }
}

/* Transform, light, frustum-cull, and emit a 3D polyhedral mesh instance. */
void render3d_emit_mesh(const struct Camera* cam, int mesh_id,
                        struct Vec3 pos, int yaw, int pitch, int roll,
                        int scale_fix, int tint_mat, int flash_white, int mode) {
  if (mesh_id < 0 || mesh_id >= MESH_COUNT) return;
  const struct Mesh* m = &g_meshes[mesh_id];
  if (m->tri_count == 0) return;

  /* Bounding-sphere frustum check in camera space */
  struct Vec3 rel_c;
  rel_c.x = pos.x - cam->pos.x;
  rel_c.y = pos.y - cam->pos.y;
  rel_c.z = pos.z - cam->pos.z;
  struct Vec3 cam_c = mat3_mul_vec(&cam->view, rel_c);
  int bound = fixmul(m->radius_fix, scale_fix);

  if (cam_c.z + bound < Z_NEAR || cam_c.z - bound > Z_FAR) return;
  int frust_lim = cam_c.z + bound + (4 * FIX_ONE);
  if (cam_c.x - bound > frust_lim || cam_c.x + bound < -frust_lim) return;
  if (cam_c.y - bound > frust_lim || cam_c.y + bound < -frust_lim) return;

  /* Model-to-world rotation & composite model-to-camera matrix */
  struct Mat3 model_rot;
  struct Mat3 model_to_cam;
  mat3_from_euler(&model_rot, yaw, pitch, roll);
  mat3_mul(&model_to_cam, &cam->view, &model_rot);

  /* Transform all model vertices into camera space once (static avoids stack bloat) */
  static struct ClipVert tverts[MAX_MESH_VERTS];
  for (int i = 0; i < m->vert_count; ++i) {
    struct Vec3 lv;
    lv.x = fixmul((int)m->verts[i].x << 8, scale_fix);
    lv.y = fixmul((int)m->verts[i].y << 8, scale_fix);
    lv.z = fixmul((int)m->verts[i].z << 8, scale_fix);
    struct Vec3 cv = mat3_mul_vec(&model_to_cam, lv);
    tverts[i].vx = cam_c.x + cv.x;
    tverts[i].vy = cam_c.y + cv.y;
    tverts[i].vz = cam_c.z + cv.z;
    tverts[i].shade = 32;
    tverts[i].u = 0;
    tverts[i].v = 0;
  }

  /* Evaluate nearby point-light boost once at the mesh origin */
  int pl_boost = eval_point_lights(pos.x, pos.y, pos.z);

  for (int i = 0; i < m->tri_count; ++i) {
    const struct MeshTri* t = &m->tris[i];
    int mat = (int)t->mat;
    if ((t->flags & TRI_FLAG_HULL_TINT) && tint_mat >= 0) mat = tint_mat;

    int shade;
    if (t->flags & TRI_FLAG_EMISSIVE) {
      shade = 60;
    } else {
      struct Vec3 ln;
      ln.x = (int)t->nx << 8;
      ln.y = (int)t->ny << 8;
      ln.z = (int)t->nz << 8;
      struct Vec3 wn = mat3_mul_vec(&model_rot, ln);
      int ndotl = fixmul(wn.x, SUN_X) + fixmul(wn.y, SUN_Y) + fixmul(wn.z, SUN_Z);
      /* Map [-1..+1] to ambient..specular [12..58] */
      shade = 28 + ((ndotl * 24) >> 16) + pl_boost;
      if (wn.y < 0) shade -= 4;
      if (flash_white) shade += 18;
      if (shade < 8) shade = 8;
      if (shade > 63) shade = 63;
    }

    /* Cast vertex indices to int so bcc scales offsets in full 32-bit registers */
    int iv0 = (int)t->v0;
    int iv1 = (int)t->v1;
    int iv2 = (int)t->v2;
    struct ClipVert a = tverts[iv0];
    struct ClipVert b = tverts[iv1];
    struct ClipVert c = tverts[iv2];
    /* Subtle vertical metallic gradient across vertices for crisp 3D depth */
    a.shade = shade + ((int)m->verts[iv0].y >> 6);
    b.shade = shade + ((int)m->verts[iv1].y >> 6);
    c.shade = shade + ((int)m->verts[iv2].y >> 6);

    bool cull = (t->flags & TRI_FLAG_DOUBLE) == 0 && mode != RMODE_TRANSLUCENT;
    clip_and_emit_tri(&a, &b, &c, cam->fov_focal, mat, mode, cull);
  }
}

/* Emit a Z-tested volumetric glowing orb, smoke puff, spark, or ground ring. */
void render3d_emit_fx_orb(const struct Camera* cam, struct Vec3 pos,
                          int radius_fix, unsigned short inner_col,
                          unsigned short outer_col, int kind) {
  struct RenderShare* sh = g_share;
  if (sh->fx_count >= MAX_SCREEN_FX) return;

  struct Vec3 rel;
  rel.x = pos.x - cam->pos.x;
  rel.y = pos.y - cam->pos.y;
  rel.z = pos.z - cam->pos.z;
  struct Vec3 cv = mat3_mul_vec(&cam->view, rel);
  if (cv.z < Z_NEAR || cv.z > Z_FAR) return;

  int vz_s = cv.z >> 4;
  if (vz_s < 1) vz_s = 1;
  int sx = VIEW_CX + ((cv.x >> 4) * cam->fov_focal) / vz_s;
  int sy = VIEW_CY - ((cv.y >> 4) * cam->fov_focal) / vz_s;

  int rad_px = ((radius_fix >> 4) * cam->fov_focal) / vz_s;
  if (rad_px < 1) rad_px = 1;
  int max_rad = (kind == FX_ORB_GLOW) ? 26 : 44;
  if (rad_px > max_rad) rad_px = max_rad;
  int ry_px = (kind == FX_RING_H) ? ((rad_px * 5) >> 4) + 1 : rad_px;

  if (sx + rad_px < 0 || sx - rad_px >= VIEW_W) return;
  if (sy + ry_px < 0 || sy - ry_px >= VIEW_H) return;

  int iz = INVZ_NUM / vz_s;
  if (iz < 1) iz = 1;
  if (iz > 65535) iz = 65535;

  struct ScreenFx fx;
  fx.cx = (short)sx;
  fx.cy = (short)sy;
  fx.rx = (short)rad_px;
  fx.ry = (short)ry_px;
  fx.inv_z = (unsigned short)iz;
  fx.inner_col = inner_col;
  fx.outer_col = outer_col;
  fx.kind = (unsigned char)kind;
  fx.pad = 0;

  int b0 = (sy - ry_px) < 0 ? 0 : ((sy - ry_px) / BAND_H);
  int b1 = (sy + ry_px) >= VIEW_H ? (NUM_BANDS - 1) : ((sy + ry_px) / BAND_H);
  sh->fx[sh->fx_count++] = fx;
  for (int band = b0; band <= b1; ++band) {
    sh->band_fx_count[band]++;
  }
}

/* Emit a glowing 3D energy beam (railgun, ion strike, laser) as stepped orbs. */
void render3d_emit_beam(const struct Camera* cam, struct Vec3 a, struct Vec3 b,
                        int thickness_fix, unsigned short inner_col,
                        unsigned short outer_col, int steps) {
  if (steps < 2) steps = 2;
  for (int i = 0; i <= steps; ++i) {
    struct Vec3 p;
    p.x = a.x + ((b.x - a.x) / steps) * i;
    p.y = a.y + ((b.y - a.y) / steps) * i;
    p.z = a.z + ((b.z - a.z) / steps) * i;
    render3d_emit_fx_orb(cam, p, thickness_fix, inner_col, outer_col, FX_ORB_GLOW);
  }
}

/* Emit a 3D terrain-hugging tactical targeting / blast predictor ring. */
void render3d_emit_ground_ring(const struct Camera* cam, struct Vec3 center,
                               int radius_fix, unsigned short col) {
  for (int i = 0; i < 16; ++i) {
    int ang = (i * ANGLE_COUNT) / 16;
    struct Vec3 p;
    p.x = center.x + fixmul(icos(ang), radius_fix);
    p.z = center.z + fixmul(isin(ang), radius_fix);
    p.y = terrain_height_at(p.x, p.z) + (FIX_ONE >> 2);
    render3d_emit_fx_orb(cam, p, FIX_ONE >> 2, col, col, FX_SPARK);
  }
}

/* Project a 3D world point into 640x480 screen coordinates for HUD sprites. */
bool render3d_project_point(const struct Camera* cam, struct Vec3 world,
                            int* out_sx, int* out_sy, int* out_vz) {
  struct Vec3 rel;
  rel.x = world.x - cam->pos.x;
  rel.y = world.y - cam->pos.y;
  rel.z = world.z - cam->pos.z;
  struct Vec3 cv = mat3_mul_vec(&cam->view, rel);
  *out_vz = cv.z;
  if (cv.z < Z_NEAR) return false;

  int vz_s = cv.z >> 4;
  if (vz_s < 1) vz_s = 1;
  int sx320 = VIEW_CX + ((cv.x >> 4) * cam->fov_focal) / vz_s;
  int sy200 = VIEW_CY - ((cv.y >> 4) * cam->fov_focal) / vz_s;
  *out_sx = sx320 * 2;
  *out_sy = sy200 * 2;
  return (*out_sx >= -32 && *out_sx < SCREEN_W + 32 &&
          *out_sy >= -32 && *out_sy < VIEW_H * 2 + 32);
}

/* Unproject a 640x480 mouse reticle point into a unit world-space ray. */
struct Vec3 render3d_unproject_ray(const struct Camera* cam, int sx640, int sy480) {
  struct Vec3 cam_ray;
  cam_ray.x = ((sx640 - SCREEN_W / 2) * FIX_ONE) / (cam->fov_focal * 2);
  cam_ray.y = ((VIEW_H - sy480) * FIX_ONE) / (cam->fov_focal * 2);
  cam_ray.z = FIX_ONE;
  vec3_normalize(&cam_ray);
  return mat3_mul_vec(&cam->inv_view, cam_ray);
}

/* Rasterize one translucent 50%-blended Z-tested span (shield domes). */
static void raster_span_trans_z(unsigned short* cbuf_row,
                                const unsigned short* zbuf_row,
                                int x0, int count, int z_cur, int dz_dx,
                                unsigned short flat_col) {
  for (int i = 0; i < count; ++i) {
    unsigned short iz = (unsigned short)(z_cur >> 8);
    if (iz > zbuf_row[x0 + i]) {
      cbuf_row[x0 + i] = blend50_color12(cbuf_row[x0 + i], flat_col);
    }
    z_cur += dz_dx;
  }
}

/* Rasterize one ScreenTri clipped to vertical band [band_y0, band_y1). */
static void raster_tri_band(const struct RenderShare* sh,
                            const struct ScreenTri* tri,
                            int band_y0, int band_y1,
                            unsigned short* cbuf, unsigned short* zbuf) {
  bool has_uv = (tri->mode == RMODE_TERRAIN_TEX);
  /* Sort vertices by Y ascending (0 <= 1 <= 2) */
  int x[3], y[3], z[3], l[3], u[3], v[3];
  x[0] = tri->x0; y[0] = tri->y0; z[0] = (int)tri->z0 << 8;
  l[0] = (int)tri->l0 << 10; u[0] = (int)tri->u0 << 10; v[0] = (int)tri->v0 << 10;

  x[1] = tri->x1; y[1] = tri->y1; z[1] = (int)tri->z1 << 8;
  l[1] = (int)tri->l1 << 10; u[1] = (int)tri->u1 << 10; v[1] = (int)tri->v1 << 10;

  x[2] = tri->x2; y[2] = tri->y2; z[2] = (int)tri->z2 << 8;
  l[2] = (int)tri->l2 << 10; u[2] = (int)tri->u2 << 10; v[2] = (int)tri->v2 << 10;

  /* 3-element sorting network on y[] */
  for (int pass = 0; pass < 2; ++pass) {
    for (int i = 0; i < 2; ++i) {
      if (y[i] > y[i + 1]) {
        int t;
        t = x[i]; x[i] = x[i+1]; x[i+1] = t;
        t = y[i]; y[i] = y[i+1]; y[i+1] = t;
        t = z[i]; z[i] = z[i+1]; z[i+1] = t;
        t = l[i]; l[i] = l[i+1]; l[i+1] = t;
        t = u[i]; u[i] = u[i+1]; u[i+1] = t;
        t = v[i]; v[i] = v[i+1]; v[i+1] = t;
      }
    }
  }

  int total_dy = y[2] - y[0];
  if (total_dy <= 0) return;
  if (y[2] <= band_y0 || y[0] >= band_y1) return;

  /* Long edge (0 -> 2) per-scanline gradients */
  int dx02 = ((x[2] - x[0]) << 16) / total_dy;
  int dz02 = (z[2] - z[0]) / total_dy;
  int dl02 = (l[2] - l[0]) / total_dy;
  int du02 = has_uv ? ((u[2] - u[0]) / total_dy) : 0;
  int dv02 = has_uv ? ((v[2] - v[0]) / total_dy) : 0;

  const unsigned short* shade_row =
      &sh->shade_lut[(int)tri->mat * SHADE_STRIDE + (int)tri->fog_tier * SHADE_LEVELS];
  const unsigned short* shade_fog_base =
      &sh->shade_lut[(int)tri->fog_tier * SHADE_LEVELS];
  const unsigned char* tex_base =
      &sh->textures[((int)tri->mat & (TEX_COUNT - 1)) * 256];
  unsigned short trans_col = shade_row[12];

  /* Rasterize upper half (y[0]..y[1]) then lower half (y[1]..y[2]) */
  for (int half = 0; half < 2; ++half) {
    int ya = half == 0 ? y[0] : y[1];
    int yb = half == 0 ? y[1] : y[2];
    int dy_s = yb - ya;
    if (dy_s <= 0) continue;

    int ys = ya < band_y0 ? band_y0 : ya;
    int ye = yb > band_y1 ? band_y1 : yb;
    if (ys >= ye) continue;

    int ia = half == 0 ? 0 : 1;
    int ib = half == 0 ? 1 : 2;
    int dxs = ((x[ib] - x[ia]) << 16) / dy_s;
    int dzs = (z[ib] - z[ia]) / dy_s;
    int dls = (l[ib] - l[ia]) / dy_s;
    int dus = has_uv ? ((u[ib] - u[ia]) / dy_s) : 0;
    int dvs = has_uv ? ((v[ib] - v[ia]) / dy_s) : 0;

    int step_l = ys - y[0];
    int step_s = ys - ya;

    int xl = (x[0] << 16) + dx02 * step_l;
    int zl = z[0] + dz02 * step_l;
    int ll = l[0] + dl02 * step_l;
    int ul = u[0] + du02 * step_l;
    int vl = v[0] + dv02 * step_l;

    int xs = (x[ia] << 16) + dxs * step_s;
    int zs = z[ia] + dzs * step_s;
    int ls = l[ia] + dls * step_s;
    int us = u[ia] + dus * step_s;
    int vs = v[ia] + dvs * step_s;

    for (int py = ys; py < ye; ++py) {
      int lx = xl, rx = xs;
      int lz = zl, rz = zs;
      int l_l = ll, r_l = ls;
      int lu = ul, ru = us;
      int lv = vl, rv = vs;

      if (lx > rx) {
        int t;
        t = lx; lx = rx; rx = t;
        t = lz; lz = rz; rz = t;
        t = l_l; l_l = r_l; r_l = t;
        t = lu; lu = ru; ru = t;
        t = lv; lv = rv; rv = t;
      }

      /* Ceil-fill convention on 16.16 X endpoints */
      int ix0 = (lx + 0xFFFF) >> 16;
      int ix1 = (rx + 0xFFFF) >> 16;
      if (ix1 > ix0 && ix1 > 0 && ix0 < VIEW_W) {
        int span_px = (rx - lx) >> 8;
        if (span_px < 64) span_px = 64;
        int dz_dx = (((rz - lz) << 6) / span_px) << 2;
        int dl_dx = ((r_l - l_l) << 8) / span_px;

        int start_x = ix0 < 0 ? 0 : ix0;
        int end_x = ix1 > VIEW_W ? VIEW_W : ix1;
        int cnt = end_x - start_x;

        if (cnt > 0) {
          int sub_x = ((start_x << 16) - lx) >> 8;
          if (sub_x < 0) sub_x = 0;
          int z_cur = lz + (((dz_dx >> 4) * sub_x) >> 4);
          int l_cur = l_l + (((dl_dx >> 4) * sub_x) >> 4);
          int row_off = (py - band_y0) * VIEW_W;
          int bayer = (py & 1) ? ((start_x & 1) ? 1 : 3) : ((start_x & 1) ? 2 : 0);

          if (tri->mode == RMODE_GOURAUD) {
            raster_span_gouraud_z(&cbuf[row_off + start_x],
                                  &zbuf[row_off + start_x],
                                  cnt | (bayer << 16),
                                  z_cur, dz_dx, l_cur, dl_dx, shade_row);
          } else if (tri->mode == RMODE_TERRAIN_TEX) {
            int du_dx = ((ru - lu) << 8) / span_px;
            int dv_dx = ((rv - lv) << 8) / span_px;
            struct TexSpanArgs ta;
            ta.cbuf_ptr = &cbuf[row_off + start_x];
            ta.zbuf_ptr = &zbuf[row_off + start_x];
            ta.count = cnt;
            ta.bayer_init = bayer << 10;
            ta.z_cur = z_cur;
            ta.dz_dx = dz_dx;
            ta.l_cur = l_cur;
            ta.dl_dx = dl_dx;
            ta.u_cur = lu + (((du_dx >> 4) * sub_x) >> 4);
            ta.du_dx = du_dx;
            ta.v_cur = lv + (((dv_dx >> 4) * sub_x) >> 4);
            ta.dv_dx = dv_dx;
            ta.tex_base = tex_base;
            ta.shade_lut_fog = shade_fog_base;
            raster_span_tex_z(&ta);
          } else {
            raster_span_trans_z(&cbuf[row_off], &zbuf[row_off],
                                start_x, cnt, z_cur, dz_dx, trans_col);
          }
        }
      }

      xl += dx02; zl += dz02; ll += dl02; ul += du02; vl += dv02;
      xs += dxs;  zs += dzs;  ls += dls;  us += dus;  vs += dvs;
    }
  }
}

/* Draw one Z-tested glowing orb, enemy bolt, smoke puff, spark, or shockwave ring. */
static void raster_fx_band(const struct ScreenFx* fx, int band_y0, int band_y1,
                           unsigned short* cbuf, const unsigned short* zbuf) {
  int rx = fx->rx;
  int ry = fx->ry;
  if (rx <= 0 || ry <= 0) return;

  int y0 = fx->cy - ry;
  int y1 = fx->cy + ry;
  if (y0 < band_y0) y0 = band_y0;
  if (y1 >= band_y1) y1 = band_y1 - 1;
  if (y0 > y1) return;

  int x0 = fx->cx - rx;
  int x1 = fx->cx + rx;
  if (x0 < 0) x0 = 0;
  if (x1 >= VIEW_W) x1 = VIEW_W - 1;
  if (x0 > x1) return;

  int r2 = rx * rx;
  if (r2 < 1) r2 = 1;
  int inner_r2 = (r2 * 5) >> 4;
  int ring_lo2 = (r2 * 9) >> 4;
  int rim_lo2 = (r2 * 11) >> 4;

  for (int py = y0; py <= y1; ++py) {
    int dy = ((py - fx->cy) * rx) / ry;
    int dy2 = dy * dy;
    int row_off = (py - band_y0) * VIEW_W;
    for (int px = x0; px <= x1; ++px) {
      int dx = px - fx->cx;
      int d2 = dx * dx + dy2;
      if (d2 > r2) continue;
      if (fx->inv_z <= zbuf[row_off + px]) continue;

      if (fx->kind == FX_ORB_GLOW) {
        unsigned short c = (d2 <= inner_r2) ? fx->inner_col : fx->outer_col;
        cbuf[row_off + px] = add_color12(cbuf[row_off + px], c);
      } else if (fx->kind == FX_ENEMY_BOLT) {
        /* Opaque crimson-magenta core + dark rim so enemy fire pops on snow/sky */
        if (d2 <= inner_r2) cbuf[row_off + px] = fx->inner_col;
        else if (d2 >= rim_lo2 && rx >= 2) cbuf[row_off + px] = RGB12(3, 0, 1);
        else cbuf[row_off + px] = fx->outer_col;
      } else if (fx->kind == FX_RING_H) {
        if (d2 >= ring_lo2) {
          cbuf[row_off + px] = add_color12(cbuf[row_off + px], fx->inner_col);
        }
      } else if (fx->kind == FX_SMOKE) {
        if (((px ^ py) & 1) == 0 || d2 <= inner_r2) {
          cbuf[row_off + px] = blend50_color12(cbuf[row_off + px], fx->outer_col);
        }
      } else {
        cbuf[row_off + px] = (d2 <= ring_lo2 || rx <= 1) ? fx->inner_col : fx->outer_col;
      }
    }
  }
}

/* Render sky, celestial backdrop, solid & translucent polygons, and FX for one band. */
void rasterize_one_band(const struct RenderShare* sh, int band_idx,
                        unsigned short* cbuf, unsigned short* zbuf,
                        volatile short* pixel_fb) {
  int band_y0 = band_idx * BAND_H;
  int band_y1 = band_y0 + BAND_H;

  clear_band_zbuf(zbuf);

  /* 1. Tilted sky gradient, starfield, moon/planet, and panoramic mountains */
  for (int ly = 0; ly < BAND_H; ++ly) {
    int py = band_y0 + ly;
    unsigned short* row = &cbuf[ly * VIEW_W];

    if (sh->roll_slope == 0 && (py < sh->sky_flat_top_y || py >= sh->sky_flat_bot_y)) {
      int grad_idx = 160 + (py - sh->horizon_y);
      if (grad_idx < 0) grad_idx = 0;
      if (grad_idx >= VIEW_H + 64) grad_idx = VIEW_H + 63;
      unsigned c = (unsigned)sh->sky_rows[grad_idx];
      fill_words_fast(row, c | (c << 16), VIEW_W / 2);
      continue;
    }

    for (int px = 0; px < VIEW_W; ++px) {
      int hy = sh->col_horizon_y[px];
      int grad_idx = 160 + (py - hy);
      if (grad_idx < 0) grad_idx = 0;
      if (grad_idx >= VIEW_H + 64) grad_idx = VIEW_H + 63;
      unsigned short col = sh->sky_rows[grad_idx];

      /* Mountain silhouette just above the tilted horizon */
      int mtop = sh->col_mtn_top[px];
      if (py < hy && py >= mtop) {
        int next_mh = sh->mountain_h[(px + 1 < VIEW_W) ? (px + 1) : px];
        col = (next_mh < sh->mountain_h[px] || py <= mtop + 2) ?
              sh->mountain_lit : sh->mountain_col;
      }
      row[px] = col;
    }
  }

  /* Crisp stars in upper sky (deterministic angular hash so stars rotate with yaw) */
  if (sh->biome_id != BIOME_FROSTBITE && band_y0 < sh->sky_flat_bot_y) {
    for (int s = 0; s < 42; ++s) {
      int sang = ((s * 97 + 13) * 41 - sh->cam_yaw) & ANGLE_MASK;
      if (sang > ANGLE_HALF) sang -= ANGLE_COUNT;
      if (sang <= -500 || sang >= 500) continue;
      int sx = VIEW_CX + (sang * VIEW_W) / 900;
      if (sx < 0 || sx >= VIEW_W) continue;
      int sy = sh->col_horizon_y[sx] - 18 - ((s * 53) % 115);
      if (sy >= band_y0 && sy < band_y1 && sy < sh->col_mtn_top[sx]) {
        cbuf[(sy - band_y0) * VIEW_W + sx] = (s & 3) == 0 ? RGB12(8, 15, 13) : RGB12(12, 13, 15);
      }
    }
  }

  /* Moon / gas-giant disc with crescent shadow */
  if (sh->moon_r > 0) {
    int r = sh->moon_r;
    int my0 = sh->moon_y - r;
    int my1 = sh->moon_y + r;
    if (my0 < band_y0) my0 = band_y0;
    if (my1 >= band_y1) my1 = band_y1 - 1;
    for (int py = my0; py <= my1; ++py) {
      int dy = py - sh->moon_y;
      for (int px = sh->moon_x - r; px <= sh->moon_x + r; ++px) {
        if (px < 0 || px >= VIEW_W) continue;
        int hy = sh->horizon_y + (((px - VIEW_CX) * sh->roll_slope) >> 8);
        if (py >= hy - sh->mountain_h[px]) continue;
        int dx = px - sh->moon_x;
        if (dx * dx + dy * dy <= r * r) {
          /* Offset dark sphere creates crescent shadow */
          int sdx = dx + 5;
          int sdy = dy - 3;
          if (sdx * sdx + sdy * sdy > (r - 1) * (r - 1)) {
            cbuf[(py - band_y0) * VIEW_W + px] = sh->moon_col;
          }
        }
      }
    }
  }

  /* 2. Binned opaque & translucent triangles */
  int t_start = sh->band_tri_start[band_idx];
  int t_cnt = sh->band_tri_count[band_idx];
  for (int i = 0; i < t_cnt; ++i) {
    int tidx = (int)sh->band_tri_idx[t_start + i];
    const struct ScreenTri* tri = &sh->tris[tidx];
    raster_tri_band(sh, tri, band_y0, band_y1, cbuf, zbuf);
  }

  /* 3. Binned Z-tested volumetric FX (plasma orbs, sparks, smoke, shockwaves) */
  int f_start = sh->band_fx_start[band_idx];
  int f_cnt = sh->band_fx_count[band_idx];
  for (int i = 0; i < f_cnt; ++i) {
    int fidx = (int)sh->band_fx_idx[f_start + i];
    const struct ScreenFx* fx = &sh->fx[fidx];
    raster_fx_band(fx, band_y0, band_y1, cbuf, zbuf);
  }

  /* 4. Burst-copy completed 320x20 band straight to mapped VGA pixel_fb */
  blit_band_words(pixel_fb + band_y0 * FB_W, cbuf, BAND_WORDS);
}

/* Finalize per-band index lists (appending translucent tris last) before workers run. */
void render3d_finalize_bins(void) {
  struct RenderShare* sh = g_share;

  /* Append translucent triangles after all opaque triangles so 50% blend works */
  for (int i = 0; i < trans_tri_count && sh->tri_count < MAX_SCREEN_TRIS; ++i) {
    struct ScreenTri* st = &trans_tris[i];
    int min_y = st->y0 < st->y1 ? (st->y0 < st->y2 ? st->y0 : st->y2)
                                : (st->y1 < st->y2 ? st->y1 : st->y2);
    int max_y = st->y0 > st->y1 ? (st->y0 > st->y2 ? st->y0 : st->y2)
                                : (st->y1 > st->y2 ? st->y1 : st->y2);
    int b0 = min_y < 0 ? 0 : (min_y / BAND_H);
    int b1 = max_y >= VIEW_H ? (NUM_BANDS - 1) : (max_y / BAND_H);
    sh->tris[sh->tri_count++] = *st;
    for (int b = b0; b <= b1; ++b) sh->band_tri_count[b]++;
  }

  /* Prefix sum for triangle bins */
  int cursor[NUM_BANDS];
  int sum = 0;
  for (int b = 0; b < NUM_BANDS; ++b) {
    sh->band_tri_start[b] = sum;
    cursor[b] = sum;
    sum += sh->band_tri_count[b];
    if (sum > MAX_BIN_INDICES) {
      sh->band_tri_count[b] -= (sum - MAX_BIN_INDICES);
      if (sh->band_tri_count[b] < 0) sh->band_tri_count[b] = 0;
      sum = MAX_BIN_INDICES;
    }
  }

  for (int i = 0; i < sh->tri_count; ++i) {
    const struct ScreenTri* st = &sh->tris[i];
    int min_y = st->y0 < st->y1 ? (st->y0 < st->y2 ? st->y0 : st->y2)
                                : (st->y1 < st->y2 ? st->y1 : st->y2);
    int max_y = st->y0 > st->y1 ? (st->y0 > st->y2 ? st->y0 : st->y2)
                                : (st->y1 > st->y2 ? st->y1 : st->y2);
    int b0 = min_y < 0 ? 0 : (min_y / BAND_H);
    int b1 = max_y >= VIEW_H ? (NUM_BANDS - 1) : (max_y / BAND_H);
    for (int b = b0; b <= b1; ++b) {
      int end_slot = sh->band_tri_start[b] + sh->band_tri_count[b];
      if (cursor[b] < end_slot) {
        sh->band_tri_idx[cursor[b]++] = (unsigned short)i;
      }
    }
  }

  /* Prefix sum for FX bins */
  sum = 0;
  for (int b = 0; b < NUM_BANDS; ++b) {
    sh->band_fx_start[b] = sum;
    cursor[b] = sum;
    sum += sh->band_fx_count[b];
    if (sum > MAX_FX_BIN_INDICES) {
      sh->band_fx_count[b] -= (sum - MAX_FX_BIN_INDICES);
      if (sh->band_fx_count[b] < 0) sh->band_fx_count[b] = 0;
      sum = MAX_FX_BIN_INDICES;
    }
  }

  for (int i = 0; i < sh->fx_count; ++i) {
    const struct ScreenFx* fx = &sh->fx[i];
    int b0 = (fx->cy - fx->ry) < 0 ? 0 : ((fx->cy - fx->ry) / BAND_H);
    int b1 = (fx->cy + fx->ry) >= VIEW_H ? (NUM_BANDS - 1) : ((fx->cy + fx->ry) / BAND_H);
    for (int b = b0; b <= b1; ++b) {
      int end_slot = sh->band_fx_start[b] + sh->band_fx_count[b];
      if (cursor[b] < end_slot) {
        sh->band_fx_idx[cursor[b]++] = (unsigned short)i;
      }
    }
  }
}
