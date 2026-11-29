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
  int sun_x = ((160 - (sc->sky_scroll >> 2)) % 380 + 380) % 380 - 30;
  int sun_y = hor - 34;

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
    /* Map y in [0..hor] across 2 segments: sky_top->sky_mid->sky_bot */
    {
      int mid = hor >> 1;
      int seg_t, sub;
      if (y < mid) {
        seg_t = (y * 64) / (mid > 0 ? mid : 1);
        t = seg_t >> 2;        /* 0..15 coarse stop */
        sub = seg_t & 3;       /* 0..3 dither sub-step */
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
    int num_stars = (sc->biome == BIOME_STARLIGHT) ? 72 : 44;
    for (s = 0; s < num_stars; ++s) {
      int sx = ((s * 97 + 13 - (sc->sky_scroll >> 4)) % VIEW_W + VIEW_W) % VIEW_W;
      int sy = (s * 43 + 7) % (hor > 20 ? hor - 10 : 10);
      if (sy >= y0 && sy < sky_end) {
        int tw = ((sc->frame >> 3) + s) & 7;
        unsigned short col = (tw == 0) ? 0x0FFF : ((s & 3) == 0 ? 0x0FE8 : 0x0AAA);
        buf[sy * VIEW_W + sx] = col;
      }
    }
  }

  /* Step 3: Aurora Borealis ribbons on Alpine Midnight! */
  if (sc->biome == BIOME_ALPINE) {
    int x;
    for (x = 0; x < VIEW_W; x += 2) {
      int wave = fast_sin(((x * 3) + (sc->frame << 1) + (sc->sky_scroll >> 2)) & TRIG_MASK) >> 12;
      int ay = 26 + wave;
      int h = 14 + ((fast_sin((x * 5 - sc->frame) & TRIG_MASK) >> 13));
      int dy;
      for (dy = 0; dy < h; ++dy) {
        int py = ay + dy;
        if (py >= y0 && py < sky_end && py < hor - 8) {
          unsigned short col = (dy < (h >> 1)) ? 0x08F4 : 0x0D93;
          if (((x + py) & 1) == 0) {
            buf[py * VIEW_W + x] = col;
            buf[py * VIEW_W + x + 1] = col;
          }
        }
      }
    }
  }

  /* Step 4: Celestial Body (Retro Striped Sunset Sun / Synthwave Moon / Ringed Emerald Planet!) */
  {
    int rad = (sc->biome == BIOME_STARLIGHT) ? 24 : 21;
    int sy_start = clamp_i(sun_y - rad, y0, sky_end);
    int sy_end = clamp_i(sun_y + rad, y0, sky_end);
    for (y = sy_start; y < sy_end; ++y) {
      int dy = y - sun_y;
      int r2 = rad * rad - dy * dy;
      int dx = 0;
      if (r2 <= 0) continue;
      /* Integer sqrt for circle half-width */
      while ((dx + 1) * (dx + 1) <= r2) ++dx;
      /* OutRun retro scanline slits across lower half of sunset sun! */
      if (sc->biome == BIOME_EMERALD && dy > 4 && ((dy % 4) == 0)) continue;
      {
        int t = ((dy + rad) * 16) / (rad * 2);
        unsigned short col = lerp_bgr12(bm->sun_col_a, bm->sun_col_b, clamp_i(t, 0, 15));
        fill_span_u16(buf + y * VIEW_W, sun_x - dx, sun_x + dx + 1, col);
      }
    }
    /* Diagonal crystalline planetary ring on Starlight Skyway! */
    if (sc->biome == BIOME_STARLIGHT) {
      int rx;
      for (rx = -42; rx <= 42; ++rx) {
        int px = sun_x + rx;
        int py = sun_y + (rx >> 2);
        if (px >= 0 && px < VIEW_W && py >= y0 && py < sky_end) {
          if (rx < -rad || rx > rad || (rx & 1)) {
            buf[py * VIEW_W + px] = 0x0DF8;
            if (py + 1 < sky_end) buf[(py + 1) * VIEW_W + px] = 0x09C4;
          }
        }
      }
    }
  }

  /* Step 5: Parallax Distant Mountains / Neon Metropolis Skyline! */
  if (sc->biome == BIOME_NEON) {
    /* Glowing Cyber-Tokyo Skyscrapers with twinkling lit windows */
    int bx_scroll = sc->sky_scroll >> 1;
    int b;
    for (b = -2; b < 22; ++b) {
      int id = ((b + (bx_scroll / 18)) & 31);
      int x0 = b * 18 - (bx_scroll % 18);
      int bw = 14 + (id & 3) * 2;
      int bh = 16 + ((id * 29) % 38);
      int top = hor - bh;
      int ry0 = clamp_i(top, y0, sky_end);
      int ry1 = clamp_i(hor + 2, y0, sky_end);
      for (y = ry0; y < ry1; ++y) {
        unsigned short* row = buf + y * VIEW_W;
        fill_span_u16(row, x0, x0 + bw, (id & 1) ? bm->horizon_far : bm->horizon_near);
        /* Neon roofline accent */
        if (y == top) {
          fill_span_u16(row, x0, x0 + bw, (id & 2) ? 0x0F4F : 0x0FE2);
        } else if (((y - top) & 3) == 2 && y < hor - 2) {
          /* Lit skyscraper window rows */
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
    /* Layered procedural mountains / mesas / ocean headlands */
    int x;
    int scroll_far = sc->sky_scroll >> 2;
    int scroll_near = sc->sky_scroll >> 1;
    for (x = 0; x < VIEW_W; x += 2) {
      int a1 = ((x + scroll_far) * 2) & TRIG_MASK;
      int a2 = ((x + scroll_far) * 5) & TRIG_MASK;
      int h_far = 16 + ((fast_sin(a1) + (fast_sin(a2) >> 1)) >> 13);
      int a3 = ((x + scroll_near) * 3) & TRIG_MASK;
      int h_near = 8 + (fast_sin(a3) >> 14);
      int yf, yn;
      if (sc->biome == BIOME_CANYON) {
        /* Flat-top red rock mesas! */
        if (h_far > 20) h_far = 20;
      }
      if (sc->biome == BIOME_EMERALD && x > 188) {
        /* Open sunlit ocean horizon on right side of Emerald Coast! */
        h_far = 2;
        h_near = 0;
      }
      yf = hor - h_far;
      yn = hor - h_near;
      {
        int y_lo = (yf < y0) ? y0 : (yf > sky_end ? sky_end : yf);
        int y_hi = (hor + 2 < y0) ? y0 : (hor + 2 > sky_end ? sky_end : hor + 2);
        if (y_lo < y_hi) {
          unsigned int* dst32 = (unsigned int*)(buf + y_lo * VIEW_W + x);
          unsigned short c_far = bm->horizon_far;
          unsigned short c_near = bm->horizon_near;
          unsigned int c2_far = (unsigned int)c_far | ((unsigned int)c_far << 16);
          unsigned int c2_near = (unsigned int)c_near | ((unsigned int)c_near << 16);
          int is_alpine = (sc->biome == BIOME_ALPINE);
          for (y = y_lo; y < y_hi; ++y) {
            unsigned int c2 = (y >= yn) ? c2_near : c2_far;
            if (is_alpine && y < yf + 4) c2 = 0x0DDA0DDAu;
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

  /* Crisp continuous outer road-edge markings (OutRun 2 / Ridge Racer readability!) */
  if (hw >= 10) {
    unsigned short c_edge = (biome == BIOME_NEON || biome == BIOME_STARLIGHT || biome == BIOME_VOLCANIC)
                            ? c_lane : pal[15];
    fill_span_u16(row, x_rl + 1, x_rl + 1 + lane_w, c_edge);
    fill_span_u16(row, x_rr - 1 - lane_w, x_rr - 1, c_edge);
  }

  /* Wet reflective shimmer glints on wet asphalt */
  if ((flags & SEG_F_WET) && hw > 16) {
    int glint_x = cx + (((y * 19 + frame * 7) & 63) - 32) * hw / 64;
    unsigned short gc = (biome == BIOME_NEON) ? pal[(y & 2) ? 62 : 93] : pal[15];
    fill_span_u16(row, glint_x - (lane_w << 1), glint_x + (lane_w << 1), gc);
  }

  /* 3-Lane dashed lines (two lane dividers at -hw/3 and +hw/3) */
  if (stripe && hw >= 8) {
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

  /* Glowing animated Turbo Boost Pads embedded in left/center/right lane! */
  if ((flags & (SEG_F_BOOST_L | SEG_F_BOOST_C | SEG_F_BOOST_R)) && hw >= 10) {
    int bw = (hw * 14) >> 6;
    int anim = ((frame >> 1) + (y >> 1)) & 3;
    unsigned short bc = (anim < 2) ? 0x0FE4 : 0x03DF;  /* Pulsing electric cyan / gold */
    if (flags & SEG_F_BOOST_L) {
      int bx = cx - ((hw * 42) >> 6);
      fill_span_u16(row, bx - bw, bx + bw, bc);
    }
    if (flags & SEG_F_BOOST_C) {
      fill_span_u16(row, cx - bw, cx + bw, bc);
    }
    if (flags & SEG_F_BOOST_R) {
      int bx = cx + ((hw * 42) >> 6);
      fill_span_u16(row, bx - bw, bx + bw, bc);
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
    int stripe = ((p0->seg_idx / 3) & 1);
    unsigned short* pal = biome_shade_row(sc->biome, p0->shade);
    unsigned short c_grass_l = pal[stripe ? bm->grass_a : bm->grass_b];
    unsigned short c_grass_r = pal[stripe ? bm->shoulder_r_a : bm->shoulder_r_b];
    struct Segment* seg = &g_segs[p0->seg_idx];

    if (y_bot > max_y) y_bot = max_y;
    if (y_top >= y_bot) continue;
    max_y = y_top;

    /* Clip segment's vertical span to this core's band [y0, y1) */
    ry_top = (y_top < y0) ? y0 : y_top;
    ry_bot = (y_bot > y1) ? y1 : y_bot;
    if (ry_top >= ry_bot) continue;

    dy = p0->sy - p1->sy;
    if (dy < 1) dy = 1;

    for (y = ry_top; y < ry_bot; ++y) {
      unsigned short* row = buf + y * VIEW_W;
      /* Linear interpolation factor t from p1 (top) to p0 (bottom) */
      int num = y - p1->sy;
      int cx_l = p1->sx_l + ((p0->sx_l - p1->sx_l) * num) / dy;
      int cx_r = p1->sx_r + ((p0->sx_r - p1->sx_r) * num) / dy;
      int hw = p1->half_w + ((p0->half_w - p1->half_w) * num) / dy;
      int fpx = p1->fork_px + ((p0->fork_px - p1->fork_px) * num) / dy;
      int mid_x = (cx_l + cx_r) >> 1;

      /* Draw single road OR physical dual Y-Fork roads with zero shoulder overdraw! */
      if (fpx > 4) {
        if (sc->biome == BIOME_STARLIGHT) {
          unsigned short vc = (stripe && (y & 3) == 0) ? pal[49] : pal[64];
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
          unsigned short vc = (stripe && (y & 3) == 0) ? pal[49] : pal[64];
          if (x_cl > 0) fill_span_u16(row, 0, x_cl, vc);
          if (x_cr < VIEW_W) fill_span_u16(row, x_cr, VIEW_W, vc);
        } else {
          if (x_cl > 0) fill_span_u16(row, 0, x_cl, c_grass_l);
          if (x_cr < VIEW_W) fill_span_u16(row, x_cr, VIEW_W, c_grass_r);
          if (sc->biome == BIOME_EMERALD && x_cr < VIEW_W - 12) {
            int wx = x_cr + 8 + (((y * 13 + sc->frame * 3) & 31) * 3);
            if (wx < VIEW_W - 8) fill_span_u16(row, wx, wx + 8, pal[62]);
          }
          if (sc->biome == BIOME_VOLCANIC && x_cr < VIEW_W - 12 && ((y + (sc->frame >> 2)) & 3) == 0) {
            int lx = x_cr + 12 + (((y * 17) & 31) * 2);
            if (lx < VIEW_W - 10) fill_span_u16(row, lx, lx + 12, pal[204]);
          }
        }
        draw_single_road_deck(row, y, mid_x, hw, stripe, p0->flags,
                              seg->skid_l, seg->skid_r, sc->biome, bm, pal, sc->frame);
      }
    }
  }

  /* Fill any remaining gap between horizon_y and the highest projected road crest */
  {
    int gy0 = clamp_i(sc->horizon_y, y0, y1);
    int gy1 = clamp_i(max_y, y0, y1);
    if (gy0 < gy1) {
      unsigned short* fpal = biome_shade_row(sc->biome, 7);
      unsigned short gcol_l = fpal[(int)bm->grass_a];
      unsigned short gcol_r = fpal[(int)bm->shoulder_r_a];
      int y;
      for (y = gy0; y < gy1; ++y) {
        unsigned short* row = buf + y * VIEW_W;
        if (sc->biome == BIOME_STARLIGHT) {
          unsigned short sc_bg = ((y & 3) == 0) ? 0x0421 : 0x0210;
          fill_span_u16(row, 0, VIEW_W, sc_bg);
          {
            int sx = ((y * 53 + sc->sky_scroll) & 255) + 32;
            if (sx < VIEW_W) row[sx] = 0x0CF8;
          }
        } else if (gcol_l != gcol_r) {
          fill_span_u16(row, 0, VIEW_W >> 1, gcol_l);
          fill_span_u16(row, VIEW_W >> 1, VIEW_W, gcol_r);
        } else {
          fill_span_u16(row, 0, VIEW_W, gcol_l);
        }
      }
    }
  }
}

/* Draw vaulted illuminated tunnel arches & overhead gantries back-to-front. */
static void draw_tunnel_arch(unsigned short* buf, struct ProjSeg* ps,
                             const struct BiomeDesc* bm, int biome, int y0, int y1) {
  int cx = (ps->sx_l + ps->sx_r) >> 1;
  int hw = ps->half_w + (ps->half_w >> 3) + 4;
  int arch_h = (hw * 5) >> 2;
  int wall_t = (hw >> 2) + 4;
  int top_y = ps->sy - arch_h;
  int bot_y = ps->sy;
  int clip = ps->clip_y;
  unsigned short* pal = biome_shade_row(biome, ps->tunnel_lit ? 13 : 10);
  unsigned short c_wall = pal[(int)bm->tunnel_wall];
  unsigned short c_lamp = pal[(int)bm->tunnel_lamp];
  int ry0, ry1, y;

  if (arch_h < 6 || bot_y <= 0) return;
  if (bot_y > clip) bot_y = clip;
  ry0 = clamp_i(top_y - wall_t, y0, y1);
  ry1 = clamp_i(bot_y, y0, y1);
  if (ry0 >= ry1) return;

  for (y = ry0; y < ry1; ++y) {
    unsigned short* row = buf + y * VIEW_W;
    if (y < top_y) {
      /* Vaulted tunnel roof slab + glowing overhead neon/sodium lamp bar! */
      fill_span_u16(row, cx - hw - wall_t, cx + hw + wall_t, c_wall);
      if (ps->tunnel_lit && y >= top_y - (wall_t >> 1) - 1) {
        fill_span_u16(row, cx - (hw >> 1), cx + (hw >> 1), c_lamp);
      }
    } else {
      /* Left & right tunnel sidewalls (tapered near ceiling arch) */
      int u = y - top_y;
      int inset = (u < (arch_h >> 2)) ? (((arch_h >> 2) - u) >> 1) : 0;
      fill_span_u16(row, cx - hw - wall_t, cx - hw + inset, c_wall);
      fill_span_u16(row, cx + hw - inset, cx + hw + wall_t, c_wall);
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
  static int sx_v[144], sy_v[144], sz_v[144];
  static int order[128];
  static unsigned short tri_col[128];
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

    /* Camera distance in car-local units (1000 = 1 car half-width).
     * persp_k = scale_px * 3 gives crisp arcade proportions (~94px wide hero, ~1-lane rival). */
    int cam_dist = 4800;
    int persp_k = scale_px * 3;

    /* Projected dark ground shadow directly beneath car! */
    if (!hologram) {
      int sh_w = (scale_px * 15) >> 4;
      int sh_h = (scale_px >> 3) + 2;
      int ry0 = clamp_i(ground_y - sh_h, y0, y_clip);
      int ry1 = clamp_i(ground_y + 3, y0, y_clip);
      unsigned short sh_col = biome_shade_row(biome, 11)[16];
      int y;
      for (y = ry0; y < ry1; ++y) {
        int d = abs_i(y - (ground_y - (sh_h >> 1) + 1));
        int w = sh_w - (d * sh_w) / (sh_h + 3);
        fill_span_u16(buf + y * VIEW_W, screen_cx - w, screen_cx + w, sh_col);
      }
    }

    /* Pre-shift rotation matrix to 12-bit fixed point for inline single-cycle mul (no fixmul calls!) */
    {
      int r00 = m00 >> 4, r01 = m01 >> 4, r02 = m02 >> 4;
      int r10 = m10 >> 4, r11 = m11 >> 4, r12 = m12 >> 4;
      int r20 = m20 >> 4, r21 = m21 >> 4, r22 = m22 >> 4;
      int pk12 = persp_k << 12;
      const short* vp = &g_car_verts[v_off * 4];

      for (i = 0; i < v_cnt; ++i) {
        int vx = vp[0];
        int vy = vp[1] - 260;
        int vz = vp[2];
        int rx = (r00 * vx + r01 * vy + r02 * vz) >> 12;
        int ry = ((r10 * vx + r11 * vy + r12 * vz) >> 12) + 260;
        int rz = (r20 * vx + r21 * vy + r22 * vz) >> 12;
        int z_cam = cam_dist + rz;
        int inv_z;
        vp += 4;
        if (z_cam < 600) z_cam = 600;
        inv_z = pk12 / z_cam;
        sx_v[i] = screen_cx + ((rx * inv_z) >> 12);
        sy_v[i] = ground_y - ((ry * inv_z) >> 12);
        sz_v[i] = z_cam;
      }
    }

    /* Rotate directional sun vector into car-local space by R^T */
    {
      int slx = bm->sun_lx, sly = bm->sun_ly, slz = bm->sun_lz;
      int lx = (fixmul(m00, slx) + fixmul(m10, sly) + fixmul(m20, slz));
      int ly = (fixmul(m01, slx) + fixmul(m11, sly) + fixmul(m21, slz));
      int lz = (fixmul(m02, slx) + fixmul(m12, sly) + fixmul(m22, slz));
      /* Halfway vector in car-local space for crisp narrow specular glints */
      int vx_l = -fixmul(m20, 220);
      int vy_l = -fixmul(m21, 220);
      int vz_l = -fixmul(m22, 220);
      int hx = (lx + vx_l) >> 1;
      int hy = (ly + vy_l) >> 1;
      int hz = (lz + vz_l) >> 1;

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

          /* Clean painter decal Z-bias so lights, exhausts, bezel & stripes never Z-fight */
          if (mat == 6 || mat == 7 || mat == 8) sum_z -= 900;
          else if (mat == 9) sum_z -= 280;
          else if (mat == 2) sum_z -= 240;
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
            else col = 0x0358;
          } else if (mat == 7) {
            /* MAT_HEADLIGHT: bright warm xenon beam */
            col = 0x0BFF;
          } else if (mat == 5) {
            /* MAT_WHEEL: rich dark rubber tire */
            int ndl = (nx * lx + ny * ly + nz * lz) >> 8;
            int off = clamp_i(1 + (ndl >> 7), 0, 2);
            col = biome_shades[(sh_lv << 8) + 16 + off];
          } else if (mat == 9) {
            /* MAT_DIFFUSER / taillight housing bezel: deep carbon fiber */
            int ndl = (nx * lx + ny * ly + nz * lz) >> 8;
            int off = clamp_i(2 + (ndl >> 6), 1, 4);
            col = biome_shades[(sh_lv << 8) + 16 + off];
          } else {
            /* Crisp arcade cel-shading + subtle metallic sheen (never washes out to white!) */
            int ndl = (nx * lx + ny * ly + nz * lz) >> 8;     /* -256..+256 */
            int ndh = (nx * hx + ny * hy + nz * hz) >> 8;     /* -256..+256 */
            int p_idx = mat_pal[mat];
            int ramp_base = p_idx & 0xF0;
            int ramp_off = p_idx & 0x0F;
            int lit_off = ramp_off + (ndl >> 5) - 1;

            if (mat == 3) {
              /* MAT_CANOPY: glossy deep dark windshield with narrow bright reflection glint */
              lit_off = ramp_off + (ndl >> 6) - 2;
              if (ndh > 195) lit_off += 4;
              if (lit_off < 1) lit_off = 1; else if (lit_off > 13) lit_off = 13;
            } else {
              /* Painted body / stripe / wing: saturated colors with tasteful specular highlight */
              if (ndh > 185) lit_off += 2;
              if (base_shade >= 13) lit_off += 2;
              if (lit_off < 2) lit_off = 2; else if (lit_off > 14) lit_off = 14;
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

  /* Animated twin 3D Nitro / Drift-Boost Exhaust Flame Cones anchored right at exhaust tips! */
  if (boost_tier > 0 && !hologram && scale_px >= 20 && abs_i(yaw) < 180) {
    int f_len = 5 + boost_tier * 4 + ((frame & 1) ? 3 : 0);
    int f_w = 2 + boost_tier;
    int fy = ground_y + 5;
    int dx_ex = (scale_px * 5) >> 4;
    unsigned short f_outer = (boost_tier >= 3) ? 0x0F4F : (boost_tier == 2 ? 0x02BF : 0x0FE4);
    unsigned short f_inner = 0x0FFF;
    int sgn;
    for (sgn = -1; sgn <= 1; sgn += 2) {
      int ex = screen_cx + sgn * dx_ex - (yaw >> 2);
      draw_tri_band(buf, ex - f_w, fy, ex + f_w, fy, ex - (yaw >> 1), fy + f_len,
                    f_outer, y0, y1, clip_y, 0);
      draw_tri_band(buf, ex - (f_w >> 1), fy, ex + (f_w >> 1), fy, ex - (yaw >> 2), fy + (f_len >> 1),
                    f_inner, y0, y1, clip_y, 0);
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
      /* Rain streak / snow flake / rising ember */
      int len = (sc->biome == BIOME_NEON) ? 5 : 2;
      int k;
      for (k = 0; k < len; ++k) {
        int yy = py + k;
        if (yy >= y0 && yy < y1 && px >= 0 && px < VIEW_W) {
          buf[yy * VIEW_W + px] = col;
        }
      }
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

  /* Precompute rival & ghost track segment indices ONCE (saves 800 divs/mods per core!). */
  {
    int rival_seg[MAX_RIVALS];
    int ghost_seg = -1;
    for (r = 0; r < MAX_RIVALS; ++r) {
      struct RivalCar* rv = &sc->rivals[r];
      if (rv->active) {
        int rz = rv->z % total_z;
        if (rz < 0) rz += total_z;
        rival_seg[r] = rz / SEG_LEN;
      } else {
        rival_seg[r] = -1;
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

      if (ps->flags & SEG_F_TUNNEL) {
        draw_tunnel_arch(buf, ps, bm, sc->biome, y0, y1);
      }
      if (ps->flags & (SEG_F_CHECKPOINT | SEG_F_FORK_SIGN)) {
        draw_gantry(buf, ps, sc->biome, y0, y1);
      }
      if (seg->prop_l.spr_id != 255) {
        int px = ps->sx_l + fixmul(seg->prop_l.offset_x, ps->scale);
        int sp_scale = (ps->scale * seg->prop_l.scale) >> 2;
        draw_sprite_band(buf, seg->prop_l.spr_id, px, ps->sy, sp_scale, ps->clip_y,
                         sc->biome, ps->shade, y0, y1);
      }
      if (seg->prop_r.spr_id != 255) {
        int px = ps->sx_r + fixmul(seg->prop_r.offset_x, ps->scale);
        int sp_scale = (ps->scale * seg->prop_r.scale) >> 2;
        draw_sprite_band(buf, seg->prop_r.spr_id, px, ps->sy, sp_scale, ps->clip_y,
                         sc->biome, ps->shade, y0, y1);
      }
      for (r = 0; r < MAX_RIVALS; ++r) {
        if (rival_seg[r] == sidx) {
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
    int car_x = (VIEW_W >> 1) - (sc->player.drift_dir * 8);
    int car_y = (sc->cam_mode == CAM_WIDE ? 202 : 206) + bounce + off_jolt - (sc->player.y >> 5);
    int car_scale = (sc->cam_mode == CAM_WIDE) ? 44 : 52;
    int car_shade = sc->player.in_tunnel ? (g_segs[sc->base_seg].light ? 13 : 10) : 0;

    draw_3d_car_band(buf, spec->model_id, spec->mat_pal,
                     car_x, car_y, car_scale,
                     sc->player.yaw, -40 + sc->player.pitch, sc->player.roll,
                     sc->biome, car_shade, sc->player.braking || (sc->player.drift_dir != 0),
                     sc->player.boost_timer > 0 ? sc->player.boost_tier : 0,
                     0, VIEW_H, y0, y1, sc->frame);
  }

  /* 5. 3D Particles (sparks, tire smoke, rain/snow/embers, fireworks) */
  draw_particles_band(sc, buf, y0, y1);

  /* 6. Overdrive Radial Speed Lines across all 3 parallel bands! */
  if (sc->speed_lines > 0) {
    unsigned short lc = (sc->player.boost_tier >= 3) ? 0x0F6F : (sc->player.boost_tier == 2 ? 0x03EF : 0x0FFF);
    for (i = 0; i < sc->speed_lines; ++i) {
      int ly = ((i * 37 + sc->frame * 13) % (VIEW_H - 20)) + 10;
      if (ly >= y0 && ly < y1) {
        int len = 14 + ((i * 7 + sc->frame * 5) & 31);
        if (i & 1) {
          fill_span_u16(buf + ly * VIEW_W, 0, len, lc);
        } else {
          fill_span_u16(buf + ly * VIEW_W, VIEW_W - len, VIEW_W, lc);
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

  /* Live 2D Course Minimap (top-right corner, y=28..76 inside Core 0 band) */
  if ((sc->state == STATE_RACE || sc->state == STATE_COUNTDOWN) && g_seg_count > 0) {
    int cx = 290, cy = 54;
    int p_idx;
    /* Crisp opaque dark radar housing with bright cyan tech border */
    fill_span_u16(buf + (cy - 22) * VIEW_W, cx - 22, cx + 23, 0x0DD3);
    fill_span_u16(buf + (cy + 22) * VIEW_W, cx - 22, cx + 23, 0x0DD3);
    for (y = cy - 21; y <= cy + 21; ++y) {
      unsigned short* row = buf + y * VIEW_W;
      row[cx - 22] = 0x0DD3;
      fill_span_u16(row, cx - 21, cx + 22, 0x0211);
      row[cx + 22] = 0x0DD3;
    }
    /* Course loop points */
    for (i = 0; i < MINIMAP_PTS; ++i) {
      int mx = cx + ((int)g_minimap[i].x >> 1);
      int my = cy + ((int)g_minimap[i].y >> 1);
      if (mx >= 266 && mx < 316 && my >= 30 && my < 80) {
        unsigned short mc = (i == 0) ? 0x0FFF : 0x08B8;
        buf[my * VIEW_W + mx] = mc;
        buf[my * VIEW_W + mx + 1] = mc;
      }
    }
    /* Rival dots */
    for (i = 0; i < MAX_RIVALS; ++i) {
      struct RivalCar* rv = &sc->rivals[i];
      int rz, ri, mx, my;
      if (!rv->active) continue;
      rz = rv->z % total_z;
      if (rz < 0) rz += total_z;
      ri = (rz * MINIMAP_PTS) / total_z;
      if (ri < 0) ri = 0;
      if (ri >= MINIMAP_PTS) ri = MINIMAP_PTS - 1;
      mx = cx + ((int)g_minimap[ri].x >> 1);
      my = cy + ((int)g_minimap[ri].y >> 1);
      if (mx >= 266 && mx < 315 && my >= 30 && my < 79) {
        buf[my * VIEW_W + mx] = 0x048F;
        buf[my * VIEW_W + mx + 1] = 0x048F;
        buf[(my + 1) * VIEW_W + mx] = 0x048F;
      }
    }
    /* Pulsing Player indicator */
    {
      int pz = sc->player.z % total_z;
      unsigned short pc = ((sc->frame >> 2) & 1) ? 0x0FFF : 0x03EF;
      int mx, my;
      if (pz < 0) pz += total_z;
      p_idx = (pz * MINIMAP_PTS) / total_z;
      if (p_idx < 0) p_idx = 0;
      if (p_idx >= MINIMAP_PTS) p_idx = MINIMAP_PTS - 1;
      mx = cx + ((int)g_minimap[p_idx].x >> 1);
      my = cy + ((int)g_minimap[p_idx].y >> 1);
      if (mx >= 267 && mx < 315 && my >= 31 && my < 79) {
        fill_span_u16(buf + (my - 1) * VIEW_W, mx - 1, mx + 2, pc);
        fill_span_u16(buf + my * VIEW_W, mx - 1, mx + 2, pc);
        fill_span_u16(buf + (my + 1) * VIEW_W, mx - 1, mx + 2, pc);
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
  int hor = 104;
  int y;

  /* 1. Sleek automotive studio backdrop + subtle perspective showroom floor */
  for (y = y0; y < y1; ++y) {
    unsigned short* row = buf + y * VIEW_W;
    if (y < hor) {
      int t = (y * 15) / hor;
      unsigned short c0 = lerp_bgr12(0x0210, 0x0531, t);
      unsigned short c1 = lerp_bgr12(0x0210, 0x0531, t < 15 ? t + 1 : 15);
      draw_dither_sky_row(row, y, c0, c1, (y & 3));
      /* Soft studio spotlight halo behind the spinning supercar */
      if (y >= 46 && y < hor) {
        int dy = y - 82;
        int rad2 = 52 * 52 - dy * dy;
        if (rad2 > 0) {
          int hw = 0;
          while ((hw + 1) * (hw + 1) <= rad2 * 3) ++hw;
          fill_span_u16(row, 160 - hw, 160 + hw, lerp_bgr12(c0, 0x0752, 8));
        }
      }
    } else if (y == hor) {
      fill_span_u16(row, 0, VIEW_W, 0x0B83);
    } else {
      int dy = y - hor;
      int grid_z = (1800 / (dy + 2)) + (sc->frame << 1);
      int is_hline = ((grid_z & 31) == 0);
      unsigned short bg = lerp_bgr12(0x0321, 0x0110, clamp_i(dy >> 3, 0, 15));
      fill_span_u16(row, 0, VIEW_W, is_hline ? 0x0542 : bg);
      {
        int k;
        for (k = -5; k <= 5; ++k) {
          int gx = (VIEW_W >> 1) + (k * dy * 4) / 5;
          if (gx >= 0 && gx < VIEW_W) row[gx] = 0x0542;
        }
      }
    }
  }

  /* 2. Brushed-metal circular turntable pedestal with glowing cyan rim */
  {
    int cy = 152;
    int rx = 104, ry = 20;
    int ry0 = clamp_i(cy - ry, y0, y1);
    int ry1 = clamp_i(cy + ry + 1, y0, y1);
    for (y = ry0; y < ry1; ++y) {
      int dy = y - cy;
      int num = (ry * ry - dy * dy);
      int w = 0;
      if (num <= 0) continue;
      while ((w + 1) * (w + 1) <= (num * rx * rx) / (ry * ry)) ++w;
      fill_span_u16(buf + y * VIEW_W, 160 - w, 160 + w,
                    (abs_i(dy) >= ry - 2) ? 0x0EE4 : ((dy < 0) ? 0x0432 : 0x0321));
      if (w > 4) {
        buf[y * VIEW_W + 160 - w] = 0x0EE4;
        buf[y * VIEW_W + 160 + w - 1] = 0x0EE4;
      }
    }
  }

  /* 3. Big crisp spinning 3D Polygon Supercar centered above stats panel! */
  draw_3d_car_band(buf, spec->model_id, spec->mat_pal,
                   160, 150, 68,
                   sc->garage_angle & TRIG_MASK, -44, 0,
                   BIOME_EMERALD, 0, 0, 0, 0, VIEW_H, y0, y1, sc->frame);
}
