/* The display (screen.h). Layers, docs/mem_map.md: the pixel layer, 320 x 240 shown
 * twice as large, holds everything the game draws, of which a user program can reach
 * the first 236 rows; the tiles over it are clear, but black under those; the sprites
 * are hidden. */
#include "../crt/sys.h"
#include "../crt/print.h"
#include "geo.h"
#include "screen.h"

#define TILE_COLS 80                 /* cells of the tile layer at tile scale 0: 8 x 8 pixels of 640 x 480 */
#define TILE_ROWS 60
#define TILE_PIXELS 64
#define TILE_CLEAR 0
#define TILE_BLACK 1
#define PIXEL_CLEAR 0xF000           /* tile and sprite pixels 0xFxxx show what is below */
#define SPRITE_COUNT 16
#define OFF_SCREEN 1000
/* What the terminal needs to act on what is written to it: it looks for output every
 * ten jiffies (root/terminal/terminal.c) and then has the screen to clear. */
#define TERMINAL_TIME 90

static int opened;

void screen_open(void){
  puts("\x1b[2J\x1b[?25l");
  sleep(TERMINAL_TIME);
  volatile short* tiles = get_tilemap();
  volatile short* pixels = get_pixel_fb();
  for (int i = 0; i < VIEW_W * VIEW_H; ++i) pixels[i] = 0;
  for (int i = 0; i < TILE_PIXELS; ++i){
    tiles[TILE_CLEAR * TILE_PIXELS + i] = (short)PIXEL_CLEAR;
    tiles[TILE_BLACK * TILE_PIXELS + i] = 0;
  }
  set_tile_scale(0);
  set_hscroll(0);
  set_vscroll(0);
  set_pixel_scale(0);
  for (int i = 0; i < SPRITE_COUNT; ++i) set_sprite_coords(i, OFF_SCREEN, OFF_SCREEN);
  opened = 1;
  screen_wipe();
}

void screen_wipe(void){
  volatile short* cells = get_tile_fb();
  if (!opened) return;
  set_hscroll(0);
  set_vscroll(0);
  for (int i = 0; i < TILE_COLS * TILE_ROWS; ++i) cells[i] = i >= VIEW_H / 4 * TILE_COLS ? TILE_BLACK : TILE_CLEAR;
}

void screen_close(void){
  volatile short* pixels = get_pixel_fb();
  for (int i = 0; i < VIEW_W * VIEW_H; ++i) pixels[i] = 0;
  load_text_tiles();
  clear_screen();
  puts("\x1b[2J\x1b[H\x1b[?25h");
  sleep(TERMINAL_TIME);
}
