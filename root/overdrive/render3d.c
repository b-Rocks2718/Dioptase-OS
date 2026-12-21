/*
 * OVERDRIVE 3D Rendering Engine (Hybrid Perspective Road + True 3D Shaded
 * Polygonal Supercars + Vaulted Tunnels + Y-Forks + Live Rearview Mirror +
 * Spinning 3D Garage Showcase).
 *
 * Every rendering pass is band-clamped to [y0, y1) so 3 CPU cores can render
 * disjoint horizontal strips of the 320x236 backbuffer concurrently with zero
 * synchronization overhead and minimal 16-entry TLB pressure.
 */

#include "overdrive.h"

/* ---- Small helpers ---- */

static unsigned short* biome_shade_row(int biome, int shade) {
  int b = clamp_i(biome, 0, NUM_BIOMES - 1);
  int s = clamp_i(shade, 0, NUM_SHADE_LEVELS - 1);
  return &g_pal_shade[((b << 4) + s) << 8];
}

/* Blend two 12-bit 0x0BGR colors by t in 0..16. */
static unsigned short lerp_bgr12(unsigned short a, unsigned short b, int t) {
  int ra = a & 15, ga = (a >> 4) & 15, ba = (a >> 8) & 15;
  int rb = b & 15, gb = (b >> 4) & 15, bb = (b >> 8) & 15;
  int r = ra + (((rb - ra) * t) >> 4);
  int g = ga + (((gb - ga) * t) >> 4);
  int bl = ba + (((bb - ba) * t) >> 4);
  return (unsigned short)((bl << 8) | (g << 4) | r);
}

/* Precomputed half-height LUT for Starlight planet tilted ring (rx = -42..+42). */
static const unsigned char g_ring_ey[85] = {
  0,1,2,3,3,4,4,4,5,5,5,6,6,6,6,7,7,7,7,7,7,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,
  9,
  8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,7,7,7,7,7,7,6,6,6,6,5,5,5,4,4,4,3,3,2,1,0
};

/* ---- 1. Frame Projection Setup (runs once per frame on main core) ---- */

void render_prepare_scene(void) {
  struct RenderScene* sc = &g_scene;
  const struct BiomeDesc* bm = &g_biomes[g_biome];
  int total_z = g_seg_count * SEG_LEN;
  int wz, base_seg, seg_frac;
  int cam_y, cam_x, fov, horizon_y;
  int dx_accum = 0;
  int x_accum = 0;
  int max_y = VIEW_H;
  int i;

  sc->biome = g_biome;
  sc->frame = g_race_ticks;
  sc->state = g_state;
  sc->cam_mode = g_cam_mode;
  sc->garage_car = g_garage_car;
  sc->mirror_on = g_mirror_on && (g_state == STATE_RACE || g_state == STATE_COUNTDOWN);
  sc->countdown = g_countdown;
  sc->go_timer = g_go_timer;
  sc->player = g_scene.player;

  if (g_seg_count <= 0) {
    sc->proj_count = 0;
    return;
  }

  /* Camera sits slightly behind player in Chase/Wide cam, or on nose in Bumper cam. */
  {
    int cam_back = (g_cam_mode == CAM_BUMPER) ? 90 : (g_cam_mode == CAM_WIDE ? 520 : 420);
    int cam_h = (g_cam_mode == CAM_BUMPER) ? 960 : (g_cam_mode == CAM_WIDE ? 1760 : 1580);
    int raw_z = sc->player.z - cam_back;
    wz = raw_z % total_z;
    if (wz < 0) wz += total_z;
    base_seg = wz / SEG_LEN;
    seg_frac = wz - base_seg * SEG_LEN;
    cam_y = track_interp_y(wz) + cam_h + (sc->player.y > 0 ? (sc->player.y >> 1) : 0);
    /* Camera trails car laterally with subtle drift offset */
    cam_x = sc->player.x + (sc->player.drift_dir * 95);
    /* Dynamic FOV punch during boost surge! */
    fov = (g_cam_mode == CAM_WIDE) ? 132 : 150;
    if (sc->player.boost_timer > 0) {
      int extra = sc->player.boost_tier * 6;
      fov -= extra;
    }
    /* Camera shake on impact or tier-3 boost */
    if (sc->player.shake > 0) {
      int s = (sc->player.shake > 10) ? 4 : 2;
      cam_y += ((g_race_ticks & 1) ? s : -s) * 28;
      cam_x += ((g_race_ticks & 2) ? s : -s) * 18;
    }
  }

  /* Subtle dynamic horizon pitch based on road slope ahead */
  {
    int y_here = g_segs[base_seg].world_y;
    int y_ahead = g_segs[(base_seg + 8) % g_seg_count].world_y;
    int slope = (y_ahead - y_here) >> 7;
    horizon_y = 96 + clamp_i(slope, -8, 8);
  }

  sc->cam_x = cam_x;
  sc->cam_y = cam_y;
  sc->cam_z = wz;
  sc->cam_fov = fov;
  sc->cam_roll = sc->player.roll;
  sc->horizon_y = horizon_y;
  sc->base_seg = base_seg;

  /* Project DRAW_DIST segments ahead from near to far. */
  dx_accum = -(g_segs[base_seg].curve * seg_frac) / SEG_LEN;
  x_accum = 0;

  for (i = 0; i < DRAW_DIST; ++i) {
    int sidx = (base_seg + i) % g_seg_count;
    struct Segment* seg = &g_segs[sidx];
    struct ProjSeg* ps = &sc->proj[i];
    int dz = i * SEG_LEN - seg_frac + 140;
    int scale, sx, sy, hw, fpx, shade;
    int next_y;

    if (dz < 60) dz = 60;
    /* Perspective scale in 16.16 fixed point: (fov * 65536) / dz */
    scale = (fov << 16) / dz;
    sx = (VIEW_W >> 1) + fixmul((x_accum >> 2) - cam_x, scale);
    sy = horizon_y - fixmul(seg->world_y - cam_y, scale);
    hw = fixmul((ROAD_HALF_W * seg->width_scale) >> 8, scale);
    fpx = (seg->fork_gap > 0) ? fixmul(seg->fork_gap, scale) : 0;

    /* Compute dynamic lighting & distance fog shade (0..15) */
    shade = (i * 9) / DRAW_DIST;
    if (shade > 9) shade = 9;
    next_y = g_segs[(sidx + 1) % g_seg_count].world_y;
    if (seg->flags & SEG_F_TUNNEL) {
      shade = seg->light ? 13 : 11;
    } else if (bm->is_night) {
      /* Headlight illumination cone on near segments! */
      if (i < 16) {
        shade = (i < 8) ? 13 : 12;
      } else if (seg->light && i < 55) {
        shade = 12;
      } else {
        shade = clamp_i(shade + 2, 2, 10);
      }
    } else {
      if (next_y < seg->world_y - 24 && i < 60 && shade < 9) {
        shade += 1; /* Downhill shadow */
      }
    }

    ps->seg_idx = sidx;
    ps->sx_l = sx - fpx;
    ps->sx_r = sx + fpx;
    ps->sy = sy;
    ps->half_w = hw;
    ps->scale = scale;
    ps->clip_y = max_y;
    ps->fork_px = fpx;
    ps->shade = (unsigned char)shade;
    ps->flags = seg->flags;
    ps->tunnel_lit = seg->light;

    if (sy < max_y) max_y = sy;
    x_accum += dx_accum;
    dx_accum += seg->curve;
  }
  sc->proj_count = DRAW_DIST;

  /* Speed lines intensity at high speeds / Overdrive boost */
  if (sc->player.boost_timer > 0) {
    sc->speed_lines = 10 + sc->player.boost_tier * 2;
  } else if (sc->player.speed > 27500) {
    sc->speed_lines = (sc->player.speed - 27500) / 700;
    if (sc->speed_lines > 8) sc->speed_lines = 8;
  } else {
    sc->speed_lines = 0;
  }
}

/* ---- 2. Skybox, Celestial Bodies & 3-Layer Parallax Horizon ---- */

