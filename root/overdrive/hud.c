/*
 * OVERDRIVE 640x480 Tile Layer & Hardware Sprite HUD, Menus & Garage UI.
 *
 * Uses tile scale 0 (80x60 grid of 8x8 tiles, docs/mem_map.md) composited
 * transparently over the 320x236 3D pixel viewport. Tile row 59 (bottom 8
 * screen pixels) is always opaque to mask unmapped pixel rows 236..239.
 *
 * A local 80x60 shadow buffer diffs against g_tile_fb so only changed cells
 * touch MMIO, preventing flicker and saving thousands of bus writes per frame.
 */

#include "overdrive.h"

#ifndef HOST_TEST
#include "../crt/sys.h"
#endif

/* RGB332 tile color helpers (bits [7:5]=R, [4:2]=G, [1:0]=B; docs/mem_map.md) */
#define C_WHITE   0xFF
#define C_SILVER  0xDB
#define C_GRAY    0x6D
#define C_CYAN    0x1F
#define C_EMERALD 0x1D
#define C_GOLD    0xFC
#define C_ORANGE  0xF4
#define C_RED     0xE0
#define C_MAGENTA 0xE3
#define C_BLUE    0x13
#define C_LIME    0x7C

/* Custom tile indices matching tools/gen_assets.py */
#define T_CLEAR   0
#define T_DARK    1
#define T_CARBON  2
#define T_DITHER  3
#define T_BAR0    4   /* 4..11 = 1..8 px bar fill */
#define T_BOX_TL  12
#define T_BOX_T   13
#define T_BOX_TR  14
#define T_BOX_L   15
#define T_BOX_R   16
#define T_BOX_BL  17
#define T_BOX_B   18
#define T_BOX_BR  19
#define T_CHECKER 20
#define T_NOTE    21
#define T_TROPHY  22
#define T_SOLID   23
#define T_BOLT      24
#define T_CHROME    25
#define T_SLOT      28
#define T_NOTE_TR   29
#define T_BOLT_TR   30
#define FONT_BG_OFF 96

static const char* g_radio_names[5] = {
  "104.5 EMERALD SUN",
  "107.9 NEON EXPRESS",
  "98.3 CANYON RUN",
  "101.1 MIDNIGHT",
  "109.7 STARLIGHT"
};

static const char* g_rank_str[8] = {
  "1ST", "2ND", "3RD", "4TH", "5TH", "6TH", "7TH", "8TH"
};

/* Shadow grid (80x60) & previous flushed grid for fast dirty-row diff-blit. */
/* 4-byte aligned backing so 32-bit word clear/diff never faults on Dioptase. */
static unsigned int g_tgrid_w[2400];
static unsigned int g_tprev_w[2400];
#define g_tgrid ((unsigned short*)g_tgrid_w)
#define g_tprev ((unsigned short*)g_tprev_w)
static unsigned char g_row_cur[TILE_H];
static unsigned char g_row_prev[TILE_H];
static int g_hud_inited = 0;

static void t_put(int x, int y, int tile, unsigned char col) {
  if (x < 0 || x >= TILE_W || y < 0 || y >= TILE_H) return;
  if (tile >= 32 && tile < 127) tile += FONT_BG_OFF;
  g_tgrid[y * TILE_W + x] = (unsigned short)((tile & 0xFF) | ((int)col << 8));
  g_row_cur[y] = 1;
}

static void t_str(int x, int y, const char* s, unsigned char col) {
  unsigned short* row;
  int attr;
  if (y < 0 || y >= TILE_H) return;
  row = g_tgrid + y * TILE_W;
  attr = (int)col << 8;
  g_row_cur[y] = 1;
  while (*s && x < TILE_W) {
    unsigned char ch = (unsigned char)*s++;
    if (x >= 0 && ch >= 32 && ch < 127) {
      row[x] = (unsigned short)(((int)ch + FONT_BG_OFF) | attr);
    }
    x++;
  }
}

static void t_str_center(int y, const char* s, unsigned char col) {
  int len = 0;
  while (s[len]) len++;
  t_str((TILE_W - len) >> 1, y, s, col);
}

static void t_int(int x, int y, int val, int pad_digits, unsigned char col) {
  char buf[16];
  int n = 0, neg = 0, i;
  if (val < 0) { neg = 1; val = -val; }
  if (val == 0) {
    buf[n++] = '0';
  } else {
    while (val > 0 && n < 12) {
      buf[n++] = (char)('0' + (val % 10));
      val /= 10;
    }
  }
  while (n < pad_digits && n < 12) buf[n++] = '0';
  if (neg && n < 14) buf[n++] = '-';
  for (i = n - 1; i >= 0; --i) {
    t_put(x++, y, (unsigned char)buf[i], col);
  }
}

