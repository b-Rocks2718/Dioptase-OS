#include "ironclad.h"
#include "../crt/sys.h"
#include "../crt/string.h"

/*
 * Hi-res 640x480 tile HUD, gleaming IRONCLAD title emblem (signed by
 * gemini-4-carbon), 16 hardware 32x32 targeting/lock-on/waypoint sprites,
 * 320x32 armored cockpit dashboard with live rotating topographic radar,
 * and full-screen Satellite Tactical Map & 3D Armory overlays.
 */

#define TILE_FB_CELLS 4800      /* 80 * 60 */
#define DASH_WORDS 5120         /* (320 * 32) / 2 */
#define SPRITE_SHORTS 1024

static volatile short* s_pixel_fb;
static volatile short* s_tile_fb;
static volatile short* s_tilemap;
static volatile short* s_spritemap;

static unsigned short tile_want[TILE_FB_CELLS];
static unsigned short tile_shown[TILE_FB_CELLS];
static unsigned dash_words[DASH_WORDS];
static int last_reticle_weap = -1;

/* Pack 3-bit R, 3-bit G, 2-bit B into an RGB332 tile color byte. */
#define C332(r, g, b) ((((r) & 7) << 5) | (((g) & 7) << 2) | ((b) & 3))

#define COL_WHITE     C332(7, 7, 3)
#define COL_SILVER    C332(5, 5, 2)
#define COL_SLATE     C332(2, 3, 2)
#define COL_EMERALD   C332(1, 7, 2)
#define COL_CYAN      C332(2, 7, 3)
#define COL_GOLD      C332(7, 6, 1)
#define COL_AMBER     C332(7, 4, 0)
#define COL_CRIMSON   C332(7, 1, 1)
#define COL_COBALT    C332(2, 4, 3)
#define COL_DARK_PANEL C332(0, 1, 1)

/* Format signed integer `val` into `buf` and return `buf`. */
static char* fmt_int(char* buf, int val) {
  char tmp[16];
  int n = 0;
  bool neg = val < 0;
  unsigned u = neg ? (unsigned)(-val) : (unsigned)val;
  do {
    tmp[n++] = (char)('0' + (u % 10u));
    u /= 10u;
  } while (u != 0u);
  int p = 0;
  if (neg) buf[p++] = '-';
  while (n > 0) buf[p++] = tmp[--n];
  buf[p] = 0;
  return buf;
}

/* Begin a new frame of immediate-mode 80x60 tile overlay assembly. */
static void tiles_begin(void) {
  memset(tile_want, 0, sizeof(tile_want));
}

/* Place a single tile entry into `tile_want` (clipped to rows 0..57). */
static void tile_put(int col, int row, int idx, int color332) {
  if (col < 0 || col >= TILE_COLS || row < 0 || row >= 58) return;
  tile_want[row * TILE_COLS + col] = (unsigned short)((idx & 255) | ((color332 & 255) << 8));
}

/* Draw string `s` at 80x60 tile coordinates `(col, row)` in `color332`. */
static void tile_str(int col, int row, const char* s, int color332) {
  for (; *s != 0; ++s, ++col) {
    int c = (unsigned char)*s;
    if (c < 32 || c > 126) c = '?';
    if (c != ' ') tile_put(col, row, c, color332);
  }
}

/* Draw string `s` horizontally centered on 80-column `row`. */
static void tile_str_center(int row, const char* s, int color332) {
  int len = 0;
  while (s[len] != 0) ++len;
  tile_str((TILE_COLS - len) / 2, row, s, color332);
}

/* Draw a framed semi-opaque tactical UI window on the 80x60 tile layer. */
static void tile_panel(int x, int y, int w, int h, int border_col) {
  for (int ry = y; ry < y + h; ++ry) {
    for (int rx = x; rx < x + w; ++rx) {
      if (ry == y) {
        tile_put(rx, ry, TILE_IDX_PANEL_TOP, border_col);
      } else if (ry == y + h - 1) {
        tile_put(rx, ry, TILE_IDX_PANEL_BOT, border_col);
      } else if (rx == x) {
        tile_put(rx, ry, TILE_IDX_PANEL_L, border_col);
      } else if (rx == x + w - 1) {
        tile_put(rx, ry, TILE_IDX_PANEL_R, border_col);
      } else {
        tile_put(rx, ry, TILE_IDX_PANEL_BG, COL_DARK_PANEL);
      }
    }
  }
}

/* Draw a smooth pixel-accurate horizontal progress bar on the tile layer. */
static void tile_bar(int col, int row, int width_tiles, int val, int max_val, int col332) {
  if (max_val < 1) max_val = 1;
  if (val < 0) val = 0;
  if (val > max_val) val = max_val;
  int total_px = width_tiles * 8;
  int fill_px = (val * total_px) / max_val;
  for (int i = 0; i < width_tiles; ++i) {
    int rem = fill_px - i * 8;
    if (rem <= 0) {
      tile_put(col + i, row, TILE_IDX_BAR_BASE, COL_SLATE);
    } else if (rem >= 8) {
      tile_put(col + i, row, TILE_IDX_BAR_BASE + 7, col332);
    } else {
      tile_put(col + i, row, TILE_IDX_BAR_BASE + rem, col332);
    }
  }
}

/* Always paint rows 58..59 opaque so unmapped pixel rows 236..239 are covered. */
void hud_draw_bottom_trim(void) {
  for (int c = 0; c < TILE_COLS; ++c) {
    tile_want[58 * TILE_COLS + c] = (unsigned short)(TILE_IDX_PANEL_TOP | (COL_SLATE << 8));
    tile_want[59 * TILE_COLS + c] = (unsigned short)(TILE_IDX_BLACK | (COL_SLATE << 8));
  }
  const char* strip =
      "WASD:Drive  Mouse/QE:Aim  LMB:Vulcan  RMB/1-3:Heavy  Z/X/C/V/B:Scrap  Tab:Map  P:Pause";
  int len = 0;
  while (strip[len] != 0) ++len;
  int sc = (TILE_COLS - len) / 2;
  if (sc < 0) sc = 0;
  for (int i = 0; strip[i] != 0 && sc + i < TILE_COLS; ++i) {
    int ch = (unsigned char)strip[i];
    if (ch == ' ') {
      tile_want[59 * TILE_COLS + sc + i] = (unsigned short)TILE_IDX_BLACK;
    } else {
      int col = (ch == ':') ? COL_EMERALD : COL_SILVER;
      /* Use opaque-backed glyph look on row 59? Wait: ASCII tiles have transparent bg!
       * Row 58..59 cover pixel rows 232..239; pixel rows 232..235 ARE user-mapped!
       * Wait: row 59 is screen y=472..479 = pixel rows 236..239! If ASCII tile has
       * 0xF000 background, pixel rows 236..239 (which default to 0x0000 black in
       * hardware VRAM) show black underneath! Even better: keep row 59 solid
       * TILE_IDX_BLACK and put the hotkey legend on row 58 over pixel rows 232..235! */
      (void)col;
    }
  }
  /* Fill pixel rows 232..235 black once in hud_init, put hotkey strip on row 58,
   * and keep row 59 100% opaque TILE_IDX_BLACK! */
  for (int c = 0; c < TILE_COLS; ++c) {
    tile_want[58 * TILE_COLS + c] = (unsigned short)TILE_IDX_BLACK;
    tile_want[59 * TILE_COLS + c] = (unsigned short)(TILE_IDX_PANEL_BOT | (COL_EMERALD << 8));
  }
  for (int i = 0; strip[i] != 0 && sc + i < TILE_COLS; ++i) {
    int ch = (unsigned char)strip[i];
    if (ch != ' ') {
      int col = (ch >= 'A' && ch <= 'Z') ? COL_GOLD : COL_SILVER;
      tile_want[58 * TILE_COLS + sc + i] = (unsigned short)(ch | (col << 8));
    }
  }
}

