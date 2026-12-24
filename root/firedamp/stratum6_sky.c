/* The light behind the walls of the Salt Cathedral: it can go out, and take the
 * colour of whoever sings; stratum6.h. The far view has its light painted in, so
 * its colours are worked out anew, a little every other tick. Main process. */
#include "plat.h"
#include "num.h"
#include "look.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "game.h"
#include "stratum6.h"

static unsigned painted[256];        /* as the look has them */
static int open_air[3];              /* and its light in the open */
static int known;                    /* these are of the look that is in use */

/* By channel, in sixteenths of an octave darker than painted. */
static int wanted[3];
static int now[3];
static int shown[3];

/* What a colour channel loses at most to a hue that has nothing of it. */
#define TINT_DEEP 44

/* Remember the far view and the light in the open as they are painted. */
void sky_enter(void){
  for (int i = 0; i < 256; i++) painted[i] = game_look->vista_tone[i];
  for (int i = 0; i < 3; i++){
    open_air[i] = game_look->ambient[i];
    wanted[i] = 0;
    now[i] = 0;
    shown[i] = 0;
  }
  known = 1;
}

/* Which light is to fall through the windows from now on: the hue, how much of it, 0 .. 256, and how much darker than day. */
void sky_want(int hue, int strong, int dim){
  for (int i = 0; i < 3; i++) wanted[i] = dim + (strong ? (256 - fire_part(hue, i)) * strong / 256 * TINT_DEEP / 256 : 0);
}

/* 256 for nothing off, half of it for every sixteen. */
static int part_of(int dim){
  if (dim <= 0) return 256 - dim * 11;
  return (256 >> num_min(dim >> 4, 8)) * (32 - (dim & 15)) >> 5;
}

/* The lowest ten bits of a tone, so much darker. */
static int less(unsigned field, int off){ return num_clamp((int)(field & 1023) - off, 0, 1023); }

/* Work out the colours. */
static void repaint(void){
  int r = now[0] * 4;
  int g = now[1] * 4;
  int b = now[2] * 4;
  for (int i = 0; i < 256; i++){
    unsigned t = painted[i];
    game_look->vista_tone[i] = (t & 0xC0000000) | TONE(less(t >> 20, r), less(t >> 10, g), less(t, b));
  }
  for (int i = 0; i < 3; i++){
    game_look->ambient[i] = open_air[i] * part_of(now[i]) >> 8;
    shown[i] = now[i];
  }
}

/* It follows what was wanted in the tick before; whoever wants nothing gets it as
 * it was painted. */
void sky_tick(void){
  int off = 0;
  if (!known) return;
  for (int i = 0; i < 3; i++){
    int gap = num_abs(wanted[i] - now[i]);
    now[i] = num_toward(now[i], wanted[i], 1 + gap / 12);
    off |= now[i] != shown[i];
    wanted[i] = 0;
  }
  if (off && play.time & 1) repaint();
}

#define DUST_W 40                    /* cells */
#define DUST_H 48
/* Salt dust sinks through the open halls and glints now and then: a grain for each
 * of so many squares of the air, at a place that depends only on the time, so
 * that nothing has to be remembered. */
void sky_draw(void){
  static unsigned tone[3];
  int x0 = scene->view.x / DUST_W;
  int y0 = scene->view.y / DUST_H;
  if (!tone[0]) for (int i = 0; i < 3; i++) tone[i] = skin_mix(70 + i * 60, 62 + i * 56, 92 + i * 60, 1);
  for (int j = -1; j < SCREEN_H / DUST_H + 2; j++){
    for (int i = 0; i < SCREEN_W / DUST_W + 2; i++){
      int n = (x0 + i) * 37 + (y0 + j) * 101 & 255;
      int t = play.time + n * 29;
      int x = (x0 + i) * DUST_W + (n & 31) + (num_sin(t * 2 + n * 9) >> 9);
      int sunk = t * (3 + (n & 3)) / 28 % DUST_H;
      int y = (y0 + j) * DUST_H + sunk;
      int glint = num_sin(t * 5 + n * 70);
      if (sunk < 3 || sunk > DUST_H - 4) glint = -4096;
      if (glint < -2600 || IS_FIRM(CELL_MAT(world_at(x, y)))) continue;
      scene_speck(x << 8, y << 8, 257, tone[glint > 3900 ? 2 : glint > 1000]);
    }
  }
}
