/*
 * Host-native verification & preview harness for OVERDRIVE.
 *
 * Tests math, all 6 procedural biomes & Y-forks, 60 Hz drift/nitro/AI physics,
 * 3-band vs 1-band 3D renderer pixel parity, 3D Garage showcase, records
 * scoring, and 25 kHz PCM tracker + engine + tunnel-reverb DSP.
 *
 * If OVERDRIVE_DUMP_DIR is set, writes 320x236 PPM previews for inspection.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include "../overdrive.h"

/* ---- Globals normally defined in main.c ---- */
volatile short* g_tilemap = NULL;
volatile short* g_tile_fb = NULL;
volatile short* g_spritemap = NULL;
volatile short* g_pixel_fb = NULL;

static struct Segment g_segs_storage[MAX_SEGS];

struct RenderScene g_scene;
struct Popup g_popup;

int g_state = STATE_TITLE;
int g_mode = MODE_TOUR;
int g_biome = BIOME_EMERALD;
int g_stage_num = 1;
int g_lap = 1;
int g_total_laps = 3;
int g_score = 0;
int g_time_left = 45 * 60;
int g_race_ticks = 0;
int g_countdown = 0;
int g_go_timer = 0;
int g_ta_new_pb = 0;
int g_position = 1;
int g_total_cars = 8;
int g_radio_station = 0;
int g_muted = 0;
int g_mirror_on = 1;
int g_cam_mode = 0;
int g_menu_sel = 0;
int g_garage_car = 0;
int g_track_sel = 0;
int g_autopilot = 0;
int g_fps = 60;
int g_tour_route[3] = { BIOME_EMERALD, BIOME_NEON, BIOME_STARLIGHT };
int g_gp_points = 0;
int g_near_misses = 0;
int g_max_drift_score = 0;
int g_fork_left_biome = BIOME_NEON;
int g_fork_right_biome = BIOME_CANYON;
int g_next_biome = BIOME_NEON;
int g_stage_saved_time = 60 * 60;
int g_stage_saved_ticks = 0;
int g_stage_saved_nitro = 500;


/* External audio host helpers (audio.c) */
extern void audio_host_init(unsigned char* bank_ptr);
extern void audio_render_chunk(short* out_buf, int count);

/* ---- Exact C mirrors of gfx.s routines for HOST_TEST ---- */

void blit_band(volatile short* fb, unsigned short* back, int y0, int y1) {
  int y;
  if (y0 < 0) y0 = 0;
  if (y1 > VIEW_H) y1 = VIEW_H;
  for (y = y0; y < y1; ++y) {
    memcpy((void*)(fb + y * VIEW_W), back + y * VIEW_W, VIEW_W * sizeof(unsigned short));
  }
}

void copy_words(void* dst, const void* src, int word_count) {
  if (word_count <= 0) return;
  memcpy(dst, src, (size_t)word_count * 4);
}

void fill_span_u16(unsigned short* row, int x0, int x1, unsigned short col) {
  int x;
  if (x0 < 0) x0 = 0;
  if (x1 > VIEW_W) x1 = VIEW_W;
  for (x = x0; x < x1; ++x) row[x] = col;
}

void draw_dither_sky_row(unsigned short* row, int y, unsigned short c0, unsigned short c1, int dither_step) {
  int x;
  if (dither_step <= 0) { fill_span_u16(row, 0, VIEW_W, c0); return; }
  if (dither_step >= 4) { fill_span_u16(row, 0, VIEW_W, c1); return; }
  if (dither_step == 2) {
    for (x = 0; x < VIEW_W; ++x) row[x] = ((x ^ y) & 1) ? c1 : c0;
    return;
  }
  if (dither_step == 3) {
    unsigned short tmp = c0; c0 = c1; c1 = tmp;
  }
  for (x = 0; x < VIEW_W; ++x) {
    int hit = ((y & 1) == 0) ? ((x & 3) == 0) : ((x & 3) == 2);
    row[x] = hit ? c1 : c0;
  }
}