/* Format 60Hz ticks as M:SS.T (e.g. 0:46.8) */
static void t_put_tr(int x, int y, int tile, unsigned char col) {
  if (x < 0 || x >= TILE_W || y < 0 || y >= TILE_H) return;
  g_tgrid[y * TILE_W + x] = (unsigned short)((tile & 0xFF) | ((int)col << 8));
  g_row_cur[y] = 1;
}

static void t_str_tr(int x, int y, const char* s, unsigned char col) {
  unsigned short* row;
  int attr;
  if (y < 0 || y >= TILE_H) return;
  row = g_tgrid + y * TILE_W;
  attr = (int)col << 8;
  g_row_cur[y] = 1;
  while (*s && x < TILE_W) {
    unsigned char ch = (unsigned char)*s++;
    if (x >= 0 && ch >= 32 && ch < 127) {
      row[x] = (unsigned short)((int)ch | attr);
    }
    x++;
  }
}

static void t_str_center_tr(int y, const char* s, unsigned char col) {
  int len = 0;
  while (s[len]) len++;
  t_str_tr((TILE_W - len) >> 1, y, s, col);
}

static void t_int_tr(int x, int y, int val, int pad_digits, unsigned char col) {
  char buf[16];
  int n = 0, neg = 0, i;
  if (val < 0) { neg = 1; val = -val; }
  if (val == 0) {
    buf[n++] = '0';
  } else {
    while (val > 0 && n < 12) {
      buf[n++] = (char)('0' + (val % 10));
      val /= 10;
    }
  }
  while (n < pad_digits && n < 12) buf[n++] = '0';
  if (neg && n < 14) buf[n++] = '-';
  for (i = n - 1; i >= 0; --i) {
    t_put_tr(x++, y, (unsigned char)buf[i], col);
  }
}

static void t_time(int x, int y, int ticks, unsigned char col) {
  int tenths = (ticks * 10) / 60;
  int mins = tenths / 600;
  int secs = (tenths / 10) % 60;
  int t = tenths % 10;
  t_int(x, y, mins, 1, col);
  t_put(x + 1, y, ':', col);
  t_int(x + 2, y, secs, 2, col);
  t_put(x + 4, y, '.', col);
  t_int(x + 5, y, t, 1, col);
}

static void t_time_tr(int x, int y, int ticks, unsigned char col) {
  int tenths = (ticks * 10) / 60;
  int mins = tenths / 600;
  int secs = (tenths / 10) % 60;
  int t = tenths % 10;
  t_int_tr(x, y, mins, 1, col);
  t_put_tr(x + 1, y, ':', col);
  t_int_tr(x + 2, y, secs, 2, col);
  t_put_tr(x + 4, y, '.', col);
  t_int_tr(x + 5, y, t, 1, col);
}

/* Draw a sleek tech-bordered panel filled with crisp solid dark navy backing. */
static void t_box(int x0, int y0, int w, int h, unsigned char border_col, int dither) {
  int x, y;
  int fill_t = T_DARK;
  (void)dither;
  t_put(x0, y0, T_BOX_TL, border_col);
  t_put(x0 + w - 1, y0, T_BOX_TR, border_col);
  t_put(x0, y0 + h - 1, T_BOX_BL, border_col);
  t_put(x0 + w - 1, y0 + h - 1, T_BOX_BR, border_col);
  for (x = x0 + 1; x < x0 + w - 1; ++x) {
    t_put(x, y0, T_BOX_T, border_col);
    t_put(x, y0 + h - 1, T_BOX_B, border_col);
  }
  for (y = y0 + 1; y < y0 + h - 1; ++y) {
    t_put(x0, y, T_BOX_L, border_col);
    t_put(x0 + w - 1, y, T_BOX_R, border_col);
    for (x = x0 + 1; x < x0 + w - 1; ++x) {
      t_put(x, y, fill_t, 0);
    }
  }
}

/* Draw a smooth pixel-granular horizontal bar gauge of width `tiles` (val in 0..max). */
static void t_bar(int x, int y, int tiles, int val, int max_val, unsigned char col) {
  int total_px = tiles * 8;
  int filled = (max_val > 0) ? (clamp_i(val, 0, max_val) * total_px) / max_val : 0;
  int i;
  for (i = 0; i < tiles; ++i) {
    int rem = filled - i * 8;
    if (rem <= 0) {
      t_put(x + i, y, T_SLOT, 0);
    } else if (rem >= 8) {
      t_put(x + i, y, T_BAR0 + 7, col);
    } else {
      t_put(x + i, y, T_BAR0 + rem - 1, col);
    }
  }
}