/* Flush only modified entries from `tile_want` to MMIO `s_tile_fb`. */
static void tiles_flush(void) {
  hud_draw_bottom_trim();
  for (int i = 0; i < TILE_FB_CELLS; ++i) {
    unsigned short w = tile_want[i];
    if (w != tile_shown[i]) {
      s_tile_fb[i] = (short)w;
      tile_shown[i] = w;
    }
  }
}

/* ---- Hardware Sprite Shapes (32x32 0x0BGR, 0xF000 Transparent) ---- */

/* Paint weapon-specific 32x32 aiming reticle into hardware sprite `SPR_RETICLE`. */
static void build_reticle_sprite(int weap_id) {
  if (weap_id == last_reticle_weap) return;
  last_reticle_weap = weap_id;

  volatile short* dst = s_spritemap + SPR_RETICLE * SPRITE_SHORTS;
  unsigned short main_c = RGB12(3, 15, 11);
  unsigned short hi_c = RGB12(15, 15, 15);
  if (weap_id == HWEAP_MORTAR)  main_c = RGB12(15, 11, 2);
  if (weap_id == HWEAP_RAILGUN) main_c = RGB12(4, 15, 15);

  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      int dx = x - 16;
      int dy = y - 16;
      int ax = dx < 0 ? -dx : dx;
      int ay = dy < 0 ? -dy : dy;
      int r2 = dx * dx + dy * dy;
      unsigned short p = TILE_TRANSPARENT;

      if (dx == 0 && dy == 0) {
        p = hi_c;
      } else if (weap_id == HWEAP_MORTAR) {
        /* Ballistic mortar ring + range ticks */
        if ((r2 >= 110 && r2 <= 148) || (dx == 0 && ay >= 5 && ay <= 13) ||
            (dy == 0 && ax >= 5 && ax <= 13)) {
          p = main_c;
        } else if (r2 >= 96 && r2 <= 165) {
          p = 0x0000;
        }
      } else if (weap_id == HWEAP_RAILGUN) {
        /* Precision diamond railgun sight */
        int md = ax + ay;
        if (md == 12 || md == 13 || (dy == 0 && ax >= 4 && ax <= 10) ||
            (dx == 0 && ay >= 4 && ay <= 10)) {
          p = main_c;
        } else if (md == 11 || md == 14) {
          p = 0x0000;
        }
      } else {
        /* Swarm / Vulcan corner brackets + crosshair */
        bool corner = (ax >= 8 && ax <= 13 && (ay == 8 || ay == 13)) ||
                      (ay >= 8 && ay <= 13 && (ax == 8 || ax == 13));
        bool cross = (dx == 0 && ay >= 3 && ay <= 6) || (dy == 0 && ax >= 3 && ax <= 6);
        if (corner || cross) p = main_c;
      }
      dst[y * 32 + x] = (short)p;
    }
  }
}

/* Build auxiliary HUD sprites (lead pip, 4 lock brackets, waypoint, warning). */
static void build_hud_sprites(void) {
  /* SPR_LEAD_PIP (14): glowing cyan-white ballistic intercept circle */
  volatile short* sp = s_spritemap + SPR_LEAD_PIP * SPRITE_SHORTS;
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      int dx = x - 16, dy = y - 16;
      int r2 = dx * dx + dy * dy;
      unsigned short p = TILE_TRANSPARENT;
      if (r2 >= 24 && r2 <= 42) p = RGB12(5, 15, 15);
      else if (r2 <= 2) p = RGB12(15, 15, 15);
      sp[y * 32 + x] = (short)p;
    }
  }

  /* SPR_LOCK0..3 (10..13): crimson-gold missile lock-on diamond brackets */
  for (int k = 0; k < 4; ++k) {
    sp = s_spritemap + (SPR_LOCK0 + k) * SPRITE_SHORTS;
    for (int y = 0; y < 32; ++y) {
      for (int x = 0; x < 32; ++x) {
        int ax = (x - 16) < 0 ? -(x - 16) : (x - 16);
        int ay = (y - 16) < 0 ? -(y - 16) : (y - 16);
        unsigned short p = TILE_TRANSPARENT;
        if ((ax == 12 && ay >= 6 && ay <= 12) || (ay == 12 && ax >= 6 && ax <= 12)) {
          p = RGB12(15, 4, 3);
        } else if (ax + ay == 9) {
          p = RGB12(15, 13, 2);
        }
        sp[y * 32 + x] = (short)p;
      }
    }
  }

  /* SPR_WAYPOINT (8): pulsing gold/emerald objective diamond */
  sp = s_spritemap + SPR_WAYPOINT * SPRITE_SHORTS;
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      int ax = (x - 16) < 0 ? -(x - 16) : (x - 16);
      int ay = (y - 16) < 0 ? -(y - 16) : (y - 16);
      int md = ax + ay;
      unsigned short p = TILE_TRANSPARENT;
      if (md == 10 || md == 11) p = RGB12(15, 13, 3);
      else if (md == 5) p = RGB12(4, 15, 10);
      else if (md == 12) p = 0x0000;
      sp[y * 32 + x] = (short)p;
    }
  }

  /* SPR_WARN (9): crimson hazard triangle */
  sp = s_spritemap + SPR_WARN * SPRITE_SHORTS;
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 32; ++x) {
      int ax = (x - 16) < 0 ? -(x - 16) : (x - 16);
      unsigned short p = TILE_TRANSPARENT;
      if (y >= 6 && y <= 26) {
        int half = (y - 6) >> 1;
        if (ax == half || y == 26 && ax <= half) p = RGB12(15, 3, 3);
        else if (ax == 0 && y >= 12 && y <= 20) p = RGB12(15, 15, 4);
      }
      sp[y * 32 + x] = (short)p;
    }
  }
}

/* Position a 32x32 hardware sprite safely within unsigned coordinate bounds. */
static void place_sprite_centered(int spr, int cx, int cy) {
  int x = cx - 16;
  int y = cy - 16;
  if (x < 0) x = 0;
  if (x > SCREEN_W - 32) x = SCREEN_W - 32;
  if (y < 0) y = 0;
  if (y > VIEW_H * 2 - 24) y = VIEW_H * 2 - 24;
  set_sprite_coords((unsigned)spr, (unsigned)x, (unsigned)y);
}