static void draw_sky_and_horizon(struct RenderScene* sc, unsigned short* buf, int y0, int y1) {
  const struct BiomeDesc* bm = &g_biomes[sc->biome];
  int hor = sc->horizon_y;
  int sky_end = hor + 10;
  int y;
  int sun_x, sun_y;

  if (sc->biome == BIOME_STARLIGHT) {
    /* Frame ringed Dioptase planet cleanly in upper-right cosmos (clear of popups & horizon!) */
    sun_x = 224 - (((sc->sky_scroll >> 5) & 15) - 8);
    sun_y = clamp_i(hor - 48, 36, 52);
  } else if (sc->biome == BIOME_CANYON) {
    /* Keep blazing desert sun well inside frame & clear of top-left POS HUD */
    sun_x = 92 + (((256 - (sc->sky_scroll >> 3)) & 127));
    sun_y = clamp_i(hor - 38, 34, 62);
  } else if (sc->biome == BIOME_EMERALD) {
    /* Classic OutRun sunset sun framed over the open sunlit turquoise ocean */
    sun_x = 228 - (((sc->sky_scroll >> 4) & 31) - 16);
    sun_y = hor - 30;
  } else if (sc->biome == BIOME_ALPINE) {
    /* Keep full lunar disc cleanly unclipped below top HUD */
    sun_x = 96 + (((256 - (sc->sky_scroll >> 3)) & 127));
    sun_y = clamp_i(hor - 38, 34, 58);
  } else {
    sun_x = 96 + (((256 - (sc->sky_scroll >> 3)) & 127));
    sun_y = clamp_i(hor - 36, 34, 60);
  }

  if (sky_end > y1) sky_end = y1;
  if (sky_end <= y0) return;

  /* Step 1: Smooth 4x2 ordered-dithered 12-bit sky gradient */
  for (y = y0; y < sky_end; ++y) {
    unsigned short* row = buf + y * VIEW_W;
    int t, step;
    unsigned short c0, c1;
    if (hor <= 1) {
      draw_dither_sky_row(row, y, bm->sky_bot, bm->sky_bot, 0);
      continue;
    }
    {
      int mid = hor >> 1;
      int seg_t, sub;
      if (y < mid) {
        seg_t = (y * 64) / (mid > 0 ? mid : 1);
        t = seg_t >> 2;
        sub = seg_t & 3;
        c0 = lerp_bgr12(bm->sky_top, bm->sky_mid, t);
        c1 = lerp_bgr12(bm->sky_top, bm->sky_mid, t < 15 ? t + 1 : 15);
      } else {
        int denom = hor - mid;
        int yy = y - mid;
        if (yy > denom) yy = denom;
        seg_t = (yy * 64) / (denom > 0 ? denom : 1);
        t = seg_t >> 2;
        sub = seg_t & 3;
        c0 = lerp_bgr12(bm->sky_mid, bm->sky_bot, t);
        c1 = lerp_bgr12(bm->sky_mid, bm->sky_bot, t < 15 ? t + 1 : 15);
      }
      step = sub;
      draw_dither_sky_row(row, y, c0, c1, step);
    }
  }

  /* Step 2: Twinkling Starfield (night / alpine / starlight biomes) */
  if (bm->is_night || sc->biome == BIOME_STARLIGHT) {
    int s;
    int num_stars = (sc->biome == BIOME_STARLIGHT) ? 64 : 40;
    for (s = 0; s < num_stars; ++s) {
      int sx = ((s * 97 + 13 - (sc->sky_scroll >> 4)) % VIEW_W + VIEW_W) % VIEW_W;
      int sy = (s * 43 + 7) % (hor > 20 ? hor - 10 : 10);
      if (sy >= y0 && sy < sky_end) {
        int tw = ((sc->frame >> 3) + s) & 7;
        unsigned short col = (tw == 0) ? 0x0FFF : ((s & 3) == 0 ? 0x0FE8 : 0x099A);
        buf[sy * VIEW_W + sx] = col;
      }
    }
  }

  /* Step 3: True 12-bit alpha-blended shimmering Aurora Borealis curtains on Alpine Midnight! */
  if (sc->biome == BIOME_ALPINE) {
    int x;
    int shimmer = (sc->frame >> 2);
    for (x = 0; x < VIEW_W; x += 2) {
      int w1 = fast_sin(((x * 2) + shimmer + (sc->sky_scroll >> 3)) & TRIG_MASK) >> 12;
      int w2 = fast_sin(((x * 5) - shimmer + (sc->sky_scroll >> 2)) & TRIG_MASK) >> 13;
      int ay = 26 + w1 + (w2 >> 1);
      int h = 16 + ((fast_sin(((x * 3) + shimmer) & TRIG_MASK)) >> 13);
      int dy;
      int half_h = (h >> 1);
      int denom = half_h + 1;
      for (dy = 0; dy < h; ++dy) {
        int py = ay + dy;
        if (py >= y0 && py < sky_end && py < hor - 12) {
          int dist_mid = abs_i(dy - half_h);
          int alpha = clamp_i(9 - (dist_mid * 9) / denom, 2, 9);
          unsigned short acol = (dy > half_h) ? 0x06F4 : 0x0C74;
          unsigned short* p = &buf[py * VIEW_W + x];
          unsigned short a0 = p[0];
          int ra = a0 & 15, ga = (a0 >> 4) & 15, ba = (a0 >> 8) & 15;
          int rb = acol & 15, gb = (acol >> 4) & 15, bb = (acol >> 8) & 15;
          unsigned short b = (unsigned short)(((ba + (((bb - ba) * alpha) >> 4)) << 8) |
                                              ((ga + (((gb - ga) * alpha) >> 4)) << 4) |
                                              (ra + (((rb - ra) * alpha) >> 4)));
          p[0] = b;
          p[1] = b;
        }
      }
    }
  } else if (sc->biome == BIOME_STARLIGHT) {
    /* Subtle emerald & violet cosmic nebula ribbon across left-center sky void */
    int x;
    for (x = 0; x < 176; x += 2) {
      int w = fast_sin(((x * 3) + (sc->sky_scroll >> 3)) & TRIG_MASK) >> 13;
      int ny0 = clamp_i(hor - 38 + w, y0, sky_end);
      int ny1 = clamp_i(hor - 10 + (w >> 1), y0, sky_end);
      int ny;
      for (ny = ny0; ny < ny1; ++ny) {
        unsigned short* p = &buf[ny * VIEW_W + x];
        int edge = (ny - ny0 < 4 || ny1 - ny < 4 || x > 144);
        unsigned short ncol = ((x + ny) & 16) ? 0x0643 : 0x0625;
        unsigned short b = lerp_bgr12(p[0], ncol, edge ? 3 : 6);
        p[0] = b;
        p[1] = b;
      }
    }
  }

  /* Step 4: Celestial Body (Slatted OutRun Sunset Sun / Ice Moon / Crescent Ringed Planet!) */
  {
    int rad = (sc->biome == BIOME_STARLIGHT) ? 21 : ((sc->biome == BIOME_EMERALD) ? 22 : 17);
    int sy_start = clamp_i(sun_y - rad - 4, y0, sky_end);
    int sy_end = clamp_i(sun_y + rad + 4, y0, sky_end);

    /* Starlight Planet: Back upper arc of tilted ivory-gold ring (O(1) LUT, occluded by sphere!) */
    if (sc->biome == BIOME_STARLIGHT) {
      int rx;
      for (rx = -42; rx <= 42; ++rx) {
        int px = sun_x + rx;
        int ey = (int)g_ring_ey[rx + 42];
        int py = sun_y + (rx * 2) / 9 - ey;
        if (px >= 0 && px < VIEW_W) {
          if (py >= y0 && py < sky_end) buf[py * VIEW_W + px] = 0x079B;
          if (py + 1 >= y0 && py + 1 < sky_end) buf[(py + 1) * VIEW_W + px] = 0x0468;
        }
      }
    }

    /* Feathered 2-ring atmospheric glow halo behind Emerald & Canyon suns (skips occluded core!) */
    if (sc->biome == BIOME_EMERALD || sc->biome == BIOME_CANYON) {
      int hrad = rad + 7;
      int hy0 = clamp_i(sun_y - hrad, y0, sky_end);
      int hy1 = clamp_i(sun_y + hrad, y0, sky_end);
      for (y = hy0; y < hy1; ++y) {
        int dy = y - sun_y;
        int r2 = hrad * hrad - dy * dy;
        int hdx = 0;
        int core_r2 = rad * rad - dy * dy;
        int core_dx = -1;
        if (r2 <= 0) continue;
        while ((hdx + 1) * (hdx + 1) <= r2) ++hdx;
        if (core_r2 > 0 && !(sc->biome == BIOME_EMERALD &&
            (dy == 4 || dy == 9 || dy == 10 || dy == 14 || dy == 15 || dy >= 18))) {
          core_dx = 0;
          while ((core_dx + 1) * (core_dx + 1) <= core_r2) ++core_dx;
        }
        {
          int x0 = clamp_i(sun_x - hdx, 0, VIEW_W);
          int x1 = clamp_i(sun_x + hdx + 1, 0, VIEW_W);
          unsigned short* row = buf + y * VIEW_W;
          int hx;
          for (hx = x0; hx < x1; ++hx) {
            int adx = abs_i(hx - sun_x);
            int alpha;
            if (adx <= core_dx) {
              hx = sun_x + core_dx;
              continue;
            }
            alpha = (adx > hdx - 3) ? 2 : 5;
            row[hx] = lerp_bgr12(row[hx], bm->sun_col_b, alpha);
          }
        }
      }
    }

    for (y = sy_start; y < sy_end; ++y) {
      int dy = y - sun_y;
      int r2 = rad * rad - dy * dy;
      int dx = 0;
      if (r2 <= 0) continue;
      while ((dx + 1) * (dx + 1) <= r2) ++dx;

      /* Classic OutRun widening sunset slats across lower half of sun! */
      if (sc->biome == BIOME_EMERALD) {
        if (dy == 4 || dy == 9 || dy == 10 || dy == 14 || dy == 15 || dy >= 18) continue;
      }

      if (sc->biome == BIOME_STARLIGHT) {
        /* True 3D spherical crescent terminator lighting (sunlit emerald-teal -> deep cosmic shadow!) */
        int x0 = clamp_i(sun_x - dx, 0, VIEW_W);
        int x1 = clamp_i(sun_x + dx + 1, 0, VIEW_W);
        unsigned short* row = buf + y * VIEW_W;
        int px;
        for (px = x0; px < x1; ++px) {
          int sx = px - sun_x;
          int lit = (-sx * 10 - dy * 7 + 160);
          int t = clamp_i(16 - (lit / 20), 0, 15);
          unsigned short base_c = lerp_bgr12(0x0CF9, 0x0421, t);
          if (((dy + (sx >> 2)) & 7) == 0 && t < 11) {
            base_c = lerp_bgr12(base_c, 0x0EFB, 4);
          }
          row[px] = base_c;
        }
      } else {
        int t = ((dy + rad) * 16) / (rad * 2);
        unsigned short col = lerp_bgr12(bm->sun_col_a, bm->sun_col_b, clamp_i(t, 0, 15));
        fill_span_u16(buf + y * VIEW_W, sun_x - dx, sun_x + dx + 1, col);
      }
    }

    /* Starlight Planet: Front lower arc of tilted ivory-gold ring (O(1) LUT, crosses planet cleanly!) */
    if (sc->biome == BIOME_STARLIGHT) {
      int rx;
      for (rx = -42; rx <= 42; ++rx) {
        int px = sun_x + rx;
        int ey = (int)g_ring_ey[rx + 42];
        int py = sun_y + (rx * 2) / 9 + ey;
        if (px >= 0 && px < VIEW_W) {
          if (py - 1 >= y0 && py - 1 < sky_end && (rx < -30 || rx > 30)) buf[(py - 1) * VIEW_W + px] = 0x09DE;
          if (py >= y0 && py < sky_end) buf[py * VIEW_W + px] = 0x0EFF;
          if (py + 1 >= y0 && py + 1 < sky_end) buf[(py + 1) * VIEW_W + px] = 0x09CE;
          if (py + 2 >= y0 && py + 2 < sky_end) buf[(py + 2) * VIEW_W + px] = 0x058A;
        }
      }
    }
  }

  /* Step 5: Full-Width Wrapping Multi-Depth Atmospheric Parallax Horizons! */
  if (sc->biome == BIOME_NEON) {
    /* Glowing Cyber-Tokyo Skyscrapers with 2 depth layers + twinkling lit windows */
    int bx_far = sc->sky_scroll >> 2;
    int bx_near = sc->sky_scroll >> 1;
    int b;
    /* Far hazy skyline silhouettes */
    for (b = -2; b < 24; ++b) {
      int id = ((b + (bx_far / 16)) & 31);
      int x0 = b * 16 - (bx_far % 16);
      int bw = 12 + (id & 3) * 2;
      int bh = 22 + ((id * 23) % 34);
      int top = hor - bh;
      int ry0 = clamp_i(top, y0, sky_end);
      int ry1 = clamp_i(hor + 2, y0, sky_end);
      unsigned short fcol = lerp_bgr12(bm->horizon_far, bm->sky_bot, 7);
      for (y = ry0; y < ry1; ++y) {
        fill_span_u16(buf + y * VIEW_W, x0, x0 + bw, fcol);
      }
    }
    /* Near bold skyscrapers with neon rooflines & lit windows */
    for (b = -2; b < 22; ++b) {
      int id = ((b + (bx_near / 20)) & 31);
      int x0 = b * 20 - (bx_near % 20);
      int bw = 14 + (id & 3) * 2;
      int bh = 14 + ((id * 29) % 32);
      int top = hor - bh;
      int ry0 = clamp_i(top, y0, sky_end);
      int ry1 = clamp_i(hor + 2, y0, sky_end);
      for (y = ry0; y < ry1; ++y) {
        unsigned short* row = buf + y * VIEW_W;
        fill_span_u16(row, x0, x0 + bw, (id & 1) ? bm->horizon_far : bm->horizon_near);
        if (y == top) {
          fill_span_u16(row, x0, x0 + bw, (id & 2) ? 0x0F4F : 0x0FE2);
        } else if (((y - top) & 3) == 2 && y < hor - 2) {
          int wx;
          for (wx = x0 + 2; wx < x0 + bw - 2; wx += 4) {
            if (wx >= 0 && wx + 1 < VIEW_W && (((wx * 7 + y * 11 + id) & 7) < 3)) {
              unsigned short wcol = ((id + y) & 4) ? 0x0FE5 : 0x05CF;
              row[wx] = wcol;
              row[wx + 1] = wcol;
            }
          }
        }
      }
    }
  } else {
    /* Seamless full-320px 3-depth atmospheric mountains / mesas / coastal headlands */
    int x;
    int scroll_far = sc->sky_scroll >> 3;
    int scroll_mid = sc->sky_scroll >> 2;
    int scroll_near = sc->sky_scroll >> 1;
    unsigned short c_haze = (sc->biome == BIOME_ALPINE) ? 0x0421 : lerp_bgr12(bm->horizon_far, bm->sky_bot, 9);
    unsigned short c_far = (sc->biome == BIOME_ALPINE) ? 0x0211 : lerp_bgr12(bm->horizon_far, bm->sky_bot, 4);
    unsigned short c_near = (sc->biome == BIOME_ALPINE) ? 0x0111 : bm->horizon_near;
    unsigned int c2_haze = (unsigned int)c_haze | ((unsigned int)c_haze << 16);
    unsigned int c2_far = (unsigned int)c_far | ((unsigned int)c_far << 16);
    unsigned int c2_near = (unsigned int)c_near | ((unsigned int)c_near << 16);
    int is_alpine = (sc->biome == BIOME_ALPINE);
    int is_emerald = (sc->biome == BIOME_EMERALD);
    int is_canyon = (sc->biome == BIOME_CANYON);
    int is_star = (sc->biome == BIOME_STARLIGHT);

    for (x = 0; x < VIEW_W; x += 2) {
      int a0 = ((x + scroll_far) * 2) & TRIG_MASK;
      int a1 = ((x + scroll_mid) * 3) & TRIG_MASK;
      int a2 = ((x + scroll_mid) * 7) & TRIG_MASK;
      int a3 = ((x + scroll_near) * 4) & TRIG_MASK;
      int h_haze = 20 + ((fast_sin(a0) + (fast_sin(a1) >> 1)) >> 13);
      int h_far = 14 + ((fast_sin(a1) + (fast_sin(a2) >> 1)) >> 13);
      int h_near = 7 + (fast_sin(a3) >> 14);
      int yh, yf, yn;

      if (is_canyon) {
        /* Towering stepped Monument Valley flat-top red rock mesas & buttes! */
        int m_far = 26 + ((fast_sin(a0) + (fast_sin(a1) >> 1)) >> 12);
        int m_mid = 18 + ((fast_sin(a1) + (fast_sin(a2) >> 1)) >> 12);
        int m_nr  = 11 + (fast_sin(a3) >> 13);
        h_haze = (m_far > 30) ? 30 : (m_far < 14 ? 14 : m_far);
        h_far  = (m_mid > 22) ? 22 : (m_mid < 8 ? 8 : m_mid);
        h_near = (m_nr  > 13) ? 13 : (m_nr  < 4 ? 4 : m_nr);
      } else if (is_emerald) {
        /* Smoothly tapered coastal headland sloping gently into sunlit ocean bay! */
        if (x > 130) {
          int taper = 220 - x;
          if (taper < 0) taper = 0;
          h_haze = (h_haze * taper) / 90;
          h_far = (h_far * taper) / 90;
          h_near = (h_near * taper) / 90;
        }
      } else if (is_alpine) {
        /* Steep, razor-apex triangular Alpine peaks with true elevation snowline! */
        int p0 = ((x + scroll_far) * 3) & 127;
        int p1 = ((x + scroll_mid) * 4) & 127;
        int p2 = ((x + scroll_near) * 5) & 63;
        if (p0 > 63) p0 = 127 - p0;
        if (p1 > 63) p1 = 127 - p1;
        if (p2 > 31) p2 = 63 - p2;
        h_haze = 7 + ((p0 * 3) >> 3); /* 7..30 distant alpine peaks */
        h_far  = 4 + ((p1 * 3) >> 3); /* 4..27 steep snow-capped main peaks */
        h_near = 2 + (p2 >> 2);       /* 2..9 dark pine foothills */
      } else if (is_star) {
        /* Rolling cosmic nebula clouds along the orbital horizon */
        h_haze = 12 + (fast_sin(a0) >> 14);
        h_far = 7 + (fast_sin(a1) >> 14);
        h_near = 3;
      }

      yh = hor - h_haze;
      yf = hor - h_far;
      yn = hor - h_near;
      {
        int top_y = yh < yf ? yh : yf;
        int y_lo = (top_y < y0) ? y0 : (top_y > sky_end ? sky_end : top_y);
        int y_hi = (hor + 2 < y0) ? y0 : (hor + 2 > sky_end ? sky_end : hor + 2);
        if (y_lo < y_hi) {
          unsigned int* dst32 = (unsigned int*)(buf + y_lo * VIEW_W + x);
          for (y = y_lo; y < y_hi; ++y) {
            unsigned int c2;
            if (y >= yn) c2 = c2_near;
            else if (y >= yf) c2 = c2_far;
            else c2 = c2_haze;
            if (is_alpine && y >= yf && y < hor - 16) {
              /* True elevation snowline in 0x0BGR: crisp ice-white -> glacial blue! */
              int alt = (hor - 16) - y;
              c2 = (alt > 4) ? 0x0FED0FEDu : ((alt > 2) ? 0x0CB90CB9u : 0x08750875u);
            } else if (is_canyon && (y == yf || y == yf + 1) && h_far >= 21) {
              c2 = 0x048E048Eu; /* Warm sunlit sandstone mesa cap rim */
            }
            dst32[0] = c2;
            dst32 += (VIEW_W >> 1);
          }
        }
      }
    }
  }
}