void draw_sprite_row_asm(unsigned short* dst_row, unsigned char* src_row,
                         unsigned short* shade_pal, int x0, int count, int u_start, int du) {
  int i;
  for (i = 0; i < count; ++i) {
    unsigned char idx = src_row[(unsigned)u_start >> 16];
    if (idx != 0) dst_row[x0 + i] = shade_pal[idx];
    u_start += du;
  }
}

int audio_mix_voice_asm(int* mix, unsigned char* sample, short* vol_row,
                        int count, int phase, int step) {
  int i;
  for (i = 0; i < count; ++i) {
    unsigned char b = sample[(unsigned)phase >> 16];
    mix[i] += (int)vol_row[b];
    phase += step;
  }
  return phase;
}

void audio_reverb_asm(int* mix, short* out, int count, int* delay_buf, int* reverb_state) {
  int delay_len = reverb_state[0];
  int idx = reverb_state[1];
  int lp = reverb_state[2];
  int wet_shift = reverb_state[3];
  int i;
  for (i = 0; i < count; ++i) {
    int x = mix[i];
    int y = delay_buf[idx];
    lp += (y - lp) >> 2;
    delay_buf[idx] = (x >> 1) + (lp >> 1) + (lp >> 3);
    idx++;
    if (idx >= delay_len) idx = 0;
    int s = x + (y >> wet_shift);
    if (s > 32767) s = 32767;
    if (s < -32768) s = -32768;
    out[i] = (short)s;
  }
  reverb_state[1] = idx;
  reverb_state[2] = lp;
}

/* ---- Minimal PPM (P6) writer for visual inspection of 12-bit BGR frames ---- */
static void dump_ppm(const char* dir, const char* name, const unsigned short* fb) {
  char path[512];
  FILE* f;
  unsigned char row[VIEW_W * 3];
  int x, y;
  if (!dir || !dir[0]) return;
  snprintf(path, sizeof(path), "%s/%s.ppm", dir, name);
  f = fopen(path, "wb");
  if (!f) return;
  fprintf(f, "P6\n%d %d\n255\n", VIEW_W, VIEW_H);
  for (y = 0; y < VIEW_H; ++y) {
    for (x = 0; x < VIEW_W; ++x) {
      unsigned short c = fb[y * VIEW_W + x];
      /* Dioptase VGA 12-bit BGR: B=[11:8], G=[7:4], R=[3:0] */
      int b = (c >> 8) & 15;
      int g = (c >> 4) & 15;
      int r = c & 15;
      row[x * 3 + 0] = (unsigned char)(r * 17);
      row[x * 3 + 1] = (unsigned char)(g * 17);
      row[x * 3 + 2] = (unsigned char)(b * 17);
    }
    fwrite(row, 1, sizeof(row), f);
  }
  fclose(f);
}

static int g_failures = 0;
#define CHECK(cond, msg) do { \
  if (!(cond)) { \
    fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); \
    g_failures++; \
  } \
} while (0)