/* Move all 16 hardware sprites off-screen (menus, maps, shutdown). */
void hud_hide_all_sprites(void) {
  for (int s = 0; s < 16; ++s) {
    set_sprite_coords((unsigned)s, SPR_OFFSCREEN, SPR_OFFSCREEN);
  }
}

/* Clear the entire 80x60 tile layer (except bottom protective trim). */
void hud_clear_tiles(void) {
  tiles_begin();
  tiles_flush();
}

/* Initialize shadowed 8x8 tile font, custom panel/bar tiles, and HUD sprites. */
void hud_init(volatile short* pixel_fb, volatile short* tile_fb,
              volatile short* tilemap, volatile short* spritemap) {
  s_pixel_fb = pixel_fb;
  s_tile_fb = tile_fb;
  s_tilemap = tilemap;
  s_spritemap = spritemap;

  /* Clear safe mapped pixel rows 0..235 once so rows 232..235 are clean black */
  for (int i = 0; i < 236 * FB_W; ++i) {
    s_pixel_fb[i] = 0;
  }

  /* Populate ASCII 32..126 in tilemap via kernel font helper, then add 1px shadow */
  load_text_tiles_colored(TILE_FG_COLORED, TILE_TRANSPARENT);
  for (int t = 33; t <= 126; ++t) {
    unsigned short glyph[64];
    volatile short* tm = s_tilemap + t * 64;
    for (int i = 0; i < 64; ++i) glyph[i] = (unsigned short)tm[i];
    for (int y = 0; y < 8; ++y) {
      for (int x = 0; x < 8; ++x) {
        if (glyph[y * 8 + x] == TILE_TRANSPARENT) {
          bool sh = (x > 0 && glyph[y * 8 + (x - 1)] == TILE_FG_COLORED) ||
                    (y > 0 && glyph[(y - 1) * 8 + x] == TILE_FG_COLORED) ||
                    (x > 0 && y > 0 && glyph[(y - 1) * 8 + (x - 1)] == TILE_FG_COLORED);
          if (sh) tm[y * 8 + x] = 0x0000;
        }
      }
    }
  }

  /* Build custom UI tiles 0..19 */
  for (int i = 0; i < 64; ++i) {
    s_tilemap[TILE_IDX_EMPTY * 64 + i] = (short)TILE_TRANSPARENT;
    s_tilemap[TILE_IDX_BLACK * 64 + i] = 0x0000;
    s_tilemap[TILE_IDX_SOLID * 64 + i] = (short)TILE_FG_COLORED;
  }

  /* TILE_IDX_PANEL_BG: sleek dark 50%-dithered tactical glass */
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      s_tilemap[TILE_IDX_PANEL_BG * 64 + y * 8 + x] =
          ((x + y) & 1) ? (short)RGB12(0, 1, 2) : (short)TILE_TRANSPARENT;
      s_tilemap[TILE_IDX_PANEL_TOP * 64 + y * 8 + x] =
          (y <= 1) ? (short)TILE_FG_COLORED : (short)RGB12(0, 1, 2);
      s_tilemap[TILE_IDX_PANEL_BOT * 64 + y * 8 + x] =
          (y >= 6) ? (short)TILE_FG_COLORED : 0x0000;
      s_tilemap[TILE_IDX_PANEL_L * 64 + y * 8 + x] =
          (x <= 1) ? (short)TILE_FG_COLORED : (short)RGB12(0, 1, 2);
      s_tilemap[TILE_IDX_PANEL_R * 64 + y * 8 + x] =
          (x >= 6) ? (short)TILE_FG_COLORED : (short)RGB12(0, 1, 2);
    }
  }

  /* TILE_IDX_BAR_BASE + 0..7: beveled horizontal meter segments */
  for (int b = 0; b < 8; ++b) {
    for (int y = 0; y < 8; ++y) {
      for (int x = 0; x < 8; ++x) {
        unsigned short c = 0x0000;
        if (y == 0 || y == 7) c = RGB12(2, 3, 4);
        else if (x < b) c = TILE_FG_COLORED;
        else c = RGB12(1, 1, 2);
        s_tilemap[(TILE_IDX_BAR_BASE + b) * 64 + y * 8 + x] = (short)c;
      }
    }
  }

  /* Tiles 16..18: Beveled 3D Metallic Logo Block Tiles (Full, Slant-L, Slant-R) */
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      unsigned short full = (x == 0 || y == 0) ? RGB12(14, 15, 15) :
                            (x == 7 || y == 7) ? RGB12(1, 4, 4) : TILE_FG_COLORED;
      s_tilemap[(TILE_IDX_LOGO_BASE + 0) * 64 + y * 8 + x] = (short)full;
      s_tilemap[(TILE_IDX_LOGO_BASE + 1) * 64 + y * 8 + x] =
          (x + y >= 7) ? (short)full : (short)TILE_TRANSPARENT;
      s_tilemap[(TILE_IDX_LOGO_BASE + 2) * 64 + y * 8 + x] =
          (x <= y) ? (short)full : (short)TILE_TRANSPARENT;
    }
  }

  set_tile_scale(0); /* 80x60 native 640x480 crisp overlay! */
  set_hscroll(0);
  set_vscroll(0);

  for (int i = 0; i < TILE_FB_CELLS; ++i) {
    s_tile_fb[i] = 0;
    tile_shown[i] = 0;
  }

  for (int s = 0; s < 16; ++s) {
    set_sprite_scale((unsigned)s, 0);
    set_sprite_coords((unsigned)s, SPR_OFFSCREEN, SPR_OFFSCREEN);
  }
  build_hud_sprites();
  build_reticle_sprite(HWEAP_MORTAR);
  hud_clear_tiles();
}

/* ---- 320x32 Armored Cockpit Console & Rotating Topographic Radar ---- */

/* Plot a pixel inside the 320x32 cockpit console buffer. */
static void dash_px(int x, int y, unsigned short col) {
  if ((unsigned)x >= 320u || (unsigned)y >= 32u) return;
  unsigned short* buf = (unsigned short*)dash_words;
  buf[y * 320 + x] = col;
}

/* Fill a rectangle inside the 320x32 cockpit console buffer. */
static void dash_rect(int x, int y, int w, int h, unsigned short col) {
  unsigned short* buf = (unsigned short*)dash_words;
  for (int py = y; py < y + h; ++py) {
    if ((unsigned)py >= 32u) continue;
    for (int px = x; px < x + w; ++px) {
      if ((unsigned)px < 320u) buf[py * 320 + px] = col;
    }
  }
}