/* Upload all 256 custom tiles and 8 hardware sprites into VGA MMIO at startup. */
void hud_init_tiles_and_sprites(void) {
  int i;
  for (i = 0; i < TILE_W * TILE_H; ++i) {
    g_tgrid[i] = 0;
    g_tprev[i] = 0xFFFF; /* Force initial flush */
  }
  for (i = 0; i < TILE_H; ++i) {
    g_row_cur[i] = 1;
    g_row_prev[i] = 1;
  }
#ifndef HOST_TEST
  if (g_tilemap != NULL) {
    for (i = 0; i < 256 * 64; ++i) {
      g_tilemap[i] = (short)g_tile_gfx[i];
    }
  }
  if (g_spritemap != NULL) {
    for (i = 0; i < NUM_HW_SPRITES * 1024; ++i) {
      g_spritemap[i] = (short)g_hw_sprites[i];
    }
  }
  set_tile_scale(0);   /* 80x60 crisp 8x8 tile grid (640x480) */
  set_hscroll(0);
  set_vscroll(0);
  set_pixel_scale(0);  /* 320x240 pixel layer at 2x = 640x480 */
  hud_hide_all_sprites();
#endif
  g_hud_inited = 1;
}

#ifndef HOST_TEST
static int g_sp_x[16];
static int g_sp_y[16];
static int g_sp_sc[16];
static int g_sp_cache_inited = 0;

static void hud_set_sprite(int s, int x, int y, int sc) {
  if (!g_sp_cache_inited || g_sp_sc[s] != sc) {
    set_sprite_scale(s, sc);
    g_sp_sc[s] = sc;
  }
  if (!g_sp_cache_inited || g_sp_x[s] != x || g_sp_y[s] != y) {
    set_sprite_coords(s, x, y);
    g_sp_x[s] = x;
    g_sp_y[s] = y;
  }
}
#endif

void hud_hide_all_sprites(void) {
#ifndef HOST_TEST
  int s;
  for (s = 0; s < 16; ++s) {
    hud_set_sprite(s, 700, 520, 0);
  }
  g_sp_cache_inited = 1;
#endif
}

void hud_clear(void) {
  int y, x;
  for (y = 0; y < TILE_H - 1; ++y) {
    if (g_row_prev[y] || g_row_cur[y]) {
      unsigned int* row32 = (unsigned int*)(g_tgrid + y * TILE_W);
      for (x = 0; x < (TILE_W >> 1); ++x) row32[x] = 0;
    }
    g_row_cur[y] = 0;
  }
  /* Always keep bottom row 59 opaque carbon bar to mask pixel rows 236..239! */
  if (g_row_prev[TILE_H - 1] || g_row_cur[TILE_H - 1]) {
    unsigned int pack = (unsigned int)T_CARBON | ((unsigned int)T_CARBON << 16);
    unsigned int* row32 = (unsigned int*)(g_tgrid + (TILE_H - 1) * TILE_W);
    for (x = 0; x < (TILE_W >> 1); ++x) row32[x] = pack;
  }
  g_row_cur[TILE_H - 1] = 1;
}

static void hud_flush(void) {
  int y;
#ifndef HOST_TEST
  if (g_tile_fb != NULL) {
    for (y = 0; y < TILE_H; ++y) {
      if (g_row_cur[y] || g_row_prev[y]) {
        int base = y * TILE_W;
        unsigned int* cur32 = (unsigned int*)(g_tgrid + base);
        unsigned int* prev32 = (unsigned int*)(g_tprev + base);
        int w;
        for (w = 0; w < (TILE_W >> 1); ++w) {
          if (cur32[w] != prev32[w]) {
            int idx = base + (w << 1);
            g_tile_fb[idx] = (short)g_tgrid[idx];
            g_tile_fb[idx + 1] = (short)g_tgrid[idx + 1];
            prev32[w] = cur32[w];
          }
        }
      }
      g_row_prev[y] = g_row_cur[y];
    }
    return;
  }
#endif
  for (y = 0; y < TILE_H; ++y) g_row_prev[y] = g_row_cur[y];
}

/* Bold metallic arcade block banner for "OVERDRIVE" across rows y..y+4! */
static void draw_overdrive_logo(int y) {
  static const char* logo[5] = {
    " ###  #   # ##### ####  ####  ####  ### #   # #####",
    "#   # #   # #     #   # #   # #   #  #  #   # #    ",
    "#   # #   # ####  ####  #   # ####   #  #   # #### ",
    "#   #  # #  #     #  #  #   # #  #   #   # #  #    ",
    " ###    #   ##### #   # ####  #   # ###   #   #####"
  };
  int r, c;
  int ox = (TILE_W - 51) >> 1;
  for (r = 0; r < 5; ++r) {
    const char* line = logo[r];
    for (c = 0; line[c]; ++c) {
      if (line[c] == '#') {
        t_put(ox + c, y + r, T_CHROME, 0);
      }
    }
  }
}

/* ---- Screen 1: Title Screen (retained static tile layer over live 3D attract race!) ---- */
static int g_title_last_sel = -1;
static int g_title_last_biome = -1;
static int g_title_last_fps = -1;