/* ---- 3. Perspective Road, Terrain, Y-Forks & Vaulted Tunnels ---- */

/* Render one road deck centered at cx with half-width hw on scanline row. */
static void draw_single_road_deck(unsigned short* row, int y, int cx, int hw,
                                  int stripe, unsigned char flags,
                                  int skid_l, int skid_r, int biome,
                                  const struct BiomeDesc* bm,
                                  unsigned short* pal, int frame) {
  int rumble_w = hw >> 3;
  int lane_w = hw >> 5;
  int x_rl, x_rr, x_cl, x_cr;
  unsigned short c_road = pal[stripe ? bm->road_a : bm->road_b];
  unsigned short c_rumble = pal[stripe ? bm->rumble_a : bm->rumble_b];
  unsigned short c_lane = pal[(int)bm->lane_col];

  if (rumble_w < 1) rumble_w = 1;
  if (lane_w < 1) lane_w = 1;

  x_rl = cx - hw;
  x_rr = cx + hw;
  x_cl = x_rl - rumble_w;
  x_cr = x_rr + rumble_w;

  /* Rumble curbs (or glowing energy rails on Starlight Skyway!) */
  fill_span_u16(row, x_cl, x_rl, c_rumble);
  fill_span_u16(row, x_rr, x_cr, c_rumble);

  /* Main asphalt surface */
  fill_span_u16(row, x_rl, x_rr, c_road);

  /* Crisp continuous outer road-edge markings (faded cleanly before horizon noise) */
  if (hw >= 12) {
    unsigned short c_edge = (biome == BIOME_NEON || biome == BIOME_STARLIGHT || biome == BIOME_VOLCANIC)
                            ? c_lane : pal[15];
    fill_span_u16(row, x_rl + 1, x_rl + 1 + lane_w, c_edge);
    fill_span_u16(row, x_rr - 1 - lane_w, x_rr - 1, c_edge);
  }
  /* Starlight Skyway futuristic glowing orbital deck panel seams! */
  if (biome == BIOME_STARLIGHT && stripe && hw >= 18 && (y & 7) == 0) {
    fill_span_u16(row, x_rl + 2, x_rr - 2, pal[42]);
  }

  /* Tasteful sparse wet asphalt reflections near outer lanes (keeps lane markings razor-sharp!) */
  if ((flags & SEG_F_WET) && hw > 24 && ((y & 3) == 0)) {
    int side = ((y >> 2) & 1) ? 1 : -1;
    int glint_x = cx + side * ((hw * 42) >> 6) + ((((y * 11 + frame * 3) & 15) - 8) * hw / 128);
    unsigned short gc = (biome == BIOME_NEON) ? pal[((y >> 2) & 2) ? 60 : 91] : pal[14];
    fill_span_u16(row, glint_x - lane_w, glint_x + lane_w + 1, gc);
  }

  /* 3-Lane dashed lines (two lane dividers at -hw/3 and +hw/3, fade cleanly in distance) */
  if (stripe && hw >= 11) {
    int d = (hw * 21) >> 6;  /* ~hw / 3 */
    fill_span_u16(row, cx - d - lane_w, cx - d + lane_w, c_lane);
    fill_span_u16(row, cx + d - lane_w, cx + d + lane_w, c_lane);
  }

  /* Checkered start/finish & checkpoint strip across the road! */
  if ((flags & SEG_F_CHECKPOINT) && hw >= 6) {
    int sq = hw >> 2;
    int k;
    if (sq < 2) sq = 2;
    for (k = -4; k < 4; ++k) {
      int sx0 = cx + k * sq;
      unsigned short cc = (((k + (y >> 1)) & 1) == 0) ? pal[15] : pal[17];
      fill_span_u16(row, sx0, sx0 + sq, cc);
    }
  }

  /* Sleek glowing Turbo Boost Pad Chevrons embedded cleanly in left/center/right lane! */
  if ((flags & (SEG_F_BOOST_L | SEG_F_BOOST_C | SEG_F_BOOST_R)) && hw >= 10) {
    int bw = (hw * 11) >> 6;
    int phase = ((y + frame) & 7);
    if (bw >= 3 && phase < 5) {
      int ch = (bw * phase) >> 3;
      int arm = (bw >> 2) + 1;
      unsigned short bc = (phase < 2) ? 0x0FEF : 0x0EC3;  /* Crisp electric aqua/cyan chevron */
      int bx_list[3], bcnt = 0, bi;
      if (flags & SEG_F_BOOST_L) bx_list[bcnt++] = cx - ((hw * 40) >> 6);
      if (flags & SEG_F_BOOST_C) bx_list[bcnt++] = cx;
      if (flags & SEG_F_BOOST_R) bx_list[bcnt++] = cx + ((hw * 40) >> 6);
      for (bi = 0; bi < bcnt; ++bi) {
        int bx = bx_list[bi];
        fill_span_u16(row, bx - ch - arm, bx - ch + 1, bc);
        fill_span_u16(row, bx + ch, bx + ch + arm + 1, bc);
      }
    }
  }

  /* Dynamic tire skidmarks laid down by drifting! */
  if ((skid_l > 0 || skid_r > 0) && hw >= 24) {
    unsigned short sc_col = pal[16];
    int tw = lane_w + 1;
    if (skid_l > 0) {
      int sx = cx + ((skid_l - 8) * hw) / 8;
      fill_span_u16(row, sx - tw, sx, sc_col);
    }
    if (skid_r > 0) {
      int sx = cx + ((skid_r - 8) * hw) / 8;
      fill_span_u16(row, sx, sx + tw, sc_col);
    }
  }

  /* Bridge side guardrails */
  if ((flags & SEG_F_BRIDGE) && hw >= 12) {
    int gw = rumble_w;
    unsigned short gc = pal[12];
    fill_span_u16(row, x_cl - gw, x_cl, gc);
    fill_span_u16(row, x_cr, x_cr + gw, gc);
  }
}