/* Draw a segmented illuminated bar gauge inside the cockpit console. */
static void dash_gauge(int x, int y, int w, int h, int val, int max_val,
                       unsigned short col_lo, unsigned short col_hi) {
  dash_rect(x - 1, y - 1, w + 2, h + 2, RGB12(1, 2, 2));
  if (max_val < 1) max_val = 1;
  if (val < 0) val = 0;
  if (val > max_val) val = max_val;
  int fill = (val * w) / max_val;
  for (int px = 0; px < w; ++px) {
    if ((px & 3) == 3) continue;
    unsigned short c = px < fill ? (px * 2 > w ? col_hi : col_lo) : RGB12(2, 2, 3);
    for (int py = 0; py < h; ++py) {
      dash_px(x + px, y + py, py == 0 && px < fill ? RGB12(15, 15, 15) : c);
    }
  }
}

/* Render the 320x32 armored cockpit dashboard + live rotating topographic radar. */
void hud_draw_dashboard(volatile short* pixel_fb, const struct Camera* cam, int tick) {
  static unsigned dash_bg_words[DASH_WORDS];
  static bool dash_bg_ready = false;
  unsigned short* buf = (unsigned short*)dash_words;

  /* 1. Build brushed armored steel chassis once, then burst-copy per frame */
  if (!dash_bg_ready) {
    for (int y = 0; y < 32; ++y) {
      unsigned short base = (y == 0) ? RGB12(9, 11, 12) :
                            (y == 1) ? RGB12(5, 6, 7) :
                            (y >= 30) ? RGB12(1, 2, 2) : RGB12(2, 3, 4);
      unsigned packed = (unsigned)base | ((unsigned)base << 16);
      fill_words_fast(&buf[y * 320], packed, 160);
    }
    dash_rect(4, 4, 118, 25, RGB12(1, 1, 2));
    dash_rect(198, 4, 118, 25, RGB12(1, 1, 2));
    copy_words_fast(dash_bg_words, dash_words, DASH_WORDS);
    dash_bg_ready = true;
  } else {
    copy_words_fast(dash_words, dash_bg_words, DASH_WORDS);
  }
  if (g_player.hurt_flash > 0) {
    unsigned red2 = (unsigned)RGB12(15, 3, 3) | ((unsigned)RGB12(15, 3, 3) << 16);
    fill_words_fast(&buf[0], red2, 320);
    fill_words_fast(&buf[30 * 320], red2, 320);
  }

  /* 2. Left Bay: HULL, SHIELD, BOOST, and HEAT segmented LED bars */
  const struct Unit* pl = &g_units[0];
  dash_gauge(42, 6,  76, 4, pl->hp, pl->max_hp, RGB12(2, 12, 6), RGB12(6, 15, 10));
  dash_gauge(42, 12, 76, 4, pl->shield, pl->max_shield, RGB12(2, 8, 15), RGB12(7, 14, 15));
  dash_gauge(42, 18, 76, 4, g_player.boost_fuel, 1000, RGB12(12, 9, 2), RGB12(15, 14, 4));
  dash_gauge(42, 24, 76, 4, g_player.heat, 1000,
             g_player.overheated ? RGB12(15, 2, 2) : RGB12(14, 6, 2), RGB12(15, 3, 3));

  /* 3. Center Bay: Rotating Topographic & Tactical Radar Scope (cx=160, cy=16, r=14) */
  int rcx = 160, rcy = 16, rad = 14;
  int sy = isin(cam->yaw);
  int cy = icos(cam->yaw);

  for (int dy = -rad; dy <= rad; ++dy) {
    for (int dx = -rad; dx <= rad; ++dx) {
      int d2 = dx * dx + dy * dy;
      if (d2 > rad * rad) {
        if (d2 <= (rad + 1) * (rad + 1)) dash_px(rcx + dx, rcy + dy, RGB12(6, 10, 9));
        continue;
      }
      /* Rotate radar pixel (dx, -dy) into world space around camera! */
      int fwd = -dy;
      int right = dx;
      int wx = cam->pos.x + (right * cy + fwd * sy) * 6;
      int wz = cam->pos.z + (-right * sy + fwd * cy) * 6;
      int gx = (wx >> CELL_SHIFT) & TERRAIN_MASK;
      int gz = (wz >> CELL_SHIFT) & TERRAIN_MASK;
      int th = (int)g_terrain_h[gz * TERRAIN_DIM + gx];
      int g = 2 + ((th + 400) >> 8);
      if (g < 1) g = 1;
      if (g > 6) g = 6;
      unsigned short rc = RGB12(0, g, g >> 1);
      /* Subtle FOV wedge lines */
      if (fwd > 0 && (dx == fwd || -dx == fwd)) rc = RGB12(2, g + 3, 4);
      dash_px(rcx + dx, rcy + dy, rc);
    }
  }

  /* Sweeping radar scanline */
  int sweep_a = (tick * 36) & ANGLE_MASK;
  for (int r = 1; r < rad; ++r) {
    int sx = rcx + ((isin(sweep_a) * r) >> 16);
    int sy_p = rcy - ((icos(sweep_a) * r) >> 16);
    dash_px(sx, sy_p, RGB12(3, 12, 7));
  }

  /* Plot live units onto rotating radar */
  for (int i = 1; i < MAX_UNITS; ++i) {
    const struct Unit* u = &g_units[i];
    if (u->kind == UNIT_NONE || u->kind == UNIT_ROCK_SPIRE) continue;
    int rx_w = (u->pos.x - cam->pos.x) >> 16;
    int rz_w = (u->pos.z - cam->pos.z) >> 16;
    /* Transform into camera-aligned radar coords (1 px = 6 world units) */
    int px = ((rx_w * cy - rz_w * sy) / 6) >> 16;
    int py = -(((rx_w * sy + rz_w * cy) / 6) >> 16);
    if (px * px + py * py >= (rad - 1) * (rad - 1)) {
      /* Clamp primary objectives to rim of radar so you never lose them! */
      if (!u->objective_flag) continue;
      int len = isqrt32((unsigned)(px * px + py * py));
      if (len > 0) {
        px = (px * (rad - 2)) / len;
        py = (py * (rad - 2)) / len;
      }
    }
    unsigned short bc = (u->team == TEAM_ALLY) ? RGB12(4, 12, 15) :
                        u->objective_flag ? ((tick & 8) ? RGB12(15, 15, 4) : RGB12(15, 6, 2)) :
                        RGB12(15, 3, 3);
    dash_px(rcx + px, rcy + py, bc);
    if (u->objective_flag) {
      dash_px(rcx + px + 1, rcy + py, bc);
      dash_px(rcx + px, rcy + py + 1, bc);
    }
  }
  dash_px(rcx, rcy, RGB12(15, 15, 15));

  /* 4. Right Bay: Heavy Weapon Readiness & Scrap Crystal Meter */
  for (int w = 0; w < 3; ++w) {
    int bx = 203 + w * 36;
    bool sel = (g_player.heavy_weap == w);
    dash_rect(bx, 6, 33, 10, sel ? RGB12(2, 7, 6) : RGB12(2, 2, 3));
    if (sel) dash_rect(bx, 6, 33, 1, RGB12(6, 15, 12));
  }
  dash_gauge(244, 21, 66, 5, 62 - g_heavy_cd, 62, RGB12(3, 12, 14), RGB12(8, 15, 15));

  blit_band_words(pixel_fb + DASH_Y * FB_W, buf, DASH_WORDS);
}