static void draw_title_hud(int full_redraw) {
  static const char* items[6] = {
    "GRAND TOUR      BRANCHING GP",
    "CHAMPIONSHIP    8-CAR CUP",
    "TIME ATTACK     3D GHOST",
    "AI SHOWCASE     AUTOPILOT",
    "DRIFT MANUAL    CONTROLS",
    "EXIT TO SHELL"
  };
  static const char* car_short[3] = { "GT-R", "F1", "RS" };
  int i;

  if (full_redraw) {
    /* Bold chrome-gold OVERDRIVE logo floating cleanly over the open sunlit sky */
    draw_overdrive_logo(2);
    t_str_center(8, "  3D ARCADE DRIFT GP   *   CREATED BY GEMINI-4-NEON  ", C_GOLD);

    /* Compact Mode Selector on upper-left sky, leaving entire center & lower highway wide open! */
    t_box(2, 11, 35, 15, C_CYAN, 0);
    t_str(12, 12, "- SELECT MODE -", C_WHITE);

    /* Compact Hall of Fame on upper-right sky with generous safe right margin (x=52..78) */
    t_box(52, 11, 26, 11, C_MAGENTA, 0);
    t_put(54, 12, T_TROPHY, C_GOLD);
    t_str(56, 12, "HALL OF FAME", C_GOLD);
    for (i = 0; i < 3; ++i) {
      int ry = 14 + i * 2;
      t_int(54, ry, i + 1, 1, C_CYAN);
      t_put(55, ry, '.', C_CYAN);
      t_str(57, ry, g_save.scores[i].tag, C_WHITE);
      t_int(62, ry, g_save.scores[i].score, 6, C_GOLD);
      t_str(70, ry, car_short[g_save.scores[i].car_class % 3], C_EMERALD);
    }
    t_str(54, 20, "LIVE:", C_GRAY);

    /* Clean bottom hint bar with safe margins */
    t_str(2, 59, "[UP/DN] MODE  [ENTER] START  [R] RADIO  [M] MUTE  [Q] QUIT", C_CYAN);
    t_str(75, 59, "FPS", C_SILVER);
    hud_hide_all_sprites();
    g_title_last_sel = -1;
    g_title_last_biome = -1;
    g_title_last_fps = -1;
  }

  if (g_menu_sel != g_title_last_sel) {
    g_title_last_sel = g_menu_sel;
    for (i = 0; i < 6; ++i) {
      int ry = 14 + i * 2;
      int sel = (g_menu_sel == i);
      if (sel) {
        t_put(4, ry, '>', C_GOLD);
        t_put(5, ry, '>', C_CYAN);
        t_str(7, ry, items[i], C_GOLD);
      } else {
        t_put(4, ry, T_DARK, 0);
        t_put(5, ry, T_DARK, 0);
        t_str(7, ry, items[i], C_SILVER);
      }
    }
  }

  if (g_biome != g_title_last_biome) {
    g_title_last_biome = g_biome;
    t_str(60, 20, "                 ", C_EMERALD);
    t_str(60, 20, g_biomes[g_biome].name, C_EMERALD);
  }

  if (g_fps != g_title_last_fps) {
    g_title_last_fps = g_fps;
    t_int(72, 59, g_fps, 2, C_EMERALD);
  }
}

/* ---- Screen 2: Spinning 3D Supercar Garage & Track Select ---- */
static void draw_garage_hud(void) {
  const struct CarSpec* sp = &g_car_specs[g_garage_car % 3];
  const char* mode_lbl = (g_mode == MODE_TOUR) ? "GRAND TOUR  *  3-TIER BRANCHING HIGHWAY" :
                         (g_mode == MODE_GP ? "CHAMPIONSHIP GP  *  8-CAR ARCADE CUP" : "TIME ATTACK  *  RACE YOUR 3D GHOST");

  /* Clean floating showroom header over the synthwave sunset sky */
  t_str_center_tr(2, "OVERDRIVE GARAGE  *  CHOOSE YOUR SUPERCAR", C_GOLD);
  t_str_center_tr(4, mode_lbl, C_CYAN);

  /* Crisp car-switch arrows flanking the turntable cleanly below horizon */
  t_str(3, 30, " << [A] ", C_CYAN);
  t_str(69, 30, " [D] >> ", C_CYAN);

  /* Vehicle Stats & Track Selector Card cleanly BELOW the turntable pedestal (y=43..57)! */
  t_box(10, 43, 60, 14, C_CYAN, 0);
  t_str(13, 44, "*** ", C_CYAN);
  t_str(17, 44, sp->name, C_GOLD);
  t_str(28, 44, " ***  ", C_CYAN);
  t_str(35, 44, sp->tagline, C_SILVER);

  t_str(13, 46, "TOP SPEED", C_CYAN);
  t_bar(24, 46, 12, sp->max_speed - 24500, 6500, C_ORANGE);
  t_str(40, 46, "ACCEL", C_CYAN);
  t_bar(48, 46, 12, sp->accel - 125, 45, C_EMERALD);

  t_str(13, 48, "CORNERING", C_CYAN);
  t_bar(24, 48, 12, sp->grip - 90, 35, C_CYAN);
  t_str(40, 48, "DRIFT", C_CYAN);
  t_bar(48, 48, 12, sp->drift_charge - 80, 55, C_MAGENTA);

  if (g_mode == MODE_TOUR) {
    t_str(13, 51, "ROUTE: EMERALD COAST -> NEON / CANYON -> FINALE", C_GOLD);
  } else {
    t_str(13, 51, "STAGE [W/S]:", C_GOLD);
    t_str(26, 51, g_biomes[g_track_sel].name, C_WHITE);
    t_str(44, 51, g_biomes[g_track_sel].subtitle, C_CYAN);
    if (g_mode == MODE_TIME_ATTACK) {
      if (g_save.best_time_ticks[g_track_sel] > 0) {
        t_str(13, 53, "BEST:", C_EMERALD);
        t_time(19, 53, g_save.best_time_ticks[g_track_sel], C_GOLD);
        t_str(28, 53, "(3D HOLOGRAM GHOST READY)", C_CYAN);
      } else {
        t_str(13, 53, "SET A TIME TO RECORD YOUR 3D HOLOGRAM GHOST!", C_SILVER);
      }
    }
  }
  t_str_center(55, ">>> PRESS [ENTER] TO LAUNCH RACE! <<<", C_GOLD);

  t_str(2, 59, "[A/D] CAR  [W/S] STAGE  [ENTER] RACE  [Q] BACK   BY GEMINI-4-NEON", C_CYAN);
  t_int(72, 59, g_fps, 2, C_EMERALD);
  t_str(75, 59, "FPS", C_SILVER);
  hud_hide_all_sprites();
}