static void draw_road_band(struct RenderScene* sc, unsigned short* buf, int y0, int y1) {
  const struct BiomeDesc* bm = &g_biomes[sc->biome];
  int max_y = VIEW_H;
  int i;

  /* Deferred fallback ground fill happens after segment loop for zero overdraw. */

  /* Walk front-to-back across projected segments (bottom of screen up to horizon) */
  for (i = 0; i < sc->proj_count - 1; ++i) {
    struct ProjSeg* p0 = &sc->proj[i];
    struct ProjSeg* p1 = &sc->proj[i + 1];
    int y_bot = p0->sy;
    int y_top = p1->sy;
    int dy, ry_top, ry_bot, y;
    int stripe, has_fork;
    unsigned short* pal;
    unsigned short c_grass_l, c_grass_r;
    struct Segment* seg;

    if (y_bot > max_y) y_bot = max_y;
    if (y_top >= y_bot) continue;
    max_y = y_top;

    /* Clip segment's vertical span to this core's band [y0, y1) BEFORE palette/stripe work! */
    ry_top = (y_top < y0) ? y0 : y_top;
    ry_bot = (y_bot > y1) ? y1 : y_bot;
    if (ry_top >= ry_bot) continue;

    stripe = ((p0->seg_idx / 3) & 1);
    pal = biome_shade_row(sc->biome, p0->shade);
    c_grass_l = pal[stripe ? bm->grass_a : bm->grass_b];
    c_grass_r = pal[stripe ? bm->shoulder_r_a : bm->shoulder_r_b];
    seg = &g_segs[p0->seg_idx];
    has_fork = (p0->fork_px > 0 || p1->fork_px > 0);

    dy = p0->sy - p1->sy;
    if (dy < 1) dy = 1;

    for (y = ry_top; y < ry_bot; ++y) {
      unsigned short* row = buf + y * VIEW_W;
      /* Linear interpolation factor t from p1 (top) to p0 (bottom) */
      int num = y - p1->sy;
      int cx_l, cx_r, hw, fpx, mid_x;
      hw = p1->half_w + ((p0->half_w - p1->half_w) * num) / dy;
      if (has_fork) {
        cx_l = p1->sx_l + ((p0->sx_l - p1->sx_l) * num) / dy;
        cx_r = p1->sx_r + ((p0->sx_r - p1->sx_r) * num) / dy;
        fpx = p1->fork_px + ((p0->fork_px - p1->fork_px) * num) / dy;
        mid_x = (cx_l + cx_r) >> 1;
      } else {
        /* Ordinary road: halve scanline integer divisions! */
        mid_x = p1->sx_l + ((p0->sx_l - p1->sx_l) * num) / dy;
        cx_l = mid_x;
        cx_r = mid_x;
        fpx = 0;
      }

      /* Draw single road OR physical dual Y-Fork roads with zero shoulder overdraw! */
      if (fpx > 4) {
        if (sc->biome == BIOME_STARLIGHT) {
          unsigned short vc = 0x0200;
          fill_span_u16(row, 0, VIEW_W, vc);
        } else {
          int mx_c = clamp_i(mid_x, 0, VIEW_W);
          fill_span_u16(row, 0, mx_c, c_grass_l);
          fill_span_u16(row, mx_c, VIEW_W, c_grass_r);
        }
        draw_single_road_deck(row, y, cx_l, hw, stripe, p0->flags, 0, 0, sc->biome, bm, pal, sc->frame);
        draw_single_road_deck(row, y, cx_r, hw, stripe, p0->flags, 0, 0, sc->biome, bm, pal, sc->frame);
      } else {
        int rw = hw >> 3;
        int x_cl, x_cr;
        if (rw < 1) rw = 1;
        x_cl = mid_x - hw - rw;
        x_cr = mid_x + hw + rw;
        if (sc->biome == BIOME_STARLIGHT) {
          unsigned short vc = ((y & 7) == 0) ? 0x0210 : 0x0200;
          if (x_cl > 0) fill_span_u16(row, 0, x_cl, vc);
          if (x_cr < VIEW_W) fill_span_u16(row, x_cr, VIEW_W, vc);
          if ((y & 7) == 3) {
            int sx = ((y * 71 + sc->sky_scroll) & 255) + 32;
            if (sx < x_cl - 4 || sx > x_cr + 4) row[sx] = 0x09C8;
          }
        } else {
          if (x_cl > 0) fill_span_u16(row, 0, x_cl, c_grass_l);
          if (sc->biome == BIOME_EMERALD && x_cr < VIEW_W) {
            /* Warm golden sandy beach strip + white surf foam between road & turquoise ocean! */
            int beach_w = (hw >> 1) + 4;
            int x_sea = x_cr + beach_w;
            int foam_w = (hw > 28) ? 2 : 1;
            unsigned short c_sand = pal[stripe ? 154 : 152];
            fill_span_u16(row, x_cr, x_sea, c_sand);
            fill_span_u16(row, x_sea, x_sea + foam_w, pal[15]);
            if (x_sea + foam_w < VIEW_W) {
              fill_span_u16(row, x_sea + foam_w, VIEW_W, c_grass_r);
              /* Perspective-spaced shimmering sun glint column on the turquoise bay! */
              if (((p0->seg_idx + (y >> 1)) & 3) == 0) {
                int gx = 228 - (((sc->sky_scroll >> 4) & 31) - 16) + (((p0->seg_idx * 7) & 15) - 8);
                int gw = (hw > 32) ? 8 : 4;
                if (gx - gw > x_sea + foam_w && gx + gw < VIEW_W) {
                  fill_span_u16(row, gx - gw, gx + gw, pal[142]);
                }
              }
            }
          } else {
            if (x_cr < VIEW_W) fill_span_u16(row, x_cr, VIEW_W, c_grass_r);
            if (sc->biome == BIOME_VOLCANIC && x_cr < VIEW_W - 12 && ((y + (sc->frame >> 2)) & 3) == 0) {
              int lx = x_cr + 12 + (((y * 17) & 31) * 2);
              if (lx < VIEW_W - 10) fill_span_u16(row, lx, lx + 12, pal[204]);
            }
          }
        }
        draw_single_road_deck(row, y, mid_x, hw, stripe, p0->flags,
                              seg->skid_l, seg->skid_r, sc->biome, bm, pal, sc->frame);
      }
    }
  }

  /* Fill any remaining gap between horizon_y and highest crest with smooth horizon fog! */
  {
    int gy0 = clamp_i(sc->horizon_y, y0, y1);
    int gy1 = clamp_i(max_y, y0, y1);
    if (gy0 < gy1) {
      unsigned short* fpal = biome_shade_row(sc->biome, 9);
      unsigned short gcol_l = fpal[(int)bm->grass_a];
      unsigned short gcol_r = fpal[(int)bm->shoulder_r_a];
      int far_cx = clamp_i((sc->proj[sc->proj_count - 1].sx_l + sc->proj[sc->proj_count - 1].sx_r) >> 1, 0, VIEW_W);
      int gap_h = (max_y > sc->horizon_y) ? (max_y - sc->horizon_y) : 1;
      int y;
      for (y = gy0; y < gy1; ++y) {
        unsigned short* row = buf + y * VIEW_W;
        int fog_t = clamp_i(((max_y - y) * 14) / gap_h, 0, 14);
        if (sc->biome == BIOME_STARLIGHT) {
          unsigned short sc_bg = lerp_bgr12(fpal[64], bm->sky_bot, fog_t >> 1);
          fill_span_u16(row, 0, VIEW_W, sc_bg);
          if ((y & 3) == 1) {
            int sx = ((y * 53 + sc->sky_scroll) & 255) + 32;
            if (sx < VIEW_W) row[sx] = 0x09D7;
          }
        } else if (sc->biome == BIOME_EMERALD) {
          unsigned short cl = lerp_bgr12(gcol_l, bm->sky_bot, fog_t);
          unsigned short cr = lerp_bgr12(gcol_r, bm->sky_bot, fog_t);
          if (far_cx > 0) fill_span_u16(row, 0, far_cx, cl);
          if (far_cx < VIEW_W) fill_span_u16(row, far_cx, VIEW_W, cr);
        } else {
          /* Unified smoothly fogged distant terrain (zero hard mid-screen vertical cliff!) */
          unsigned short cg = lerp_bgr12(gcol_l, bm->sky_bot, fog_t);
          fill_span_u16(row, 0, VIEW_W, cg);
        }
      }
    }
  }
}

/* Draw sleek 3-value architectural tunnel portal arches back-to-front (zero giant black box!). */
static void draw_tunnel_arch(unsigned short* buf, struct ProjSeg* ps,
                             const struct BiomeDesc* bm, int biome, int y0, int y1) {
  int cx = (ps->sx_l + ps->sx_r) >> 1;
  int hw = ps->half_w + (ps->half_w >> 3) + 2;
  int arch_h = hw;
  int wall_t = clamp_i((hw >> 4) + 2, 2, 8);
  int top_y = ps->sy - arch_h;
  int bot_y = ps->sy;
  int clip = ps->clip_y;
  unsigned short* pal_hi = biome_shade_row(biome, ps->shade);
  unsigned short* pal_dk = biome_shade_row(biome, 10);
  unsigned short c_face = pal_dk[clamp_i((int)bm->tunnel_wall + 2, 18, 25)];
  unsigned short c_inner = pal_dk[16];
  unsigned short c_lamp = pal_hi[(int)bm->tunnel_lamp];
  int ry0, ry1, y;

  if (arch_h < 8 || hw > 145 || bot_y <= 0 || bot_y - 3 >= clip) return;
  if (bot_y > clip) bot_y = clip;
  ry0 = clamp_i(top_y - wall_t, y0, y1);
  ry1 = clamp_i(bot_y, y0, y1);
  if (ry0 >= ry1) return;

  for (y = ry0; y < ry1; ++y) {
    unsigned short* row = buf + y * VIEW_W;
    if (y < top_y) {
      int is_inner = (y == top_y - 1);
      fill_span_u16(row, cx - hw - wall_t, cx + hw + wall_t,
                    is_inner ? c_inner : c_face);
      /* Clean centered overhead neon/sodium ceiling light bar */
      if (y >= top_y - 2 && y < top_y) {
        fill_span_u16(row, cx - (hw >> 2), cx + (hw >> 2), c_lamp);
      }
    } else {
      int u = y - top_y;
      int inset = (u < (arch_h >> 3)) ? (((arch_h >> 3) - u) >> 1) : 0;
      int lx0 = cx - hw - wall_t;
      int lx1 = cx - hw + inset;
      int rx0 = cx + hw - inset;
      int rx1 = cx + hw + wall_t;
      /* Sleek dark portal pillar with glowing inner neon accent edge */
      fill_span_u16(row, lx0, lx1, c_face);
      if (lx1 - 1 >= 0 && lx1 - 1 < VIEW_W) row[lx1 - 1] = c_lamp;

      fill_span_u16(row, rx0, rx1, c_face);
      if (rx0 >= 0 && rx0 < VIEW_W) row[rx0] = c_lamp;
    }
  }
}

/* Draw overhead Checkered Start/Finish, Checkpoint, or Y-Fork Highway Gantry. */
static void draw_gantry(unsigned short* buf, struct ProjSeg* ps,
                        int biome, int y0, int y1) {
  int cx = (ps->sx_l + ps->sx_r) >> 1;
  int hw = ps->half_w + (ps->half_w >> 3) + 4;
  int post_h = (hw * 6) >> 2;
  int post_w = (hw >> 4) + 2;
  int beam_h = (hw >> 2) + 4;
  int top_y = ps->sy - post_h;
  int bot_y = ps->sy;
  int is_fork = (ps->flags & SEG_F_FORK_SIGN) != 0;
  unsigned short* pal = biome_shade_row(biome, ps->shade);
  unsigned short c_steel = pal[26];
  unsigned short c_board = is_fork ? pal[38] : pal[104];
  unsigned short c_trim = is_fork ? pal[140] : pal[15];
  int ry0, ry1, y;

  if (post_h < 8 || bot_y > ps->clip_y) bot_y = ps->clip_y;
  ry0 = clamp_i(top_y, y0, y1);
  ry1 = clamp_i(bot_y, y0, y1);
  if (ry0 >= ry1) return;

  for (y = ry0; y < ry1; ++y) {
    unsigned short* row = buf + y * VIEW_W;
    if (y < top_y + beam_h) {
      int is_border = (y == top_y || y == top_y + beam_h - 1);
      if (is_fork && !is_border) {
        /* Split dual-color Y-Fork sign: Left = Cyan/Violet, Right = Gold/Orange! */
        fill_span_u16(row, cx - hw, cx - 2, pal[60]);
        fill_span_u16(row, cx - 2, cx + 2, pal[15]);
        fill_span_u16(row, cx + 2, cx + hw, pal[122]);
      } else {
        fill_span_u16(row, cx - hw - post_w, cx + hw + post_w, is_border ? c_trim : c_board);
        /* Checkered accent stripe across middle of checkpoint gantry */
        if (!is_fork && y == top_y + (beam_h >> 1)) {
          int x;
          for (x = cx - hw; x < cx + hw; x += 6) {
            fill_span_u16(row, x, x + 3, pal[15]);
          }
        }
      }
    } else {
      /* Left & right gantry support towers */
      fill_span_u16(row, cx - hw - post_w, cx - hw, c_steel);
      fill_span_u16(row, cx + hw, cx + hw + post_w, c_steel);
    }
  }
}

/* ---- 4. Scaled Z-Clipped Roadside Sprite Renderer ---- */