/* ---- Live Combat Tile Overlay & Hardware Sprite Tracker ---- */

/* Update hardware targeting sprites and 640x480 combat HUD labels. */
void hud_update_combat_overlay(const struct Camera* cam, int tick,
                               bool show_fps, int fps, int tris, int cores) {
  tiles_begin();
  char num[16];

  /* 1. Top Sector & Objective Tactical Header */
  tile_panel(0, 0, 80, 3, COL_SLATE);
  static const char* sec_names[6] = {
    "SEC-1: EMERALD BASIN",
    "SEC-2: ASHFALL RIFT",
    "SEC-3: FROSTBITE RIDGE",
    "SEC-4: OBSIDIAN NIGHT",
    "SEC-5: SUNKEN CALDERA",
    "SEC-6: IRON CITADEL"
  };
  if (g_skirmish_mode) {
    tile_str(2, 1, "SKIRMISH WAVE", COL_CYAN);
    tile_str(16, 1, fmt_int(num, g_skirmish_wave), COL_GOLD);
  } else {
    tile_str(2, 1, sec_names[g_sector_idx % 6], COL_EMERALD);
  }

  if (g_sector_idx == 2 && !g_skirmish_mode) {
    tile_str(30, 1, "HOLD:", COL_GOLD);
    tile_str(36, 1, fmt_int(num, g_objectives_left), COL_WHITE);
    tile_str(39, 1, "SEC", COL_SILVER);
  } else {
    tile_str(30, 1, "TARGETS:", COL_GOLD);
    tile_str(39, 1, fmt_int(num, g_objectives_left), COL_WHITE);
  }

  tile_str(50, 1, "SCRAP:", COL_EMERALD);
  tile_str(57, 1, fmt_int(num, g_player.scrap), COL_WHITE);
  tile_str(64, 1, "SCORE:", COL_GOLD);
  tile_str(71, 1, fmt_int(num, g_player.score), COL_WHITE);

  /* 2. Boss Aegis Leviathan Health & Subsystem Bar (Sector 6) */
  for (int i = 1; i < MAX_UNITS; ++i) {
    if (g_units[i].kind == UNIT_BOSS_LEVIATHAN) {
      tile_panel(14, 3, 52, 4, COL_CRIMSON);
      tile_str(16, 4, "AEGIS LEVIATHAN", COL_GOLD);
      tile_bar(33, 4, 30, g_units[i].hp, g_units[i].max_hp, COL_CRIMSON);
      tile_str(16, 5, g_units[i].sub_hp[0] > 0 ? "[L-WING]" : "[XXXXXX]",
               g_units[i].sub_hp[0] > 0 ? COL_AMBER : COL_SLATE);
      tile_str(26, 5, g_units[i].sub_hp[1] > 0 ? "[R-WING]" : "[XXXXXX]",
               g_units[i].sub_hp[1] > 0 ? COL_AMBER : COL_SLATE);
      tile_str(36, 5, g_units[i].sub_hp[2] > 0 ? "[MORTAR]" : "[XXXXXX]",
               g_units[i].sub_hp[2] > 0 ? COL_AMBER : COL_SLATE);
      tile_str(46, 5, g_units[i].sub_hp[3] > 0 ? "[SHIELD-GEN]" : "[EXPOSED!]",
               g_units[i].sub_hp[3] > 0 ? COL_CYAN : COL_EMERALD);
      break;
    }
  }

  /* 3. Radio Comms Transmission Banner */
  if (g_comms_timer > 0) {
    int cy = (g_sector_idx == 5 && !g_skirmish_mode) ? 7 : 3;
    tile_panel(8, cy, 64, 3, COL_EMERALD);
    tile_str(10, cy + 1, g_comms_speaker, COL_GOLD);
    tile_str(20, cy + 1, g_comms_text, COL_WHITE);
  }

  /* 4. Optional Live Performance Telemetry ('F' key) */
  if (show_fps) {
    tile_str(2, 47, "FPS:", COL_GOLD);
    tile_str(6, 47, fmt_int(num, fps), COL_WHITE);
    tile_str(10, 47, "TRIS:", COL_CYAN);
    tile_str(15, 47, fmt_int(num, tris), COL_WHITE);
    tile_str(21, 47, "CORES:", COL_EMERALD);
    tile_str(27, 47, fmt_int(num, cores), COL_WHITE);
  }

  /* 5. Crisp Labels Aligned Over the 320x32 Dashboard (Screen Y=400..463 -> Tile Rows 50..57) */
  tile_str(2, 51, "HULL", COL_EMERALD);
  tile_str(2, 53, "SHLD", COL_CYAN);
  tile_str(2, 54, "BST", COL_GOLD);
  tile_str(2, 56, g_player.overheated ? "OVHT" : "HEAT",
           (g_player.overheated && (tick & 4)) ? COL_CRIMSON : COL_AMBER);

  tile_str(51, 52, "1:MRT", g_player.heavy_weap == 0 ? COL_GOLD : COL_SILVER);
  tile_str(60, 52, "2:RAIL", g_player.heavy_weap == 1 ? COL_CYAN : COL_SILVER);
  tile_str(69, 52, "3:SWM", g_player.heavy_weap == 2 ? COL_EMERALD : COL_SILVER);

  static const char* ord_str[3] = { "V:ESCORT", "V:ATTACK", "V:DEFEND" };
  tile_str(51, 55, "ORD", COL_GOLD);
  tile_str(69, 55, ord_str[g_player.wingman_order % 3], COL_CYAN);
  tile_str(51, 57, "Z:Rep25 X:Tur35 C:Wng50 B:Ion75", COL_SILVER);

  tiles_flush();

  /* 6. Update Hardware 32x32 Sprites (Reticle, Lead Pip, Lock Brackets, Waypoint) */
  build_reticle_sprite(g_player.heavy_weap);
  place_sprite_centered(SPR_RETICLE, g_player.ret_x, g_player.ret_y);

  if (g_lead_valid) {
    int lsx, lsy, lvz;
    if (render3d_project_point(cam, g_lead_world, &lsx, &lsy, &lvz) && lsy < 392) {
      place_sprite_centered(SPR_LEAD_PIP, lsx, lsy);
    } else {
      set_sprite_coords(SPR_LEAD_PIP, SPR_OFFSCREEN, SPR_OFFSCREEN);
    }
  } else {
    set_sprite_coords(SPR_LEAD_PIP, SPR_OFFSCREEN, SPR_OFFSCREEN);
  }

  for (int k = 0; k < 4; ++k) {
    int spr = SPR_LOCK0 + k;
    int tid = (k < g_player.lock_count) ? g_player.lock_targets[k] : -1;
    if (tid >= 0 && g_units[tid].kind != UNIT_NONE) {
      struct Vec3 tp = g_units[tid].pos;
      tp.y += FIX_ONE;
      int sx, sy, vz;
      if (render3d_project_point(cam, tp, &sx, &sy, &vz) && sy < 392) {
        place_sprite_centered(spr, sx, sy);
        continue;
      }
    }
    set_sprite_coords((unsigned)spr, SPR_OFFSCREEN, SPR_OFFSCREEN);
  }

  /* Nearest Primary Objective 3D Floating Diamond */
  int obj_u = -1;
  int best_d = 0x7FFFFFFF;
  for (int i = 1; i < MAX_UNITS; ++i) {
    if (g_units[i].kind != UNIT_NONE &&
        (g_units[i].objective_flag || g_units[i].kind == UNIT_EXTRACTOR)) {
      int d = vec3_len(g_units[i].pos.x - cam->pos.x, 0, g_units[i].pos.z - cam->pos.z);
      if (d < best_d) {
        best_d = d;
        obj_u = i;
      }
    }
  }
  if (obj_u >= 0) {
    struct Vec3 wp = g_units[obj_u].pos;
    wp.y += 4 * FIX_ONE;
    int sx, sy, vz;
    if (render3d_project_point(cam, wp, &sx, &sy, &vz)) {
      place_sprite_centered(SPR_WAYPOINT, sx, sy < 42 ? 42 : (sy > 380 ? 380 : sy));
    } else {
      /* Behind camera: pin waypoint indicator to left or right edge! */
      struct Vec3 rel;
      rel.x = wp.x - cam->pos.x;
      rel.y = 0;
      rel.z = wp.z - cam->pos.z;
      struct Vec3 cv = mat3_mul_vec(&cam->view, rel);
      place_sprite_centered(SPR_WAYPOINT, cv.x < 0 ? 24 : (SCREEN_W - 24), 200);
    }
  } else {
    set_sprite_coords(SPR_WAYPOINT, SPR_OFFSCREEN, SPR_OFFSCREEN);
  }

  if ((g_player.overheated || g_player.hurt_flash > 0 || g_ion_active) && (tick & 4)) {
    place_sprite_centered(SPR_WARN, 320, 92);
  } else {
    set_sprite_coords(SPR_WARN, SPR_OFFSCREEN, SPR_OFFSCREEN);
  }
}