/* ---- Screen 3: Sleek Dark-Backed Compact Arcade Race HUD (Zero Particle Bleed!) ---- */
static void draw_race_hud(void) {
  struct PlayerCar* pl = &g_scene.player;
  int kmh = pl->speed / 100;
  int seg_idx = (g_seg_count > 0) ? ((pl->z / SEG_LEN) % g_seg_count) : 0;

  /* Top-Left: Crisp dark-backed Position, Stage/Lap, Biome & Score (100% weather-proof!) */
  if (g_mode == MODE_TIME_ATTACK) {
    t_str(1, 1, " TIME ", C_CYAN);
    t_time(7, 1, g_race_ticks, C_GOLD);
    t_put(13, 1, ' ', C_SILVER);
  } else {
    t_str(1, 1, " POS ", C_SILVER);
    t_str(6, 1, g_rank_str[clamp_i(g_position - 1, 0, 7)], g_position == 1 ? C_GOLD : C_WHITE);
    t_put(9, 1, '/', C_SILVER);
    t_int(10, 1, g_total_cars, 1, C_SILVER);
    if (g_mode == MODE_GP) {
      t_str(11, 1, "  LAP ", C_SILVER);
      t_int(17, 1, g_lap, 1, C_GOLD);
      t_put(18, 1, '/', C_SILVER);
      t_int(19, 1, g_total_laps, 1, C_SILVER);
      t_put(20, 1, ' ', C_SILVER);
    } else {
      t_str(11, 1, "  STG ", C_SILVER);
      t_int(17, 1, g_stage_num, 1, C_GOLD);
      t_str(18, 1, "/3 ", C_SILVER);
    }
  }
  t_str(1, 2, " SCORE ", C_SILVER);
  t_int(8, 2, g_score, 7, C_GOLD);
  t_put(15, 2, ' ', C_SILVER);
  t_put(1, 4, ' ', C_EMERALD);
  t_str(2, 4, g_biomes[g_biome].name, C_EMERALD);

  /* Top-Center (below chrome Rearview Mirror): Checkpoint Timer or quiet Demo tag */
  if (g_mode == MODE_TOUR) {
    int sec = g_time_left / 60;
    int tenth = ((g_time_left % 60) * 10) / 60;
    unsigned char tc = (sec < 10) ? ((g_race_ticks & 8) ? C_RED : C_GOLD) : C_GOLD;
    t_str(34, 8, " TIME ", C_CYAN);
    t_int(40, 8, sec, 2, tc);
    t_put(42, 8, '.', tc);
    t_int(43, 8, tenth, 1, tc);
    t_put(44, 8, ' ', tc);
  } else if (g_mode == MODE_DEMO) {
    t_str_center(8, " DEMO  [ENTER TO RACE] ", C_GOLD);
  }

  /* Live Y-Fork Choice Banner when approaching fork! */
  if (g_mode == MODE_TOUR && g_stage_num < 3 && g_seg_count > 160 && seg_idx > g_seg_count - 165) {
    unsigned char lc = (pl->fork_choice == 0) ? C_GOLD : C_SILVER;
    unsigned char rc = (pl->fork_choice == 1) ? C_GOLD : C_SILVER;
    t_box(16, 10, 48, 3, C_GOLD, 1);
    t_str(18, 11, "<< ", lc);
    t_str(21, 11, g_biomes[g_fork_left_biome].name, lc);
    t_str(39, 11, "|", C_WHITE);
    t_str(42, 11, g_biomes[g_fork_right_biome].name, rc);
    t_str(59, 11, " >>", rc);
  }

  /* Top-Right: Crisp dark-backed Course % above radar minimap & FPS below it */
  {
    int pct = (g_seg_count > 0) ? (seg_idx * 100) / g_seg_count : 0;
    t_str(68, 1, " DIST ", C_SILVER);
    t_int(74, 1, pct, 2, C_GOLD);
    t_str(76, 1, "% ", C_GOLD);
    t_bar(69, 2, 9, pct, 100, C_EMERALD);
  }
  t_put(70, 16, ' ', C_EMERALD);
  t_int(71, 16, g_fps, 2, C_EMERALD);
  t_str(73, 16, " FPS ", C_SILVER);

  /* Floating Bonus Popup cleanly at row 17 (clears sky sun/moon AND Y-fork banner!) */
  if (g_popup.timer > 0) {
    t_str_center(17, g_popup.text, g_popup.color);
  }

  /* Crisp flashing Hairpin Turn Warning Badges (exact tile coords for both Left & Right!) */
  if (g_state == STATE_RACE && g_seg_count > 0 && ((g_race_ticks >> 3) & 1)) {
    int look_c = 0;
    int k;
    for (k = 6; k < 24; ++k) {
      look_c += g_segs[(seg_idx + k) % g_seg_count].curve;
    }
    if (look_c > 680) {
      t_str(62, 18, " >>> TURN >>> ", C_GOLD);
    } else if (look_c < -680) {
      t_str(4, 18, " <<< TURN <<< ", C_GOLD);
    }
  }

  /* Bottom-Left: Sleek dark-backed FM Radio & active Drift/Slip gauge (DRFT/MAX! prioritized!) */
  t_put(1, 55, ' ', C_GOLD);
  t_put(2, 55, T_NOTE, C_GOLD);
  t_put(3, 55, ' ', C_CYAN);
  {
    const char* rname = g_muted ? "RADIO MUTED" : g_radio_names[g_radio_station % 5];
    t_str(4, 55, rname, C_CYAN);
  }
  if (pl->drift_dir != 0) {
    unsigned char dc = (pl->drift_tier >= 3) ? C_MAGENTA : (pl->drift_tier == 2 ? C_GOLD : C_CYAN);
    t_str(1, 57, pl->drift_tier >= 3 ? " MAX! " : " DRFT ", dc);
    t_bar(7, 57, 14, pl->drift_timer, 11500, dc);
  } else if (pl->slipstream > 15) {
    t_str(1, 57, " SLIP ", C_GOLD);
    t_bar(7, 57, 14, pl->slipstream, 100, C_CYAN);
  } else {
    t_put(1, 57, ' ', C_SILVER);
    t_str(2, 57, g_car_specs[pl->car_class].name, C_SILVER);
    if (pl->in_tunnel) t_str(14, 57, " [TUN] ", C_GOLD);
  }

  /* Bottom-Right: Spacious dark-backed Speedometer (row 53), RPM (row 55) & BST (row 57)! */
  t_put(58, 53, ' ', C_WHITE);
  if (kmh < 100) t_put(59, 53, ' ', C_WHITE);
  if (kmh < 10) t_put(60, 53, ' ', C_WHITE);
  t_int(kmh >= 100 ? 59 : (kmh >= 10 ? 60 : 61), 53, kmh, 1, kmh >= 280 ? C_GOLD : C_WHITE);
  t_str(62, 53, " KM/H ", C_CYAN);
  t_str(68, 53, " G", C_SILVER);
  t_int(70, 53, pl->gear, 1, C_GOLD);
  if (pl->boost_timer > 0) {
    t_put(71, 53, ' ', C_CYAN);
    t_put(72, 53, T_BOLT, C_CYAN);
    t_str(73, 53, "BOOST ", C_CYAN);
  } else {
    t_put(71, 53, ' ', C_SILVER);
  }

  t_str(58, 55, " RPM ", C_SILVER);
  {
    unsigned char rc = (pl->rpm > 8500) ? C_RED : (pl->rpm > 6500 ? C_GOLD : C_EMERALD);
    t_bar(63, 55, 15, pl->rpm - 2000, 7800, rc);
  }
  t_str(58, 57, " BST ", C_CYAN);
  t_bar(63, 57, 15, pl->nitro, 1000, pl->nitro >= 250 ? C_CYAN : C_GRAY);

  /* Bottom opaque telemetry bar (row 59) -- fits 100% cleanly within 80 columns! */
  t_str(1, 59, "[WASD] DRIVE  [SPC] DRIFT  [E] NITRO  [V] CAM  [R] RADIO  [N] MIRR  [P] PAUSE", C_SILVER);

  /* Keep hardware sprites parked offscreen (3-2-1-GO! & hairpin cues render natively!). */
  hud_hide_all_sprites();
}