static void draw_sprite_band(unsigned short* buf, int spr_id, int screen_x, int base_y,
                             int scale_16, int clip_y, int biome, int shade,
                             int y0, int y1) {
  int off, sw, sh, dst_w, dst_h, x_left, y_top, y_bot;
  int ry0, ry1, y, du, dv, u_start, x0, count;
  unsigned char* pixels;
  unsigned short* pal;

  if (spr_id < 0 || spr_id >= NUM_SPRITES) return;
  off = g_spr_meta[spr_id * 4 + 0];
  sw  = g_spr_meta[spr_id * 4 + 1];
  sh  = g_spr_meta[spr_id * 4 + 2];

  dst_w = (sw * scale_16) >> 16;
  dst_h = (sh * scale_16) >> 16;
  if (dst_w < 2 || dst_h < 2 || dst_w > 280 || dst_h > 220) return;

  x_left = screen_x - (dst_w >> 1);
  y_top = base_y - dst_h;
  y_bot = base_y;
  if (y_bot > clip_y) y_bot = clip_y;
  if (x_left >= VIEW_W || x_left + dst_w <= 0) return;

  ry0 = clamp_i(y_top, y0, y1);
  ry1 = clamp_i(y_bot, y0, y1);
  if (ry0 >= ry1) return;

  du = (sw << 16) / dst_w;
  dv = (sh << 16) / dst_h;

  x0 = x_left;
  u_start = 0;
  count = dst_w;
  if (x0 < 0) {
    u_start = (-x0) * du;
    count += x0;
    x0 = 0;
  }
  if (x0 + count > VIEW_W) {
    count = VIEW_W - x0;
  }
  if (count <= 0) return;

  pixels = &g_spr_pixels[off];
  pal = biome_shade_row(biome, shade);

  for (y = ry0; y < ry1; ++y) {
    int v = ((y - y_top) * dv) >> 16;
    if (v >= sh) v = sh - 1;
    draw_sprite_row_asm(buf + y * VIEW_W, pixels + v * sw, pal, x0, count, u_start, du);
  }
}

/* ---- 5. TRUE 3D SHADED POLYGONAL SUPERCAR RASTERIZER ---- */