/* ---- Full-Screen Satellite Tactical Map ('Tab' / 'M') ---- */

/* Render full-screen shaded topographic satellite map and tactical legend. */
void hud_draw_tactical_map(volatile short* pixel_fb, int tick) {
  hud_hide_all_sprites();

  /* Clear viewport rows 0..199 to dark tactical grid */
  for (int y = 0; y < VIEW_H; ++y) {
    for (int x = 0; x < VIEW_W; ++x) {
      pixel_fb[y * FB_W + x] = (short)RGB12(0, 1, 2);
    }
  }

  /* Draw 64x64 terrain grid at 3x3 pixels per cell (192x192 centered at x=64, y=4) */
  int ox = 64, oy = 4;
  for (int gz = 0; gz < TERRAIN_DIM; ++gz) {
    int py = oy + (TERRAIN_DIM - 1 - gz) * 3;
    for (int gx = 0; gx < TERRAIN_DIM; ++gx) {
      int px = ox + gx * 3;
      int idx = gz * TERRAIN_DIM + gx;
      int sh = g_terrain_light[idx] >> 2;
      int tex = g_terrain_tex[idx];
      unsigned short col = RGB12(sh >> 2, (sh >> 1) + 1, sh >> 2);
      if (tex == TTEX_STEEL_DECK) col = RGB12(7, 8, 9);
      else if (tex == TTEX_ASH_LAVA) col = RGB12(13, 5, 1);
      else if (tex == TTEX_GLACIER_ICE) col = RGB12(5, 10, 14);
      else if (tex == TTEX_CRYSTAL_VEIN) col = RGB12(2, 13, 9);
      else if (tex == TTEX_SCORCHED) col = RGB12(2, 1, 1);
      else if ((gx & 7) == 0 || (gz & 7) == 0) col = RGB12(1, (sh >> 1) + 2, 3);

      for (int dy = 0; dy < 3; ++dy) {
        for (int dx = 0; dx < 3; ++dx) {
          pixel_fb[(py + dy) * FB_W + (px + dx)] = (short)col;
        }
      }
    }
  }

  /* Plot units on satellite map */
  for (int i = 0; i < MAX_UNITS; ++i) {
    const struct Unit* u = &g_units[i];
    if (u->kind == UNIT_NONE || u->kind == UNIT_ROCK_SPIRE) continue;
    int gx = (u->pos.x >> CELL_SHIFT) & TERRAIN_MASK;
    int gz = (u->pos.z >> CELL_SHIFT) & TERRAIN_MASK;
    int px = ox + gx * 3;
    int py = oy + (TERRAIN_DIM - 1 - gz) * 3;
    unsigned short c = (i == 0) ? RGB12(15, 15, 15) :
                       (u->team == TEAM_ALLY) ? RGB12(4, 12, 15) :
                       u->objective_flag ? ((tick & 4) ? RGB12(15, 15, 3) : RGB12(15, 7, 1)) :
                       RGB12(15, 3, 3);
    for (int dy = -1; dy <= 2; ++dy) {
      for (int dx = -1; dx <= 2; ++dx) {
        int xx = px + dx, yy = py + dy;
        if (xx >= ox && xx < ox + 192 && yy >= oy && yy < oy + 192) {
          pixel_fb[yy * FB_W + xx] = (short)c;
        }
      }
    }
  }

  tiles_begin();
  tile_panel(1, 1, 13, 24, COL_EMERALD);
  tile_str(2, 3, "SAT-UPLINK", COL_GOLD);
  tile_str(2, 6, "WHITE: YOU", COL_WHITE);
  tile_str(2, 8, "BLUE:  ALLY", COL_CYAN);
  tile_str(2, 10, "GOLD:  OBJ", COL_GOLD);
  tile_str(2, 12, "RED:   HOST", COL_CRIMSON);
  tile_str(2, 16, "TAB / M:", COL_EMERALD);
  tile_str(2, 18, "CLOSE MAP", COL_SILVER);
  tiles_flush();
}

/* ---- Gleaming Title Emblem (Signed gemini-4-carbon) & Menus ---- */

/* 5-row block-pixel banner bitmap for "IRONCLAD" (each char 5x5, 8 chars = 47 cols). */
static const char* logo_rows[5] = {
  "### ####   ###  #   #  #### #      ###  #### ",
  " #  #   # #   # ##  # #     #     #   # #   #",
  " #  ####  #   # # # # #     #     ##### #   #",
  " #  #  #  #   # #  ## #     #     #   # #   #",
  "### #   #  ###  #   #  #### ##### #   # #### "
};