int main(void) {
  const char* dump_dir = getenv("OVERDRIVE_DUMP_DIR");
  unsigned short fb_single[VIEW_W * VIEW_H];
  unsigned short fb_banded[VIEW_W * VIEW_H];
  int b, t;

  g_segs = g_segs_storage;
  printf("=== OVERDRIVE host verification ===\n");

  /* 1. Math & LUT checks */
  CHECK(fixmul(65536, 65536) == 65536, "fixmul(1.0, 1.0) == 1.0");
  CHECK(fixmul(-65536, 32768) == -32768, "fixmul(-1.0, 0.5) == -0.5");
  CHECK(fast_sin(0) == 0 && fast_cos(0) == 65536, "trig LUT at angle 0");
  CHECK(fast_sin(256) == 65536 && abs(fast_cos(256)) <= 2, "trig LUT at 90 deg");

  /* 2. Track generation across all 6 biomes */
  for (b = 0; b < NUM_BIOMES; ++b) {
    int tunnels = 0, forks = 0, pads = 0, props = 0, i;
    track_generate(b, MODE_TOUR);
    CHECK(g_seg_count > 300 && g_seg_count <= MAX_SEGS, "valid segment count");
    for (i = 0; i < g_seg_count; ++i) {
      if (g_segs[i].flags & SEG_F_TUNNEL) tunnels++;
      if (g_segs[i].fork_gap > 0) forks++;
      if (g_segs[i].flags & (SEG_F_BOOST_L | SEG_F_BOOST_C | SEG_F_BOOST_R)) pads++;
      if (g_segs[i].prop_l.spr_id != 255 || g_segs[i].prop_r.spr_id != 255) props++;
    }
    CHECK(props > 50, "biome has rich roadside props");
    CHECK(pads >= 2, "biome has boost pads");
    if (b == BIOME_EMERALD || b == BIOME_NEON || b == BIOME_CANYON) {
      CHECK(forks > 20, "Grand Tour stage has physical 3D Y-fork");
    }
    if (b == BIOME_NEON || b == BIOME_ALPINE || b == BIOME_VOLCANIC) {
      CHECK(tunnels > 15, "biome has vaulted tunnel");
    }
    printf("  Biome %d (%s): %d segs, %d tunnels, %d fork segs, %d boost pads, %d props\n",
           b, g_biomes[b].name, g_seg_count, tunnels, forks, pads, props);
  }

  /* 3. Driving physics, 6 gears, 3-tier Power Drift, Nitro, AI rivals, Autopilot */
  race_init_stage(BIOME_EMERALD, MODE_TOUR, CAR_CLASS_GTR, 1);
  g_countdown = 0;
  g_state = STATE_RACE;
  int max_spd = 0, max_gear = 0;
  for (t = 0; t < 300; ++t) {
    race_tick(1, 0, 0, 0, 0);
    if (g_scene.player.speed > max_spd) max_spd = g_scene.player.speed;
    if (g_scene.player.gear > max_gear) max_gear = g_scene.player.gear;
  }
  CHECK(max_spd > 24000, "car accelerates above 240 km/h");
  CHECK(max_gear >= 5, "transmission shifts through 5+ gears");
  CHECK(g_scene.player.z > 40000, "car advances along track");

  /* Trigger a sustained Power Drift and verify Tier 1+ charge & boost release */
  int max_drift_tier = 0;
  for (t = 0; t < 95; ++t) {
    /* Countersteer subtly to stay on road while holding drift charge */
    int st = (t < 8) ? 1 : ((g_scene.player.x > 600) ? -1 : 1);
    race_tick(1, 0, st, 1, 0);
    if (g_scene.player.drift_tier > max_drift_tier) max_drift_tier = g_scene.player.drift_tier;
  }
  CHECK(max_drift_tier >= 2, "sustained drift reaches Tier 2+ turbo");
  /* Release drift -> should trigger boost flames! */
  race_tick(1, 0, 0, 0, 0);
  CHECK(g_scene.player.boost_timer > 0, "releasing charged drift fires boost ignition");
  printf("  Physics OK: max_spd=%d, max_gear=%d, drift_tier=%d, boost_timer=%d\n",
         max_spd, max_gear, max_drift_tier, g_scene.player.boost_timer);

  /* Verify pure player control: releasing gas during boost coasts down (no auto-driving!) */
  {
    int spd_before = g_scene.player.speed;
    for (t = 0; t < 15; ++t) race_tick(0, 0, 0, 0, 0);
    CHECK(g_scene.player.speed < spd_before, "releasing gas coasts down even with active boost");
    /* Braking cancels boost immediately */
    g_scene.player.boost_timer = 50;
    race_tick(0, 1, 0, 0, 0);
    CHECK(g_scene.player.boost_timer == 0, "braking cancels boost immediately");
  }

  /* Verify Grand Tour Stage 1 completion enters STATE_STAGE_DONE break cleanly */
  {
    race_init_stage(BIOME_EMERALD, MODE_TOUR, CAR_CLASS_GTR, 1);
    g_countdown = 0;
    g_state = STATE_RACE;
    g_scene.player.z = g_seg_count * SEG_LEN - 50;
    g_scene.player.speed = 24000;
    g_scene.player.fork_choice = 1; /* Pick Right fork -> Red Rock Canyon */
    race_tick(1, 0, 0, 0, 0);
    CHECK(g_state == STATE_STAGE_DONE, "Grand Tour Stage 1 enters STATE_STAGE_DONE intermission");
    CHECK(g_next_biome == BIOME_CANYON, "Stage Clear remembers chosen Y-fork biome");
    race_start_next_stage();
    CHECK(g_state == STATE_COUNTDOWN && g_biome == BIOME_CANYON && g_stage_num == 2,
          "race_start_next_stage transitions cleanly to Stage 2 countdown");
  }

  /* Autopilot run + 3-band vs 1-band pixel parity test across all 6 biomes */
  for (b = 0; b < NUM_BIOMES; ++b) {
    int y0 = 0, y1 = 108, y2 = 174, y3 = VIEW_H;
    int diff = 0, i;
    race_init_stage(b, MODE_TOUR, b % 3, 1);
    g_countdown = 0;
    g_state = STATE_RACE;
    for (t = 0; t < 150; ++t) {
      int a, br, st, dr, ni;
      autopilot_compute(&a, &br, &st, &dr, &ni);
      race_tick(a, br, st, dr, ni);
    }
    /* For Neon, position right at a tunnel entrance! */
    if (b == BIOME_NEON) {
      for (i = 10; i < g_seg_count - 10; ++i) {
        if ((g_segs[i].flags & SEG_F_TUNNEL) && !(g_segs[i - 1].flags & SEG_F_TUNNEL)) {
          g_scene.player.z = (i - 3) * SEG_LEN;
          g_scene.player.x = 0;
          g_scene.player.speed = 29000;
          g_scene.player.boost_timer = 20;
          break;
        }
      }
    }
    /* For Canyon, position approaching the Y-fork! */
    if (b == BIOME_CANYON) {
      for (i = 20; i < g_seg_count - 20; ++i) {
        if (g_segs[i].fork_gap > 0) {
          g_scene.player.z = (i - 12) * SEG_LEN;
          g_scene.player.x = -200;
          g_scene.player.speed = 27000;
          break;
        }
      }
    }
    render_prepare_scene();
    memset(fb_single, 0, sizeof(fb_single));
    memset(fb_banded, 0, sizeof(fb_banded));
    render_band(&g_scene, fb_single, 0, VIEW_H);
    render_band(&g_scene, fb_banded, y0, y1);
    render_band(&g_scene, fb_banded, y1, y2);
    render_band(&g_scene, fb_banded, y2, y3);
    int first_diff_y = -1;
    for (i = 0; i < VIEW_W * VIEW_H; ++i) {
      if (fb_single[i] != fb_banded[i]) {
        if (first_diff_y < 0) first_diff_y = i / VIEW_W;
        diff++;
      }
    }
    if (diff > 0) printf("    [DEBUG] Biome %d diff=%d first_y=%d\n", b, diff, first_diff_y);
    CHECK(diff == 0, "3-band parallel render is pixel-identical to 1-band render");
    render_overlays(&g_scene, fb_single);

    /* Sanity check: frame is visually rich (not blank/monochrome) */
    int non_black = 0;
    for (i = 0; i < VIEW_W * VIEW_H; ++i) if (fb_single[i] != 0) non_black++;
    CHECK(non_black > VIEW_W * VIEW_H * 7 / 10, "rendered frame has rich non-black pixels");

    if (dump_dir) {
      char fname[64];
      snprintf(fname, sizeof(fname), "biome_%d", b);
      dump_ppm(dump_dir, fname, fb_single);
    }
  }
  printf("  3D Renderer OK: 6 biomes verified, 0 pixel diffs between 1-band and 3-band!\n");

  /* 4. Garage 3D Turntable parity + preview dump for all 3 supercars */
  for (b = 0; b < 3; ++b) {
    int diff = 0, i;
    g_state = STATE_GARAGE;
    g_garage_car = b;
    g_scene.garage_car = b;
    g_scene.garage_angle = 135 + b * 240;
    g_scene.frame = 42;
    memset(fb_single, 0, sizeof(fb_single));
    memset(fb_banded, 0, sizeof(fb_banded));
    render_garage_band(&g_scene, fb_single, 0, VIEW_H);
    render_garage_band(&g_scene, fb_banded, 0, 108);
    render_garage_band(&g_scene, fb_banded, 108, 174);
    render_garage_band(&g_scene, fb_banded, 174, VIEW_H);
    int first_diff_y = -1;
    for (i = 0; i < VIEW_W * VIEW_H; ++i) {
      if (fb_single[i] != fb_banded[i]) {
        if (first_diff_y < 0) first_diff_y = i / VIEW_W;
        diff++;
      }
    }
    if (diff > 0) printf("    [DEBUG] Biome %d diff=%d first_y=%d\n", b, diff, first_diff_y);
    CHECK(diff == 0, "Garage 3-band render matches 1-band render");
    if (dump_dir) {
      char fname[64];
      snprintf(fname, sizeof(fname), "garage_%d", b);
      dump_ppm(dump_dir, fname, fb_single);
    }
  }
  printf("  3D Garage Showcase OK: 3 supercar models verified!\n");

  /* 5. Records submission & ranking */
  records_load();
  int rank = records_submit_score(125000, MODE_TOUR, CAR_CLASS_GTR, BIOME_STARLIGHT, 4);
  CHECK(rank == 0, "new high score takes rank #1");
  CHECK(g_save.scores[0].score == 125000, "high score stored");

  /* 6. 25 kHz PCM Audio DSP + Tracker + Tunnel Reverb verification */
  {
    FILE* mf = fopen("music.dat", "rb");
    unsigned char* bank = NULL;
    size_t sz = 0;
    if (mf) {
      fseek(mf, 0, SEEK_END);
      sz = (size_t)ftell(mf);
      fseek(mf, 0, SEEK_SET);
      bank = (unsigned char*)malloc(sz);
      if (bank && fread(bank, 1, sz, mf) != sz) {
        free(bank);
        bank = NULL;
      }
      fclose(mf);
    }
    CHECK(bank != NULL && sz > 60000, "music.dat loads cleanly");
    audio_host_init(bank);
    audio_set_song(0);
    audio_update_engine(6800, 26000, 4, 2, 1, 0, 0, 1);
    audio_play_sfx(SFX_BOOST);

    short pcm[25000];
    int pos = 0;
    while (pos < 25000) {
      int chunk = 256;
      if (pos + chunk > 25000) chunk = 25000 - pos;
      if (pos == 12544) {
        audio_update_engine(7400, 30000, 5, 3, 1, 0, 1, 1);
        audio_play_sfx(SFX_NEAR_MISS);
      }
      audio_render_chunk(pcm + pos, chunk);
      pos += chunk;
    }
    double sum_sq = 0.0;
    int peak = 0, clipped = 0;
    for (pos = 0; pos < 25000; ++pos) {
      int v = pcm[pos];
      if (abs(v) > peak) peak = abs(v);
      if (v >= 32767 || v <= -32768) clipped++;
      sum_sq += (double)v * (double)v;
    }
    double rms = sqrt(sum_sq / 25000.0);
    printf("  Audio 25kHz PCM OK: RMS=%.1f, peak=%d, clipped=%d/25000\n", rms, peak, clipped);
    CHECK(rms > 800.0, "audio has strong audible RMS");
    CHECK(peak > 3000 && clipped < 250, "audio has strong dynamics without excessive clipping");
    free(bank);
  }

  if (g_failures == 0) {
    printf("***PASS overdrive host verification\n");
    return 0;
  } else {
    fprintf(stderr, "***FAIL overdrive host verification (%d failures)\n", g_failures);
    return 1;
  }
}