/* ---- Screen 4: Pause, Results & Help Overlays ---- */
static void draw_pause_hud(void) {
  draw_race_hud();
  t_box(24, 20, 32, 15, C_GOLD, 0);
  t_str_center(22, "== PAUSED ==", C_GOLD);
  t_str_center(25, "[P / ENTER]  RESUME RACE", C_WHITE);
  t_str_center(27, "[R]          SWITCH FM RADIO", C_CYAN);
  t_str_center(29, "[V]          SWITCH CAMERA", C_CYAN);
  t_str_center(31, "[Q]          QUIT TO TITLE", C_ORANGE);
  hud_hide_all_sprites();
}

static void draw_results_hud(void) {
  int i;
  const char* grade = (g_position == 1 || g_score >= 18000) ? "S" : (g_position <= 3 ? "A" : "B");

  t_box(14, 10, 52, 34, C_GOLD, 0);
  t_put(17, 12, T_TROPHY, C_GOLD);
  t_put(62, 12, T_TROPHY, C_GOLD);
  if (g_mode == MODE_TOUR && g_time_left == 0) {
    t_str_center(12, "TIME OVER  *  RUN SUMMARY", C_RED);
  } else {
    t_str_center(12, "FINISH!!  *  OVERDRIVE PODIUM", C_GOLD);
  }

  t_str(18, 16, "MODE:", C_CYAN);
  t_str(30, 16, g_mode == MODE_TOUR ? "GRAND TOUR" : (g_mode == MODE_GP ? "CHAMPIONSHIP GP" : "TIME ATTACK"), C_WHITE);

  t_str(18, 18, "FINAL STAGE:", C_CYAN);
  t_str(32, 18, g_biomes[g_biome].name, C_EMERALD);

  t_str(18, 20, "RACE TIME:", C_CYAN);
  t_time(32, 20, g_race_ticks, C_GOLD);

  t_str(18, 22, "FINAL SCORE:", C_CYAN);
  t_int(32, 22, g_score, 7, C_GOLD);

  t_str(18, 24, "RANK / GRADE:", C_CYAN);
  t_str(32, 24, g_rank_str[clamp_i(g_position - 1, 0, 7)], C_WHITE);
  t_str(40, 24, "GRADE:", C_GRAY);
  t_str(47, 24, grade, C_MAGENTA);

  t_str(18, 26, "MAX DRIFT:", C_CYAN);
  t_int(32, 26, g_max_drift_score, 5, C_EMERALD);
  t_str(42, 26, "NEAR MISS:", C_CYAN);
  t_int(53, 26, g_near_misses, 2, C_GOLD);

  if (g_mode == MODE_TIME_ATTACK) {
    if (g_ta_new_pb) {
      t_str_center(29, "NEW PERSONAL BEST! 3D HOLOGRAM GHOST SAVED!", C_GOLD);
    } else {
      t_str_center(29, "TIME RECORDED  *  KEEP PUSHING FOR NEW PB!", C_SILVER);
    }
  }

  /* Hall of Fame */
  t_str_center(31, "- TOP RECORDS -", C_GOLD);
  for (i = 0; i < 4; ++i) {
    t_int(20, 33 + i, i + 1, 1, C_CYAN);
    t_put(21, 33 + i, '.', C_CYAN);
    t_str(23, 33 + i, g_save.scores[i].tag, C_WHITE);
    t_int(29, 33 + i, g_save.scores[i].score, 6, C_GOLD);
    t_str(39, 33 + i, g_car_specs[g_save.scores[i].car_class % 3].name, C_EMERALD);
  }

  t_str_center(40, "[ENTER] RACE AGAIN    [Q] TITLE SCREEN", C_GOLD);
  t_str(2, 59, "OVERDRIVE 3D ARCADE DRIFT GP  *  CREATED BY GEMINI-4-NEON", C_CYAN);
  hud_hide_all_sprites();
}