/* Render the live-3D-backed Title Screen with gleaming logo and model signature. */
void hud_draw_title_overlay(int menu_sel, const struct SaveData* save, int tick) {
  hud_hide_all_sprites();
  tiles_begin();

  /* Framing backdrop behind the giant 3D beveled IRONCLAD emblem */
  tile_panel(13, 2, 54, 13, COL_EMERALD);
  for (int r = 0; r < 5; ++r) {
    int col_tint = (r == 0) ? COL_WHITE :
                   (r == 1) ? COL_CYAN :
                   (r == 2) ? COL_EMERALD :
                   (r == 3) ? COL_GOLD : COL_AMBER;
    /* Subtle travelling specular glint across the logo */
    int glint_x = (tick >> 1) % 60;
    for (int c = 0; logo_rows[r][c] != 0; ++c) {
      if (logo_rows[r][c] == '#') {
        int cc = (c >= glint_x && c <= glint_x + 3) ? COL_WHITE : col_tint;
        tile_put(16 + c, 4 + r, TILE_IDX_LOGO_BASE, cc);
      }
    }
  }

  tile_str_center(10, "BASTION OF THE SHARD  //  3D TACTICAL ARMOR COMMAND", COL_GOLD);
  tile_str_center(12, "Crafted & Signed by  gemini-4-carbon  on Dioptase", COL_CYAN);

  /* Main Menu Panel floating over the live autonomous 3D hover-tank battle */
  tile_panel(22, 30, 36, 18, COL_GOLD);
  static const char* items[6] = {
    "LAUNCH CAMPAIGN",
    "ENDLESS SKIRMISH",
    "3D ARMORY & SECTOR SELECT",
    "FIELD MANUAL & CONTROLS",
    "HALL OF VALOR (SCORES)",
    "EXIT TO SHELL"
  };
  for (int i = 0; i < 6; ++i) {
    int ry = 32 + i * 2;
    bool sel = (i == menu_sel);
    if (sel) {
      tile_str(25, ry, ">>", (tick & 8) ? COL_GOLD : COL_WHITE);
      tile_str(28, ry, items[i], COL_WHITE);
    } else {
      tile_str(28, ry, items[i], COL_SILVER);
    }
  }

  char num[16];
  tile_str(25, 45, "TOP SCORE:", COL_EMERALD);
  tile_str(36, 45, fmt_int(num, save->high_scores[0]), COL_GOLD);
  tile_str(44, 45, "W/S + ENTER", COL_SILVER);

  tiles_flush();
}

/* Render the interactive 3D Armory / Hangar Model Viewer & Practice Sector UI. */
void hud_draw_hangar_overlay(int tab, int sel_model, int sel_sector,
                             const struct SaveData* save, int tick) {
  (void)tab;
  (void)tick;
  hud_hide_all_sprites();
  tiles_begin();

  static const char* unit_titles[8] = {
    "IRONCLAD MK-IV HOVER-TANK (PLAYER RIG)",
    "CRIMSON DART SCOUT SKIMMER",
    "GOLIATH TWIN-TREAD SIEGE TANK",
    "MANTIS ARTICULATED BIPEDAL STRIDER",
    "WASP VTOL INTERCEPTOR GUNSHIP",
    "BASTION RADAR & SHIELD PYLON",
    "DIOPTASE ALLIED CRYSTAL EXTRACTOR",
    "AEGIS LEVIATHAN DREADNOUGHT (BOSS)"
  };
  static const char* unit_specs[8] = {
    "Twin Vulcan + Mortar/Railgun/Swarm + Jump-Jets + Scrap Fab",
    "High-speed flanking hovercraft with rapid pulse blasters",
    "Heavy reactive armor + long-range parabolic plasma mortar",
    "4-part walking mech chassis + twin crimson heavy lasers",
    "Airborne banking strike craft; lead your shots or use Swarm!",
    "Spinning relay dish; protected by translucent geodesic dome",
    "Heavy allied mining rig defended in Sector 3 Frostbite Ridge",
    "5-part flying fortress: shatter Dorsal Shield, then hit Core!"
  };
  static const char* paint_names[4] = { "EMERALD SHARD", "COBALT VANGUARD", "CRIMSON ACE", "SOLAR GOLD" };

  tile_panel(6, 2, 68, 7, COL_CYAN);
  tile_str_center(3, "3D HOLOGRAPHIC ARMORY & TACTICAL BRIEFING", COL_GOLD);
  tile_str_center(5, unit_titles[sel_model & 7], COL_WHITE);
  tile_str_center(7, unit_specs[sel_model & 7], COL_EMERALD);

  tile_panel(8, 39, 64, 11, COL_GOLD);
  char num[16];
  tile_str(11, 41, "[A/D] INSPECT 3D MODEL", COL_CYAN);
  tile_str(40, 41, "[C] HULL PAINT:", COL_GOLD);
  tile_str(56, 41, paint_names[save->hull_paint & 3], COL_WHITE);

  tile_str(11, 43, "[W/S] LAUNCH SECTOR:", COL_EMERALD);
  tile_str(32, 43, fmt_int(num, sel_sector + 1), COL_GOLD);
  static const char* snames[6] = {
    "EMERALD BASIN (RECON)", "ASHFALL RIFT (CONVOY)",
    "FROSTBITE RIDGE (DEFEND)", "OBSIDIAN NIGHT (SIEGE)",
    "SUNKEN CALDERA (AMBUSH)", "IRON CITADEL (LEVIATHAN)"
  };
  tile_str(35, 43, snames[sel_sector % 6], COL_WHITE);

  tile_str(11, 45, "[-/+] MOUSE SENS:", COL_SILVER);
  tile_str(29, 45, fmt_int(num, save->mouse_sens), COL_GOLD);
  tile_str(11, 47, "[ENTER] DEPLOY TO SELECTED SECTOR    [BACKSPACE] BACK", COL_WHITE);

  tiles_flush();
}

/* Render between-sector Rig Upgrade Workshop overlay. */
void hud_draw_upgrade_overlay(int sel_upg, const struct SaveData* save) {
  (void)save;
  hud_hide_all_sprites();
  tiles_begin();

  tile_panel(14, 8, 52, 34, COL_EMERALD);
  tile_str_center(10, "IRONCLAD FIELD ENGINEERING BAY", COL_GOLD);

  char num[16];
  tile_str(28, 13, "AVAILABLE SCRAP:", COL_CYAN);
  tile_str(45, 13, fmt_int(num, g_player.scrap), COL_GOLD);

  static const char* names[6] = {
    "REACTIVE HULL ARMOR   (+30 MAX HP)",
    "AEGIS DEFLECTOR CAP   (+25 SHIELD)",
    "CRYO BARREL COOLING   (-18% HEAT)",
    "PLASMA CORE OVERCLOCK (+25% DMG)",
    "VECTOR HOVER THRUSTER (+SPEED)",
    "DEPLOY TO NEXT CAMPAIGN SECTOR >>"
  };
  int lvls[5];
  lvls[0] = g_player.upg_armor;
  lvls[1] = g_player.upg_shield;
  lvls[2] = g_player.upg_cooling;
  lvls[3] = g_player.upg_cannon;
  lvls[4] = g_player.upg_thruster;

  for (int i = 0; i < 6; ++i) {
    int ry = 17 + i * 3;
    bool sel = (i == sel_upg);
    if (sel) tile_str(17, ry, ">>", COL_GOLD);
    tile_str(20, ry, names[i], sel ? COL_WHITE : COL_SILVER);
    if (i < 5) {
      int cost = 35 + lvls[i] * 25;
      if (lvls[i] >= 3) {
        tile_str(56, ry, "[MAX]", COL_EMERALD);
      } else {
        tile_str(56, ry, fmt_int(num, cost), COL_GOLD);
        tile_str(60, ry, "SCR", COL_CYAN);
      }
    }
  }

  tile_str_center(38, "W/S: SELECT   ENTER: UPGRADE / DEPLOY", COL_SILVER);
  tiles_flush();
}

