#include "../crt/sys.h"
#include "../crt/print.h"
#include "game.h"

/*
 * Display ownership: taking the screen from the terminal and giving it back.
 *
 * Layers (docs/mem_map.md): the pixel framebuffer, 320 x 240 shown at 2x,
 * holds everything GEODE draws: the view in rows 0..207 and the bar under it
 * (ui.h). A user program can map only its first SCREEN_ROWS rows, so the
 * last text row of the tile layer above it, 8 x 8 tiles also shown at 2x, is
 * given a tile that is clear in its upper half and the bar's color in its
 * lower half; every other cell is clear. The sprites are hidden.
 */

volatile short* g_pixel_fb;

#define SCREEN_ROWS 236             /* framebuffer rows a user program can map */
#define TILE_FB_STRIDE 80           /* tile entries per row of the tile framebuffer */
#define TILE_COLS 40                /* cells across at tile scale 1 */
#define TILE_ROWS 30
#define TILE_PIXELS 64
#define TILE_CLEAR 0                /* all transparent */
#define TILE_COVER 1                /* upper half transparent, lower half the bar's color */
#define PIXEL_TRANSPARENT 0xF000    /* tile and sprite pixels 0xFxxx show what is below */
#define SPRITE_COUNT 16
#define SPRITE_HIDDEN 1000          /* an off-screen coordinate */
/* How long display_init gives the terminal to act on what it writes to it.
 * The terminal looks for output every ten jiffies (root/terminal/terminal.c)
 * and then has the screen to clear: this is nine of its looks, about 30 ms
 * at the system's 3,000 jiffies a second. */
#define TERMINAL_SETTLE_JIFFIES 90

int display_init(void){
  g_pixel_fb = get_pixel_fb();
  if ((int)g_pixel_fb == -1) return -1;
  /* Clear the terminal and hide its cursor, and give it time to act on that
   * before the tile layer is rewritten under it. */
  puts("\x1b[2J\x1b[?25l");
  sleep(TERMINAL_SETTLE_JIFFIES);
  volatile short* tilemap = get_tilemap();
  volatile short* tile_fb = get_tile_fb();
  for (int i = 0; i < TILE_PIXELS; ++i){
    tilemap[TILE_CLEAR * TILE_PIXELS + i] = (short)PIXEL_TRANSPARENT;
    tilemap[TILE_COVER * TILE_PIXELS + i] = (short)(i < TILE_PIXELS / 2 ? PIXEL_TRANSPARENT : UI_BAR);
  }
  set_tile_scale(1);
  set_hscroll(0);
  set_vscroll(0);
  set_pixel_scale(0);
  for (int s = 0; s < SPRITE_COUNT; ++s) set_sprite_coords(s, SPRITE_HIDDEN, SPRITE_HIDDEN);
  for (int i = 0; i < SCREEN_ROWS * VIEW_W; ++i) g_pixel_fb[i] = 0;
  for (int row = 0; row < TILE_ROWS; ++row){
    for (int col = 0; col < TILE_COLS; ++col){
      tile_fb[row * TILE_FB_STRIDE + col] = row == TILE_ROWS - 1 ? TILE_COVER : TILE_CLEAR;
    }
  }
  ui_set_screen((unsigned short*)g_pixel_fb, SCREEN_ROWS);
  return 0;
}

void display_shutdown(void){
  for (int i = 0; i < SCREEN_ROWS * VIEW_W; ++i) g_pixel_fb[i] = 0;
}