static void draw_stage_clear_hud(void) {
  int next_b = clamp_i(g_next_biome, 0, NUM_BIOMES - 1);
  int sec = g_stage_saved_time / 60;
  int tenth = ((g_stage_saved_time % 60) * 10) / 60;

  t_box(12, 12, 56, 30, C_GOLD, 0);
  t_put(15, 14, T_TROPHY, C_GOLD);
  t_put(64, 14, T_TROPHY, C_GOLD);
  t_str(29, 14, "STAGE ", C_GOLD);
  t_int(35, 14, g_stage_num, 1, C_WHITE);
  t_str(36, 14, " CLEAR!!", C_GOLD);

  t_str(16, 18, "COMPLETED:", C_CYAN);
  t_str(28, 18, g_biomes[g_biome].name, C_EMERALD);

  t_str(16, 20, "POSITION:", C_CYAN);
  t_str(28, 20, g_rank_str[clamp_i(g_position - 1, 0, 7)], C_WHITE);
  t_str(36, 20, "STAGE BONUS: +2500", C_GOLD);

  t_str(16, 22, "TOTAL SCORE:", C_CYAN);
  t_int(29, 22, g_score, 7, C_GOLD);

  t_str(16, 24, "TIME EXTEND:", C_CYAN);
  t_str(29, 24, "+32.0s  (CLOCK: ", C_EMERALD);
  t_int(45, 24, sec, 2, C_GOLD);
  t_put(47, 24, '.', C_GOLD);
  t_int(48, 24, tenth, 1, C_GOLD);
  t_str(49, 24, "s)", C_EMERALD);

  t_str_center(28, "--- NEXT GRAND TOUR STAGE ---", C_CYAN);
  t_str_center(30, g_biomes[next_b].name, C_GOLD);
  t_str_center(32, g_biomes[next_b].subtitle, C_SILVER);

  t_str_center(37, "[ENTER] START NEXT STAGE    [Q] TITLE", C_GOLD);
  t_str(2, 59, "TAKE A BREATHER!  PRESS [ENTER] WHEN READY FOR THE NEXT STAGE", C_CYAN);
  hud_hide_all_sprites();
}