/* Fast band-clipped flat/dithered-hologram triangle rasterizer (16.16 edge stepping). */
static void draw_tri_band(unsigned short* buf, int x0, int y0, int x1, int y1,
                          int x2, int y2, unsigned short col,
                          int band_y0, int band_y1, int clip_y, int hologram) {
  int t, total_h, y, ry0, ry1, dx_long;
  int max_y = band_y1 < clip_y ? band_y1 : clip_y;

  /* Sort vertices by Y ascending: y0 <= y1 <= y2 */
  if (y0 > y1) { t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
  if (y1 > y2) { t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
  if (y0 > y1) { t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }

  total_h = y2 - y0;
  if (total_h <= 0 || y2 <= band_y0 || y0 >= max_y) return;
  dx_long = ((x2 - x0) << 16) / total_h;

  /* Upper half: y0 .. y1 */
  if (y1 > y0) {
    ry0 = (y0 < band_y0) ? band_y0 : y0;
    ry1 = (y1 > max_y) ? max_y : y1;
    if (ry0 < ry1) {
      int dx_short = ((x1 - x0) << 16) / (y1 - y0);
      int xl = (x0 << 16) + (ry0 - y0) * dx_long;
      int xs = (x0 << 16) + (ry0 - y0) * dx_short;
      unsigned short* row = buf + ry0 * VIEW_W;
      for (y = ry0; y < ry1; ++y) {
        if (!hologram || ((y & 1) == 0)) {
          int a = xl >> 16;
          int b = xs >> 16;
          if (a > b) { t = a; a = b; b = t; }
          fill_span_u16(row, a, b + 1, col);
        }
        xl += dx_long;
        xs += dx_short;
        row += VIEW_W;
      }
    }
  }

  /* Lower half: y1 .. y2 */
  if (y2 > y1) {
    ry0 = (y1 < band_y0) ? band_y0 : y1;
    ry1 = (y2 > max_y) ? max_y : y2;
    if (ry0 < ry1) {
      int dx_short = ((x2 - x1) << 16) / (y2 - y1);
      int xl = (x0 << 16) + (ry0 - y0) * dx_long;
      int xs = (x1 << 16) + (ry0 - y1) * dx_short;
      unsigned short* row = buf + ry0 * VIEW_W;
      for (y = ry0; y < ry1; ++y) {
        if (!hologram || ((y & 1) == 0)) {
          int a = xl >> 16;
          int b = xs >> 16;
          if (a > b) { t = a; a = b; b = t; }
          fill_span_u16(row, a, b + 1, col);
        }
        xl += dx_long;
        xs += dx_short;
        row += VIEW_W;
      }
    }
  }
}

struct SortTri {
  short z;
  short idx;
  unsigned short col;
};

/*
 * Transform, light (directional sun + metallic specular highlight + brake/boost
 * emissive), backface-cull, painter-sort, and rasterize a true 3D polygonal
 * supercar clipped cleanly to [y0, y1).
 */
static void draw_3d_car_band(unsigned short* buf, int model_id,
                             const unsigned char* mat_pal,
                             int screen_cx, int ground_y, int scale_px,
                             int yaw, int pitch, int roll,
                             int biome, int base_shade, int braking,
                             int boost_tier, int hologram, int clip_y,
                             int y0, int y1, int frame) {
  int v_off = g_car_mesh_meta[model_id * 4 + 0];
  int v_cnt = g_car_mesh_meta[model_id * 4 + 1];
  int t_off = g_car_mesh_meta[model_id * 4 + 2];
  int t_cnt = g_car_mesh_meta[model_id * 4 + 3];
  const struct BiomeDesc* bm = &g_biomes[biome];
  /* Static per-process scratch buffers (workers are fork()d processes) keep stack < 200B */
  static int sx_v[224], sy_v[224], sz_v[224];
  static int order[224];
  static unsigned short tri_col[224];
  int vis_cnt = 0;
  int i, j;

  int y_clip = (y1 < clip_y) ? y1 : clip_y;
  /* Quick vertical reject against band [y0, y_clip) */
  if (scale_px < 4 || y_clip <= y0) return;
  if (screen_cx + (scale_px << 1) < 0 || screen_cx - (scale_px << 1) >= VIEW_W) return;
  if (ground_y - ((scale_px * 3) >> 1) - 6 >= y_clip || ground_y + (scale_px >> 1) + 4 <= y0) return;

  /* Crisp fast LOD for distant rivals (scale_px < 13): smooth size match with 3D mesh! */
  if (scale_px < 13 && !hologram) {
    unsigned short* pal = biome_shade_row(biome, base_shade);
    unsigned short body_c = pal[(int)mat_pal[MAT_BODY]];
    unsigned short cab_c = pal[(int)mat_pal[MAT_CANOPY]];
    unsigned short wheel_c = pal[(int)mat_pal[MAT_WHEEL]];
    int hw = (scale_px * 4) / 5;
    int ch = (scale_px * 3) >> 2;
    int ty0 = clamp_i(ground_y - ch, y0, y_clip);
    int ty1 = clamp_i(ground_y, y0, y_clip);
    int y;
    if (hw < 2) hw = 2;
    for (y = ty0; y < ty1; ++y) {
      int dy = ground_y - y;
      unsigned short* row = buf + y * VIEW_W;
      if (dy <= 2) {
        fill_span_u16(row, screen_cx - hw, screen_cx + hw, wheel_c);
      } else if (dy <= (ch >> 1) + 1) {
        fill_span_u16(row, screen_cx - hw, screen_cx + hw, body_c);
        if (hw >= 5 && dy == (ch >> 1)) {
          fill_span_u16(row, screen_cx - hw + 1, screen_cx - hw + 3, 0x012D);
          fill_span_u16(row, screen_cx + hw - 3, screen_cx + hw - 1, 0x012D);
        }
      } else {
        int cw = (hw * 5) >> 3;
        fill_span_u16(row, screen_cx - cw, screen_cx + cw, cab_c);
      }
    }
    return;
  }

  /* Build 3x3 rotation matrix R = Rx(cam_pitch) * Ry(car_yaw) * Rz(car_roll) in 16.16.
   * Yawing the car first and pitching camera downward second guarantees the camera ALWAYS
   * looks down from above the car at every 360-degree angle (chase, drift & garage)! */
  {
    int cy = fast_cos(yaw),   sy = fast_sin(yaw);
    int cp = fast_cos(pitch), sp = fast_sin(pitch);
    int cr = fast_cos(roll),  sr = fast_sin(roll);

    int m00 = fixmul(cy, cr);
    int m01 = -fixmul(cy, sr);
    int m02 = sy;

    int m10 = fixmul(cp, sr) + fixmul(fixmul(sp, sy), cr);
    int m11 = fixmul(cp, cr) - fixmul(fixmul(sp, sy), sr);
    int m12 = -fixmul(sp, cy);

    int m20 = fixmul(sp, sr) - fixmul(fixmul(cp, sy), cr);
    int m21 = fixmul(sp, cr) + fixmul(fixmul(cp, sy), sr);
    int m22 = fixmul(cp, cy);

    /* Telephoto camera distance (6400 with persp_k = scale_px * 4) preserves exact center scale
     * while eliminating wide-angle rear-wing/fender distortion at 3/4 drift & garage yaw angles! */
    int cam_dist = 6400;
    int persp_k = scale_px * 4;

    /* Pre-shift rotation matrix to 12-bit fixed point for inline single-cycle mul! */
    {
      int r00 = m00 >> 4, r01 = m01 >> 4, r02 = m02 >> 4;
      int r10 = m10 >> 4, r11 = m11 >> 4, r12 = m12 >> 4;
      int r20 = m20 >> 4, r21 = m21 >> 4, r22 = m22 >> 4;
      int pk12 = persp_k << 12;
      const short* vp = &g_car_verts[v_off * 4];
      int min_sx = VIEW_W, max_sx = -1, max_sy = -100;

      for (i = 0; i < v_cnt; ++i) {
        int vx = vp[0];
        int vy = vp[1] - 260;
        int vz = vp[2];
        int rx = (r00 * vx + r01 * vy + r02 * vz) >> 12;
        int ry = ((r10 * vx + r11 * vy + r12 * vz) >> 12) + 260;
        int rz = (r20 * vx + r21 * vy + r22 * vz) >> 12;
        int z_cam = cam_dist + rz;
        int inv_z, px, py;
        vp += 4;
        if (z_cam < 600) z_cam = 600;
        inv_z = pk12 / z_cam;
        px = screen_cx + ((rx * inv_z) >> 12);
        py = ground_y - ((ry * inv_z) >> 12);
        sx_v[i] = px;
        sy_v[i] = py;
        sz_v[i] = z_cam;
        if (px < min_sx) min_sx = px;
        if (px > max_sx) max_sx = px;
        if (py > max_sy) max_sy = py;
      }

      /* True alpha-blended elliptical ground contact shadow strictly beneath the tires! */
      if (!hologram && max_sx > min_sx) {
        int min_tx = VIEW_W, max_tx = -1;
        for (i = 0; i < v_cnt; ++i) {
          if (sy_v[i] >= max_sy - 7) {
            if (sx_v[i] < min_tx) min_tx = sx_v[i];
            if (sx_v[i] > max_tx) max_tx = sx_v[i];
          }
        }
        if (max_tx <= min_tx) { min_tx = min_sx; max_tx = max_sx; }
        {
          int sh_cx = (min_tx + max_tx) >> 1;
          int sh_rx = ((max_tx - min_tx) >> 1) + 2;
          int sh_ry = clamp_i(scale_px / 12, 2, 4);
          int sh_cy = max_sy - 2;
          int ry0 = clamp_i(sh_cy - sh_ry, y0, y_clip);
          int ry1 = clamp_i(sh_cy + sh_ry + 1, y0, y_clip);
          int y;
          for (y = ry0; y < ry1; ++y) {
            int dy = y - sh_cy;
            int w = (sh_rx * (sh_ry * sh_ry + sh_ry - dy * dy)) / (sh_ry * sh_ry + sh_ry);
            if (w > 1) {
              int x0 = clamp_i(sh_cx - w, 0, VIEW_W);
              int x1 = clamp_i(sh_cx + w, 0, VIEW_W);
              unsigned short* row = buf + y * VIEW_W;
              int sx;
              for (sx = x0; sx < x1; ++sx) {
                /* Fast inline ~56% road darkening (blends naturally on asphalt, sand, snow & turntable!) */
                unsigned short c0 = row[sx];
                row[sx] = (unsigned short)((((((c0 >> 8) & 15) * 7) >> 4) << 8) |
                                           (((((c0 >> 4) & 15) * 7) >> 4) << 4) |
                                           (((c0 & 15) * 7) >> 4));
              }
            }
          }
        }
      }
    }

    /* Rotate directional sun vector into car-local space by R^T */
    {
      int slx = bm->sun_lx, sly = bm->sun_ly, slz = bm->sun_lz;
      int lx = (fixmul(m00, slx) + fixmul(m10, sly) + fixmul(m20, slz));
      int ly = (fixmul(m01, slx) + fixmul(m11, sly) + fixmul(m21, slz));
      int lz = (fixmul(m02, slx) + fixmul(m12, sly) + fixmul(m22, slz));
      /* Normalized halfway vector (len=256) in car-local space for crisp moving specular glints! */
      int vx_l = -fixmul(m20, 256);
      int vy_l = -fixmul(m21, 256);
      int vz_l = -fixmul(m22, 256);
      int hx = lx + vx_l;
      int hy = ly + vy_l;
      int hz = lz + vz_l;
      {
        int h2 = hx * hx + hy * hy + hz * hz;
        int hlen = 1;
        while ((hlen + 16) * (hlen + 16) <= h2) hlen += 16;
        while ((hlen + 1) * (hlen + 1) <= h2) ++hlen;
        hx = (hx * 256) / hlen;
        hy = (hy * 256) / hlen;
        hz = (hz * 256) / hlen;
      }

      unsigned short* biome_shades = biome_shade_row(biome, 0);
      int sh_lv = clamp_i(base_shade, 0, 15);

      /* Backface cull & shade every triangle */
      for (i = 0; i < t_cnt; ++i) {
        int base = (t_off + i) * 8;
        int i0 = g_car_tris[base + 0];
        int i1 = g_car_tris[base + 1];
        int i2 = g_car_tris[base + 2];
        int ax = sx_v[i0], ay = sy_v[i0];
        int bx = sx_v[i1], by = sy_v[i1];
        int cx = sx_v[i2], cy = sy_v[i2];
        /* Outward 3D normal (vb-va)x(vc-va) projects to screen (+X right, +Y down) with cross > 0! */
        int cross = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
        int max_y, min_y;
        if (cross <= 0) continue;
        /* Early band reject before lighting, sorting, and rasterizing! */
        max_y = ay; if (by > max_y) max_y = by; if (cy > max_y) max_y = cy;
        if (max_y < y0) continue;
        min_y = ay; if (by < min_y) min_y = by; if (cy < min_y) min_y = cy;
        if (min_y >= y_clip) continue;

        {
          int nx = g_car_tris[base + 3];
          int ny = g_car_tris[base + 4];
          int nz = g_car_tris[base + 5];
          int mat = g_car_tris[base + 6];
          int sum_z = sz_v[i0] + sz_v[i1] + sz_v[i2];
          unsigned short col;

          /* Exact per-triangle painter sort bias from mesh slot +7 (zero Z-fighting!) */
          sum_z += (int)g_car_tris[base + 7];
          if (sum_z < 64) sum_z = 64;

          if (hologram) {
            /* Shimmering translucent Dioptase cyan-emerald hologram! */
            col = (mat == MAT_STRIPE || mat == MAT_CANOPY) ? 0x0FFF : ((mat == MAT_TAILLIGHT) ? 0x0F6F : 0x0DF5);
          } else if (mat == 6) {
            /* MAT_TAILLIGHT: hot glowing crimson when braking, crisp ruby LEDs when cruising */
            col = braking ? 0x036F : 0x012D;
          } else if (mat == 8) {
            /* MAT_EXHAUST: glow bright cyan/gold/magenta when boosting, hot titanium otherwise */
            if (boost_tier >= 3) col = 0x0F6F;
            else if (boost_tier == 2) col = 0x03EF;
            else if (boost_tier == 1) col = 0x0FE4;
            else col = 0x0667;
          } else if (mat == 7) {
            /* MAT_HEADLIGHT: sleek brushed silver alloy rim on sides, bright warm xenon on front! */
            col = (abs_i(nx) > 150) ? 0x099A : 0x0BFF;
          } else if (mat == 5) {
            /* MAT_WHEEL: dark charcoal rubber with crisp sidewall separation from dark asphalt */
            int ndl = (nx * lx + ny * ly + nz * lz) >> 8;
            int off = clamp_i(3 + (ndl >> 6), 2, 6);
            col = biome_shades[(sh_lv << 8) + 16 + off];
          } else if (mat == 9) {
            /* MAT_DIFFUSER / taillight bezel: deep obsidian carbon fiber */
            int ndl = (nx * lx + ny * ly + nz * lz) >> 8;
            int off = clamp_i(1 + (ndl >> 7), 0, 3);
            col = biome_shades[(sh_lv << 8) + 16 + off];
          } else {
            /* Distinct 3-tone arcade cel-shading: bright top deck, crisp sides, deep rear fascia */
            int ndl = (nx * lx + ny * ly + nz * lz) >> 8;
            int ndh = (nx * hx + ny * hy + nz * hz) >> 8;
            int p_idx = mat_pal[mat];
            int ramp_base = p_idx & 0xF0;
            int ramp_off = p_idx & 0x0F;
            int lit_off = ramp_off + (ndl >> 5) - 1;

            if (mat == 3) {
              /* MAT_CANOPY: glossy deep dark windshield with crisp diagonal reflection sheen */
              lit_off = ramp_off + (ndl >> 6) - 2;
              if (ndh > 175) lit_off += 5;
              if (lit_off < 1) lit_off = 1; else if (lit_off > 14) lit_off = 14;
            } else {
              /* Clean 3D form separation: bright sunlit top (+2), rich shaded rear (-1), metallic glint (+2) */
              if (ny > 170) lit_off += 2;
              else if (nz < -170) lit_off -= 1;
              if (ndh > 180) lit_off += 2;
              if (base_shade >= 13) lit_off += 2;
              if (lit_off < 4) lit_off = 4; else if (lit_off > 14) lit_off = 14;
            }
            col = biome_shades[(sh_lv << 8) + ramp_base + lit_off];
          }

          order[vis_cnt] = (sum_z << 8) | i;
          tri_col[i] = col;
          vis_cnt++;
        }
      }
    }
  }

  /* Fast 32-bit insertion sort far-to-near (descending sum_z in upper bits) */
  for (i = 1; i < vis_cnt; ++i) {
    int key = order[i];
    j = i - 1;
    while (j >= 0 && order[j] < key) {
      order[j + 1] = order[j];
      --j;
    }
    order[j + 1] = key;
  }

  /* Rasterize sorted 3D car triangles clipped to this core's band [y0, y1) */
  for (i = 0; i < vis_cnt; ++i) {
    int tidx = order[i] & 255;
    int base = (t_off + tidx) * 8;
    int i0 = g_car_tris[base + 0];
    int i1 = g_car_tris[base + 1];
    int i2 = g_car_tris[base + 2];
    draw_tri_band(buf, sx_v[i0], sy_v[i0], sx_v[i1], sy_v[i1], sx_v[i2], sy_v[i2],
                  tri_col[tidx], y0, y1, clip_y, hologram);
  }

  /* Sleek glowing oval twin Afterburner Exhaust Jets anchored tightly at exhaust tips! */
  if (boost_tier > 0 && !hologram && scale_px >= 20 && abs_i(yaw) < 180) {
    int rx = 3 + boost_tier + ((frame & 1) ? 1 : 0);
    int ry = 2 + (boost_tier >> 1);
    int fy = ground_y + 2;
    int dx_ex = (scale_px * 9) >> 5;
    unsigned short f_outer = (boost_tier >= 3) ? 0x0F4F : (boost_tier == 2 ? 0x03DF : 0x0FE5);
    unsigned short f_inner = 0x0FFF;
    int sgn, dy;
    for (sgn = -1; sgn <= 1; sgn += 2) {
      int ex = screen_cx + sgn * dx_ex - (yaw >> 3);
      for (dy = -ry; dy <= ry; ++dy) {
        int yy = fy + dy;
        if (yy >= y0 && yy < y_clip) {
          int w = rx - abs_i(dy);
          if (w > 0) {
            int x0 = clamp_i(ex - w, 0, VIEW_W);
            int x1 = clamp_i(ex + w + 1, 0, VIEW_W);
            unsigned short* row = buf + yy * VIEW_W;
            int xx;
            for (xx = x0; xx < x1; ++xx) {
              row[xx] = lerp_bgr12(row[xx], f_outer, 11);
            }
            if (abs_i(dy) <= 1 && w > 1) {
              fill_span_u16(row, ex - (w >> 1), ex + (w >> 1) + 1, f_inner);
            }
          }
        }
      }
    }
  }
}

/* ---- 6. 3D Particles (Sparks, Smoke, Weather, Fireworks) ---- */

static void draw_particles_band(struct RenderScene* sc, unsigned short* buf, int y0, int y1) {
  unsigned short* pal = biome_shade_row(sc->biome, 0);
  int i;
  for (i = 0; i < MAX_PARTICLES; ++i) {
    struct Particle* p = &sc->particles[i];
    int px, py, sz;
    unsigned short col;
    if (!p->active) continue;
    px = p->x;
    py = p->y;
    if (py < y0 - 4 || py > y1 + 4 || px < 0 || px >= VIEW_W) continue;
    col = pal[(int)p->col];
    sz = (p->kind == PART_SMOKE) ? (2 + (p->life >> 3)) : (p->kind == PART_FIREWK ? 2 : 1);
    if (p->kind == PART_WEATHER) {
      int len = (sc->biome == BIOME_NEON) ? 4 : 1;
      int k;
      for (k = 0; k < len; ++k) {
        int yy = py + k;
        if (yy >= y0 && yy < y1 && px >= 0 && px < VIEW_W) {
          buf[yy * VIEW_W + px] = col;
        }
      }
    } else if (p->kind == PART_SMOKE) {
      /* True alpha-blended translucent tire smoke puff fading smoothly over lifetime! */
      int rad = clamp_i(2 + ((14 - p->life) >> 2), 2, 4);
      int alpha = clamp_i((p->life * 9) / 14, 2, 9);
      int dy, dx;
      for (dy = -rad; dy <= rad; ++dy) {
        int yy = py + dy;
        if (yy >= y0 && yy < y1) {
          unsigned short* row = buf + yy * VIEW_W;
          int hw = rad - ((abs_i(dy) * 3) >> 2);
          for (dx = -hw; dx <= hw; ++dx) {
            int xx = px + dx;
            if (xx >= 0 && xx < VIEW_W) {
              int edge_a = (abs_i(dx) == hw || abs_i(dy) == rad) ? (alpha >> 1) : alpha;
              row[xx] = lerp_bgr12(row[xx], 0x0BBB, edge_a);
            }
          }
        }
      }
    } else if (p->kind == PART_SPARK) {
      /* Crisp velocity-aligned glowing spark streak (yellow-white -> orange -> crimson) */
      unsigned short sc_sp = (p->life > 7) ? 0x0FFF : col;
      int x2 = clamp_i(px - (p->vx >> 1), 0, VIEW_W - 1);
      int y2 = py - (p->vy >> 1);
      if (py >= y0 && py < y1) buf[py * VIEW_W + px] = sc_sp;
      if (y2 >= y0 && y2 < y1) buf[y2 * VIEW_W + x2] = col;
    } else {
      int dy;
      for (dy = -sz; dy <= sz; ++dy) {
        int yy = py + dy;
        if (yy >= y0 && yy < y1) {
          fill_span_u16(buf + yy * VIEW_W, px - sz, px + sz + 1, col);
        }
      }
    }
  }
}

/* ---- 7. Main Per-Band Render Entry Point (Parallelized Across 3 Cores!) ---- */

void render_band(struct RenderScene* sc, unsigned short* buf, int y0, int y1) {
  const struct BiomeDesc* bm = &g_biomes[sc->biome];
  int total_z = g_seg_count * SEG_LEN;
  int i, r;

  /* 1. Skybox, sun/planet, aurora & parallax mountains/cityscape */
  draw_sky_and_horizon(sc, buf, y0, y1);

  /* 2. Perspective curved/hilly/forked road, terrain, ocean/lava, curbs & boost pads */
  draw_road_band(sc, buf, y0, y1);

  /* Precompute per-segment rival bitmask & ghost segment index ONCE! */
  {
    unsigned char seg_rmask[DRAW_DIST];
    int ghost_seg = -1;
    for (i = 0; i < sc->proj_count; ++i) seg_rmask[i] = 0;
    for (r = 0; r < MAX_RIVALS; ++r) {
      struct RivalCar* rv = &sc->rivals[r];
      if (rv->active) {
        int rz = rv->z % total_z;
        int rseg, rel;
        if (rz < 0) rz += total_z;
        rseg = rz / SEG_LEN;
        rel = rseg - sc->base_seg;
        if (rel < 0) rel += g_seg_count;
        if (rel >= 0 && rel < sc->proj_count) {
          seg_rmask[rel] |= (unsigned char)(1 << r);
        }
      }
    }
    if (sc->ghost_active) {
      int gz = sc->ghost_z % total_z;
      if (gz < 0) gz += total_z;
      ghost_seg = gz / SEG_LEN;
    }

    /* 3. Back-to-front objects: tunnels, gantries, roadside props, rival & ghost 3D cars */
    for (i = sc->proj_count - 2; i >= 0; --i) {
      struct ProjSeg* ps = &sc->proj[i];
      int sidx = ps->seg_idx;
      struct Segment* seg = &g_segs[sidx];
      int cx = (ps->sx_l + ps->sx_r) >> 1;
      unsigned char rmask = seg_rmask[i];

      if ((ps->flags & SEG_F_TUNNEL) && ((sidx & 7) == 0)) {
        draw_tunnel_arch(buf, ps, bm, sc->biome, y0, y1);
      }
      if (ps->flags & (SEG_F_CHECKPOINT | SEG_F_FORK_SIGN)) {
        draw_gantry(buf, ps, sc->biome, y0, y1);
      }
      if (seg->prop_l.spr_id != 255 && ps->sy - 3 < ps->clip_y) {
        int px = ps->sx_l + fixmul(seg->prop_l.offset_x, ps->scale);
        int sp_scale = (ps->scale * seg->prop_l.scale) >> 2;
        draw_sprite_band(buf, seg->prop_l.spr_id, px, ps->sy, sp_scale, ps->clip_y,
                         sc->biome, ps->shade, y0, y1);
      }
      if (seg->prop_r.spr_id != 255 && ps->sy - 3 < ps->clip_y) {
        int px = ps->sx_r + fixmul(seg->prop_r.offset_x, ps->scale);
        int sp_scale = (ps->scale * seg->prop_r.scale) >> 2;
        draw_sprite_band(buf, seg->prop_r.spr_id, px, ps->sy, sp_scale, ps->clip_y,
                         sc->biome, ps->shade, y0, y1);
      }
      if (rmask && ps->sy - 2 < ps->clip_y) {
        for (r = 0; r < MAX_RIVALS; ++r) {
          if (rmask & (1 << r)) {
            struct RivalCar* rv = &sc->rivals[r];
            int rx = cx + fixmul(rv->x, ps->scale);
            int r_scale = (ps->half_w * 3) >> 3;
            if (r_scale > 44) r_scale = 44;
            draw_3d_car_band(buf, rv->model_id, g_rival_mats[rv->color_set % 7],
                             rx, ps->sy, r_scale,
                             rv->yaw, -36, rv->roll,
                             sc->biome, ps->shade, 0, 0, 0, ps->clip_y, y0, y1, sc->frame);
          }
        }
      }
      if (ghost_seg == sidx) {
        int gx = cx + fixmul(sc->ghost_x, ps->scale);
        int g_scale = (ps->half_w * 3) >> 3;
        if (g_scale > 44) g_scale = 44;
        draw_3d_car_band(buf, g_car_specs[sc->player.car_class].model_id,
                         g_car_specs[sc->player.car_class].mat_pal,
                         gx, ps->sy, g_scale,
                         sc->ghost_yaw, -36, 0,
                         sc->biome, 0, 0, 0, 1, ps->clip_y, y0, y1, sc->frame);
      }
    }
  }

  /* 4. Hero Player 3D Supercar (in Chase & Wide camera modes) */
  if (sc->cam_mode != CAM_BUMPER) {
    const struct CarSpec* spec = &g_car_specs[sc->player.car_class];
    int bounce = (sc->player.speed > 2000 && ((sc->frame >> 1) & 1)) ? 1 : 0;
    int off_jolt = sc->player.offroad ? ((sc->frame & 1) ? 2 : -1) : 0;
    int car_x = (VIEW_W >> 1) - (sc->player.drift_dir * 4);
    int car_y = (sc->cam_mode == CAM_WIDE ? 188 : 194) + bounce + off_jolt - (sc->player.y >> 5);
    int car_scale = (sc->cam_mode == CAM_WIDE) ? 44 : 50;
    int car_shade = sc->player.in_tunnel ? (g_segs[sc->base_seg].light ? 13 : 10) : 0;

    draw_3d_car_band(buf, spec->model_id, spec->mat_pal,
                     car_x, car_y, car_scale,
                     sc->player.yaw, clamp_i(-42 + sc->player.pitch, -64, -24), sc->player.roll,
                     sc->biome, car_shade, sc->player.braking || (sc->player.drift_dir != 0),
                     sc->player.boost_timer > 0 ? sc->player.boost_tier : 0,
                     0, VIEW_H, y0, y1, sc->frame);
  }

  /* 5. 3D Particles (dithered smoke, spark streaks, weather, fireworks) */
  draw_particles_band(sc, buf, y0, y1);

  /* 6. Soft Translucent Edge Wind Streaks strictly during active Boost & below horizon */
  if (sc->player.boost_timer > 0 && sc->speed_lines > 0) {
    int n_lines = 4;
    int min_ly = sc->horizon_y + 12;
    int span_ly = VIEW_H - min_ly - 18;
    if (span_ly > 16) {
      for (i = 0; i < n_lines; ++i) {
        int ly = min_ly + ((i * 31 + sc->frame * 11) % span_ly);
        if (ly >= y0 && ly < y1) {
          int len = 10 + ((i * 5 + sc->frame * 3) & 11);
          unsigned short* row = buf + ly * VIEW_W;
          int sx0 = (i & 1) ? 0 : (VIEW_W - len);
          int sx1 = (i & 1) ? len : VIEW_W;
          int sx;
          for (sx = sx0; sx < sx1; ++sx) {
            row[sx] = lerp_bgr12(row[sx], 0x0FFF, 5);
          }
        }
      }
    }
  }
}

/* ---- 8. Live Rearview Mirror & Overdrive Speed Lines (post-pass on main core) ---- */

void render_overlays(struct RenderScene* sc, unsigned short* buf) {
  const struct BiomeDesc* bm = &g_biomes[sc->biome];
  int total_z = g_seg_count * SEG_LEN;
  int i, y;

  /* Sleek Connected Full-Scale 2D Course Minimap (top-right corner, y=28..60) */
  if ((sc->state == STATE_RACE || sc->state == STATE_COUNTDOWN) && g_seg_count > 0) {
    int cx = 297, cy = 44, rad = 16;
    int p_idx;
    fill_span_u16(buf + (cy - rad) * VIEW_W, cx - rad, cx + rad + 1, 0x0DD4);
    fill_span_u16(buf + (cy + rad) * VIEW_W, cx - rad, cx + rad + 1, 0x0DD4);
    for (y = cy - rad + 1; y < cy + rad; ++y) {
      unsigned short* row = buf + y * VIEW_W;
      row[cx - rad] = 0x0DD4;
      fill_span_u16(row, cx - rad + 1, cx + rad, 0x0210);
      row[cx + rad] = 0x0DD4;
    }
    for (i = 0; i < MINIMAP_PTS; ++i) {
      int j = (i + 1) % MINIMAP_PTS;
      int x0m = cx + (int)g_minimap[i].x;
      int y0m = cy + (int)g_minimap[i].y;
      int x1m = cx + (int)g_minimap[j].x;
      int y1m = cy + (int)g_minimap[j].y;
      unsigned short mc = (i == 0) ? 0x0FFF : 0x08D9;
      int s;
      for (s = 0; s < 3; ++s) {
        int mx = x0m + ((x1m - x0m) * s) / 3;
        int my = y0m + ((y1m - y0m) * s) / 3;
        if (mx > cx - rad && mx < cx + rad - 1 && my > cy - rad && my < cy + rad) {
          buf[my * VIEW_W + mx] = mc;
          buf[my * VIEW_W + mx + 1] = mc;
        }
      }
    }
    for (i = 0; i < MAX_RIVALS; ++i) {
      struct RivalCar* rv = &sc->rivals[i];
      int rz, ri, mx, my;
      if (!rv->active) continue;
      rz = rv->z % total_z;
      if (rz < 0) rz += total_z;
      ri = (rz * MINIMAP_PTS) / total_z;
      if (ri < 0) ri = 0;
      if (ri >= MINIMAP_PTS) ri = MINIMAP_PTS - 1;
      mx = cx + (int)g_minimap[ri].x;
      my = cy + (int)g_minimap[ri].y;
      if (mx > cx - rad && mx < cx + rad - 1 && my > cy - rad && my < cy + rad - 1) {
        buf[my * VIEW_W + mx] = 0x038F;
        buf[my * VIEW_W + mx + 1] = 0x038F;
      }
    }
    {
      int pz = sc->player.z % total_z;
      unsigned short pc = ((sc->frame >> 2) & 1) ? 0x0FFF : 0x03EF;
      int mx, my;
      if (pz < 0) pz += total_z;
      p_idx = (pz * MINIMAP_PTS) / total_z;
      if (p_idx < 0) p_idx = 0;
      if (p_idx >= MINIMAP_PTS) p_idx = MINIMAP_PTS - 1;
      mx = cx + (int)g_minimap[p_idx].x;
      my = cy + (int)g_minimap[p_idx].y;
      if (mx > cx - rad + 1 && mx < cx + rad - 1 && my > cy - rad + 1 && my < cy + rad - 1) {
        fill_span_u16(buf + (my - 1) * VIEW_W, mx - 1, mx + 2, pc);
        fill_span_u16(buf + my * VIEW_W, mx - 1, mx + 2, pc);
        fill_span_u16(buf + (my + 1) * VIEW_W, mx - 1, mx + 2, pc);
      }
    }
  }

  /* Glowing Arcade Starting Signal Gantry + 4x Shaded 3-2-1-GO! Numerals (y=36..94, inside band 0!) */
  if ((sc->state == STATE_COUNTDOWN && sc->countdown > 0) ||
      (sc->state == STATE_RACE && sc->go_timer > 0)) {
    static const unsigned char g_glyphs[6][7] = {
      /* 0: '3' */ { 0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E },
      /* 1: '2' */ { 0x1E, 0x01, 0x01, 0x0E, 0x10, 0x10, 0x1F },
      /* 2: '1' */ { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E },
      /* 3: 'G' */ { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E },
      /* 4: 'O' */ { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
      /* 5: '!' */ { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 }
    };
    int is_go = (sc->state == STATE_RACE);
    int stage = is_go ? 0 : clamp_i((sc->countdown + 59) / 60, 1, 3);
    int lit_n = is_go ? 3 : (4 - stage);
    unsigned short l_col = is_go ? 0x03F4 : (stage == 3 ? 0x022F : (stage == 2 ? 0x029F : 0x03EF));
    unsigned short g_top = is_go ? 0x09FF : (stage == 3 ? 0x068F : (stage == 2 ? 0x06DF : 0x08FF));
    unsigned short g_bot = is_go ? 0x02C3 : (stage == 3 ? 0x012D : (stage == 2 ? 0x016E : 0x02BF));
    int lx;

    /* Sleek 3-Lamp Starting Signal Housing (x=122..198, y=36..52) */
    fill_span_u16(buf + 36 * VIEW_W, 122, 198, 0x0889);
    fill_span_u16(buf + 52 * VIEW_W, 122, 198, 0x0556);
    for (y = 37; y < 52; ++y) {
      unsigned short* row = buf + y * VIEW_W;
      row[122] = 0x0889;
      fill_span_u16(row, 123, 197, 0x0111);
      row[197] = 0x0556;
    }
    for (lx = 0; lx < 3; ++lx) {
      int cx_l = 138 + lx * 22;
      int cy_l = 44;
      int on = (lx < lit_n);
      unsigned short lc = on ? l_col : 0x0223;
      int dy;
      for (dy = -5; dy <= 5; ++dy) {
        int hw = (abs_i(dy) == 5) ? 2 : ((abs_i(dy) == 4) ? 4 : 5);
        fill_span_u16(buf + (cy_l + dy) * VIEW_W, cx_l - hw, cx_l + hw + 1, lc);
        if (on && dy >= -2 && dy <= 0) {
          fill_span_u16(buf + (cy_l + dy) * VIEW_W, cx_l - 2, cx_l + 2, 0x0FFF);
        }
      }
    }

    /* Bold 4x-Scaled Shaded Arcade Numeral ('3', '2', '1', or 'GO!') at y=58..86 */
    {
      int g_list[3];
      int g_cnt = is_go ? 3 : 1;
      int start_x = is_go ? 124 : 150;
      int gi;
      if (is_go) { g_list[0] = 3; g_list[1] = 4; g_list[2] = 5; }
      else { g_list[0] = 3 - stage; }
      for (gi = 0; gi < g_cnt; ++gi) {
        const unsigned char* bits = g_glyphs[g_list[gi]];
        int gx0 = start_x + gi * 24;
        int gy0 = 58;
        int r_i, c_i;
        for (r_i = 0; r_i < 7; ++r_i) {
          unsigned short rcol = lerp_bgr12(g_top, g_bot, (r_i * 15) / 6);
          for (c_i = 0; c_i < 5; ++c_i) {
            if (bits[r_i] & (16 >> c_i)) {
              int px0 = gx0 + c_i * 4;
              int py0 = gy0 + r_i * 4;
              int sy;
              /* Drop shadow (+2, +2) */
              for (sy = py0 + 2; sy < py0 + 6; ++sy) {
                fill_span_u16(buf + sy * VIEW_W, px0 + 2, px0 + 6, 0x0101);
              }
              /* Main shaded pixel block + crisp top bevel highlight */
              for (sy = py0; sy < py0 + 4; ++sy) {
                unsigned short pc = (sy == py0 && r_i < 3) ? 0x0FFF : rcol;
                fill_span_u16(buf + sy * VIEW_W, px0, px0 + 4, pc);
              }
            }
          }
        }
      }
    }
  }

  /* Live Rearview Mirror at top-center showing road & approaching rivals behind you! */
  if (sc->mirror_on && g_seg_count > 0) {
    int mx0 = MIRROR_X, my0 = MIRROR_Y, mw = MIRROR_W, mh = MIRROR_H;
    int m_hor = my0 + (mh >> 1) - 1;
    unsigned short* pal = biome_shade_row(sc->biome, 2);

    /* Dark chrome frame */
    fill_span_u16(buf + (my0 - 1) * VIEW_W, mx0 - 1, mx0 + mw + 1, 0x0DDD);
    fill_span_u16(buf + (my0 + mh) * VIEW_W, mx0 - 1, mx0 + mw + 1, 0x0999);

    /* Sky & receding rear road inside mirror */
    for (y = my0; y < my0 + mh; ++y) {
      unsigned short* row = buf + y * VIEW_W;
      row[mx0 - 1] = 0x0BBB;
      row[mx0 + mw] = 0x0BBB;
      if (y < m_hor) {
        fill_span_u16(row, mx0, mx0 + mw, bm->sky_mid);
      } else {
        int dy = y - m_hor;
        int rw = 5 + (dy * 34) / (mh >> 1);
        int mcx = mx0 + (mw >> 1) + (sc->player.x / 95);
        int stripe = (((sc->base_seg - (12 / (dy + 1))) / 2) & 1);
        fill_span_u16(row, mx0, mx0 + mw, pal[stripe ? bm->grass_a : bm->grass_b]);
        fill_span_u16(row, clamp_i(mcx - rw - 2, mx0, mx0 + mw),
                      clamp_i(mcx + rw + 2, mx0, mx0 + mw), pal[stripe ? bm->rumble_a : bm->rumble_b]);
        fill_span_u16(row, clamp_i(mcx - rw, mx0, mx0 + mw),
                      clamp_i(mcx + rw, mx0, mx0 + mw), pal[stripe ? bm->road_a : bm->road_b]);
      }
    }

    /* Project rivals behind the player (0 .. 8000 world units behind) into the mirror! */
    for (i = 0; i < MAX_RIVALS; ++i) {
      struct RivalCar* rv = &sc->rivals[i];
      int dz;
      if (!rv->active) continue;
      dz = sc->player.z - rv->z;
      while (dz < -(total_z >> 1)) dz += total_z;
      while (dz > (total_z >> 1)) dz -= total_z;
      if (dz > 120 && dz < 9000) {
        int dy = (14000 / (dz + 600));
        int ry = clamp_i(m_hor + dy, m_hor + 1, my0 + mh - 2);
        int rx = mx0 + (mw >> 1) - ((rv->x - sc->player.x) * (dy + 4)) / 900;
        int cw = clamp_i(dy >> 1, 2, 8);
        int ch = clamp_i(dy >> 2, 2, 5);
        unsigned short rc = pal[(int)g_rival_mats[rv->color_set % 7][0]];
        int yy;
        for (yy = ry - ch; yy <= ry; ++yy) {
          if (yy >= my0 && yy < my0 + mh) {
            fill_span_u16(buf + yy * VIEW_W, clamp_i(rx - cw, mx0, mx0 + mw),
                          clamp_i(rx + cw, mx0, mx0 + mw), rc);
          }
        }
        /* Tiny glowing headlights on approaching rival! */
        if (ry - 1 >= my0 && rx - cw + 1 >= mx0 && rx + cw - 1 < mx0 + mw) {
          buf[(ry - 1) * VIEW_W + rx - cw + 1] = 0x0FFF;
          buf[(ry - 1) * VIEW_W + rx + cw - 1] = 0x0FFF;
        }
      }
    }
  }
}

/* ---- 9. Spinning 3D Supercar Garage Showcase (renders across 3 cores!) ---- */

void render_garage_band(struct RenderScene* sc, unsigned short* buf, int y0, int y1) {
  const struct CarSpec* spec = &g_car_specs[sc->garage_car % 3];
  int hor = 92;
  int y;

  /* 1. Iconic Synthwave Sunset Horizon Showroom + Perspective Reflection Floor */
  for (y = y0; y < y1; ++y) {
    unsigned short* row = buf + y * VIEW_W;
    if (y < hor) {
      int mid = hor >> 1;
      unsigned short c0, c1;
      int t, sub;
      if (y < mid) {
        int seg_t = (y * 64) / mid;
        t = seg_t >> 2; sub = seg_t & 3;
        c0 = lerp_bgr12(0x0301, 0x0614, t);
        c1 = lerp_bgr12(0x0301, 0x0614, t < 15 ? t + 1 : 15);
      } else {
        int seg_t = ((y - mid) * 64) / (hor - mid);
        t = seg_t >> 2; sub = seg_t & 3;
        c0 = lerp_bgr12(0x0614, 0x063A, t);
        c1 = lerp_bgr12(0x0614, 0x063A, t < 15 ? t + 1 : 15);
      }
      draw_dither_sky_row(row, y, c0, c1, sub);

      /* Slatted OutRun retro sunset sun framed cleanly above the spinning supercar! */
      if (y >= 24 && y < hor - 2) {
        int dy = y - 58;
        int r2 = 34 * 34 - dy * dy;
        if (r2 > 0) {
          int is_slat = (dy > 4 && (dy == 6 || dy == 11 || dy == 12 || dy == 17 || dy == 18 || dy == 23 || dy == 24));
          if (!is_slat) {
            int hw = 0;
            int st = clamp_i(((dy + 34) * 16) / 68, 0, 15);
            unsigned short sc_col = lerp_bgr12(0x04FF, 0x083F, st);
            while ((hw + 1) * (hw + 1) <= r2) ++hw;
            fill_span_u16(row, 160 - hw, 160 + hw + 1, sc_col);
          }
        }
      }
    } else if (y == hor) {
      fill_span_u16(row, 0, VIEW_W, 0x0EE5);
    } else {
      int dy = y - hor;
      int grid_z = (1600 / (dy + 2)) + (sc->frame << 1);
      int is_hline = ((grid_z & 31) == 0);
      unsigned short bg = lerp_bgr12(0x0312, 0x0101, clamp_i(dy >> 3, 0, 15));
      fill_span_u16(row, 0, VIEW_W, is_hline ? 0x0726 : bg);
      {
        int k;
        for (k = -6; k <= 6; ++k) {
          int gx = (VIEW_W >> 1) + (k * dy * 4) / 5;
          if (gx >= 0 && gx < VIEW_W) row[gx] = 0x0625;
        }
      }
    }
  }

  /* 2. Distant Cyber-City Skyline Silhouette along the garage horizon! */
  {
    int b;
    for (b = 0; b < 20; ++b) {
      int x0 = b * 16;
      int bw = 13 + (b & 1) * 2;
      int bh = 10 + (((b * 37 + 7) % 24));
      int top = hor - bh;
      int ry0 = clamp_i(top, y0, y1);
      int ry1 = clamp_i(hor, y0, y1);
      /* Leave a wide open center vista framing the slatted sun & spinning supercar! */
      if (b >= 6 && b <= 13) continue;
      for (y = ry0; y < ry1; ++y) {
        unsigned short* row = buf + y * VIEW_W;
        fill_span_u16(row, x0, x0 + bw, 0x0202);
        if (y == top) {
          fill_span_u16(row, x0, x0 + bw, (b & 1) ? 0x0D3D : 0x0DC3);
        } else if (((y - top) & 3) == 2 && y < hor - 2) {
          int wx;
          for (wx = x0 + 2; wx < x0 + bw - 2; wx += 4) {
            if ((((wx * 5 + y * 3 + b) & 3) < 2) && wx + 1 < VIEW_W) {
              unsigned short wc = ((b + y) & 2) ? 0x05EF : 0x0FE6;
              row[wx] = wc;
              row[wx + 1] = wc;
            }
          }
        }
      }
    }
  }

  /* 3. Brushed-metal circular turntable pedestal cleanly below horizon & above stats card! */
  {
    int cy = 148;
    int rx = 104, ry = 18;
    int ry0 = clamp_i(cy - ry, y0, y1);
    int ry1 = clamp_i(cy + ry + 1, y0, y1);
    for (y = ry0; y < ry1; ++y) {
      int dy = y - cy;
      int num = (ry * ry - dy * dy);
      int w = 0;
      unsigned short pcol;
      if (num <= 0) continue;
      while ((w + 1) * (w + 1) <= (num * rx * rx) / (ry * ry)) ++w;
      pcol = (abs_i(dy) >= ry - 2) ? 0x0EE5 : ((dy < 0) ? 0x0433 : 0x0322);
      fill_span_u16(buf + y * VIEW_W, 160 - w, 160 + w, pcol);
      /* Subtle concentric glossy turntable ring highlight */
      if (abs_i(dy) < ry - 4 && w > 18) {
        int rw = (w * 3) >> 2;
        buf[y * VIEW_W + 160 - rw] = 0x0654;
        buf[y * VIEW_W + 160 + rw] = 0x0654;
      }
      if (w > 4) {
        buf[y * VIEW_W + 160 - w] = 0x0EE5;
        buf[y * VIEW_W + 160 + w - 1] = 0x0EE5;
      }
    }
  }

  /* 4. Hero Spinning 3D Polygon Supercar cleanly framed ON turntable below horizon & sun! */
  draw_3d_car_band(buf, spec->model_id, spec->mat_pal,
                   160, 142, 54,
                   sc->garage_angle & TRIG_MASK, -36, 0,
                   BIOME_EMERALD, 0, 0, 0, 0, VIEW_H, y0, y1, sc->frame);
}