/* Render in-game Pause Menu (bound to 'P', never Esc). */
void hud_draw_pause_overlay(int sel) {
  hud_hide_all_sprites();
  tiles_begin();
  tile_panel(24, 18, 32, 16, COL_GOLD);
  tile_str_center(20, "== TACTICAL PAUSE ==", COL_GOLD);

  static const char* opts[4] = {
    "RESUME MISSION",
    "RESTART SECTOR",
    "TOGGLE MULTI-CORE [ ]",
    "ABORT TO TITLE"
  };
  for (int i = 0; i < 4; ++i) {
    int ry = 23 + i * 2;
    if (i == sel) tile_str(27, ry, ">>", COL_GOLD);
    tile_str(30, ry, opts[i], i == sel ? COL_WHITE : COL_SILVER);
  }
  tiles_flush();
}

/* Render comprehensive Field Manual & Controls guide. */
void hud_draw_how_to_play(void) {
  hud_hide_all_sprites();
  tiles_begin();
  tile_panel(6, 4, 68, 46, COL_EMERALD);
  tile_str_center(6, "IRONCLAD TACTICAL FIELD MANUAL", COL_GOLD);

  tile_str(10, 10, "PILOTING & AIMING:", COL_CYAN);
  tile_str(12, 12, "W / S         Forward / Reverse Hover Thrust", COL_WHITE);
  tile_str(12, 14, "A / D         Turn Chassis   (Q / E: Lateral Strafe)", COL_WHITE);
  tile_str(12, 16, "SHIFT         Overboost Afterburners", COL_WHITE);
  tile_str(12, 18, "SPACE         Vertical Jump-Jets (Vault Cliffs & Dodge!)", COL_WHITE);
  tile_str(12, 20, "MOUSE / <- -> Aim 3D Reticle & Slew Turret", COL_WHITE);

  tile_str(10, 24, "WEAPONS & LOCK-ON:", COL_GOLD);
  tile_str(12, 26, "LMB / ENTER   Twin Vulcan Autocannon (Watch Cyan Lead Pip!)", COL_WHITE);
  tile_str(12, 28, "1 / 2 / 3     Select Mortar / Piercing Railgun / Swarm", COL_WHITE);
  tile_str(12, 30, "RMB / R       Fire Selected Heavy Weapon", COL_WHITE);

  tile_str(10, 34, "BATTLEZONE SCRAP FABRICATOR:", COL_EMERALD);
  tile_str(12, 36, "Z (25) Repair Beacon   X (35) Sentinel Auto-Turret", COL_WHITE);
  tile_str(12, 38, "C (50) Lancer Wingman  V: Cycle Escort/Attack/Defend", COL_WHITE);
  tile_str(12, 40, "B (75) Orbital Ion Cannon Strike at Reticle!", COL_WHITE);
  tile_str(12, 42, "TAB / M: Satellite Map   F: FPS/Cores   P: Pause (No Esc!)", COL_SILVER);

  tile_str_center(47, "PRESS ENTER OR BACKSPACE TO RETURN", COL_GOLD);
  tiles_flush();
}

/* Render Hall of Valor High Scores & Campaign Medal Progress. */
void hud_draw_high_scores(const struct SaveData* save) {
  hud_hide_all_sprites();
  tiles_begin();
  tile_panel(16, 8, 48, 34, COL_GOLD);
  tile_str_center(11, "HALL OF VALOR -- TOP COMMANDERS", COL_GOLD);

  char num[16];
  for (int i = 0; i < HIGH_SCORE_SLOTS; ++i) {
    int ry = 16 + i * 3;
    tile_str(22, ry, "#", COL_EMERALD);
    tile_str(23, ry, fmt_int(num, i + 1), COL_EMERALD);
    tile_str(28, ry, "SCORE:", COL_SILVER);
    tile_str(35, ry, fmt_int(num, save->high_scores[i]), COL_WHITE);
    tile_str(46, ry, "SEC-", COL_CYAN);
    tile_str(50, ry, fmt_int(num, save->high_sectors[i] + 1), COL_GOLD);
  }

  tile_str_center(38, "PRESS ENTER OR BACKSPACE TO RETURN", COL_GOLD);
  tiles_flush();
}

/* Render Sector Victory, Campaign Completion, or Mission Failure Banner. */
void hud_draw_sector_banner(int sector_idx, bool victory, bool game_over,
                            int medal, int bonus_scrap) {
  hud_hide_all_sprites();
  tiles_begin();
  tile_panel(16, 16, 48, 20, victory ? COL_GOLD : COL_CRIMSON);

  char num[16];
  if (game_over) {
    tile_str_center(19, "=== MISSION FAILED: RIG LOST ===", COL_CRIMSON);
    tile_str_center(23, "THE BASTION HAS FALLEN TO THE LEVIATHAN", COL_SILVER);
  } else if (sector_idx >= 5) {
    tile_str_center(19, "*** AEGIS LEVIATHAN DESTROYED! ***", COL_GOLD);
    tile_str_center(22, "CAMPAIGN COMPLETE -- SHARD LIBERATED!", COL_EMERALD);
  } else if (victory) {
    tile_str_center(19, "=== SECTOR SECURED ===", COL_EMERALD);
  }

  if (victory) {
    static const char* mnames[5] = { "-", "C-RANK", "B-RANK", "A-RANK", "S-RANK VALOR!" };
    tile_str(24, 25, "COMBAT RATING:", COL_CYAN);
    tile_str(40, 25, mnames[medal & 7], COL_GOLD);
    tile_str(24, 27, "SALVAGE BONUS:", COL_EMERALD);
    tile_str(40, 27, fmt_int(num, bonus_scrap), COL_WHITE);
  }

  tile_str(24, 30, "TOTAL SCORE:", COL_GOLD);
  tile_str(40, 30, fmt_int(num, g_player.score), COL_WHITE);
  tile_str_center(33, "PRESS ENTER TO CONTINUE", COL_WHITE);
  tiles_flush();
}