static void draw_help_hud(void) {
  /* Box spans cols 6..73 (68 wide); inner text cols 8..71 (64 chars max!) */
  t_box(6, 7, 68, 44, C_CYAN, 0);
  t_str_center(9, "OVERDRIVE  *  DRIVING & DRIFT MANUAL", C_GOLD);
  t_str(9, 12, "DRIVING CONTROLS:", C_EMERALD);
  t_str(10, 14, "W / UP         ACCELERATE (REV ON GRID FOR LAUNCH BONUS)", C_WHITE);
  t_str(10, 16, "S / DOWN       BRAKE & CANCEL BOOST", C_WHITE);
  t_str(10, 18, "A / D / ARROWS STEER (DIRECT CONTROL DURING DRIFTS)", C_WHITE);
  t_str(10, 20, "SPACE / SHIFT  POWER DRIFT (HOLD IN TURNS, RELEASE=BOOST)", C_GOLD);
  t_str(10, 22, "E / X          FIRE MANUAL NITRO OVERDRIVE", C_MAGENTA);
  t_str(10, 24, "V / R / N / M  CAMERA / FM RADIO / MIRROR / MUTE", C_CYAN);

  t_str(9, 27, "PRO ARCADE TECHNIQUES:", C_EMERALD);
  t_str(10, 29, "* 3-TIER DRIFT: HOLD SPACE IN TURNS -> SPARKS CHARGE", C_SILVER);
  t_str(12, 31, "CYAN -> GOLD -> MAGENTA, RELEASE FOR TURBO SURGE!", C_GOLD);
  t_str(10, 33, "* SLIPSTREAM: DRAFT BEHIND RIVALS FOR SPEED & NITRO.", C_SILVER);
  t_str(10, 35, "* NEAR MISS: PASS RIVALS CLOSE AT SPEED FOR +250.", C_SILVER);
  t_str(10, 37, "* Y-FORKS: PICK LEFT OR RIGHT AT GRAND TOUR SPLITS", C_SILVER);
  t_str(12, 39, "TO CHOOSE YOUR NEXT 3D BIOME AT STAGE CLEAR!", C_CYAN);
  t_str(10, 41, "* 3D GHOST: TIME ATTACK SAVES YOUR HOLOGRAM RUN!", C_SILVER);

  t_str_center(47, "PRESS [ENTER] OR [Q] TO RETURN", C_GOLD);
  t_str(2, 59, "OVERDRIVE  *  CREATED BY GEMINI-4-NEON  *  DIOPTASE ISA-ARITH", C_CYAN);
  hud_hide_all_sprites();
}

static int g_hud_last_state = -1;
static int g_hud_toggle = 0;

void hud_draw_frame(void) {
  int state_changed;
  if (!g_hud_inited) return;
  state_changed = (g_hud_last_state != g_state);

  /* Retained Title Screen: only clear & rebuild static panels on state entry! */
  if (g_state == STATE_TITLE) {
    g_hud_last_state = g_state;
    if (state_changed) hud_clear();
    draw_title_hud(state_changed);
    hud_flush();
    return;
  }

  /* During racing, alternate-frame HUD updates (parity-safe at 30 FPS via g_hud_toggle!) */
  if (g_state == STATE_RACE && !state_changed) {
    g_hud_toggle ^= 1;
    if (g_hud_toggle) return;
  }

  g_hud_last_state = g_state;
  hud_clear();
  if (g_state == STATE_GARAGE) draw_garage_hud();
  else if (g_state == STATE_RACE || g_state == STATE_COUNTDOWN) draw_race_hud();
  else if (g_state == STATE_PAUSE) draw_pause_hud();
  else if (g_state == STATE_STAGE_DONE) draw_stage_clear_hud();
  else if (g_state == STATE_RESULTS) draw_results_hud();
  else if (g_state == STATE_HELP) draw_help_hud();
  hud_flush();
}
