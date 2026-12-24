/* The colours of fire; see fire.h. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"

/* Pure colours, 0..255, and what a lamp of that hue gives: whiter, or walls lit
 * by it would show nothing of their own colour. */
static unsigned char pure[27] = {
  255, 116, 26,   50, 255, 116,   255, 34, 48,   255, 206, 34,
  186, 72, 255,   255, 246, 236,  120, 220, 255,  52, 84, 255,  30, 60, 78
};
static short lamp[27] = {
  256, 146, 58,   84, 256, 128,   256, 62, 74,   256, 208, 74,
  178, 94, 256,   256, 250, 240,  140, 222, 256,  78, 112, 256,  40, 74, 92
};

/* The nearest colour of the tile layer, red in the upper 3 bits. */
static unsigned char inks[9] = {0xF1, 0x5D, 0xE5, 0xFC, 0xAF, 0xFF, 0x9F, 0x53, 0x4E};

static unsigned short screens[72];

/* A screen colour from 0..255 per channel. */
static int screen_colour(int r, int g, int b){
  return (r * 15 + 127) / 255 | (g * 15 + 127) / 255 << 4 | (b * 15 + 127) / 255 << 8;
}

void fire_init(void){
  for (int h = 0; h < FIRE_HUES; h++){
    for (int i = 0; i < 8; i++){
      int k = num_min(40 + i * 32, 256);
      int w = i > 4 ? (i - 4) * 50 : 0;                 /* towards white */
      int c[3];
      for (int j = 0; j < 3; j++){
        int v = pure[h * 3 + j];
        c[j] = num_min(255, (v + (255 - v) * w / 256) * k >> 8);
      }
      skin_tone[SKIN_FIRE(h, i)] = skin_mix(c[0], c[1], c[2], 1);
      screens[h * 8 + i] = screen_colour(c[0], c[1], c[2]);
    }
  }
  /* What everybody uses. */
  skin_tone[SKIN_WOOD] = skin_mix(124, 80, 42, 0);
  skin_tone[SKIN_BRASS] = skin_mix(200, 146, 60, 0);
  skin_tone[SKIN_BONE] = skin_mix(206, 194, 164, 0);
  skin_tone[SKIN_IRON] = skin_mix(92, 94, 104, 0);
  skin_tone[SKIN_LEATHER] = skin_mix(106, 58, 38, 0);
  skin_tone[SKIN_STEAM] = skin_mix(196, 200, 206, 0);
  skin_tone[SKIN_SMOKE] = skin_mix(66, 61, 64, 0);
  skin_tone[SKIN_HEARTH] = skin_mix(214, 42, 6, 1);
  skin_tone[SKIN_HEARTH + 1] = skin_mix(255, 122, 12, 1);
  skin_tone[SKIN_HEARTH + 2] = skin_mix(255, 214, 104, 1);
  skin_tone[SKIN_GLOOM] = skin_mix(9, 12, 16, 0);
  skin_tone[SKIN_GLOOM + 1] = skin_mix(20, 32, 40, 0);
  skin_tone[SKIN_GLOOM + 2] = skin_mix(44, 82, 96, 0);
  skin_tone[SKIN_ICE] = skin_mix(150, 200, 236, 0);
  skin_tone[SKIN_COAL] = skin_mix(38, 37, 42, 0);
  skin_tone[SKIN_STONE] = skin_mix(128, 122, 118, 0);
  skin_tone[SKIN_SPORE] = skin_mix(180, 130, 200, 0);
  skin_tone[SKIN_WHITE] = skin_mix(255, 250, 240, 1);
}

unsigned fire_tone(int hue, int heat){
  return skin_tone[SKIN_FIRE(hue, num_clamp(heat, 0, 7))];
}

/* No channel loses more than TINT_MOST: the darkest tones in such parts have only a
 * little more than that, and a field below 0 would take from its neighbour. */
#define WHITE_FIELD 768              /* a channel of glowing white, as tools/packfig.py writes it */
#define TINT_MOST 124
unsigned fire_tint(int hue){
  unsigned t = fire_tone(hue, 5);
  int r = num_max((int)(t >> 20 & 1023) - WHITE_FIELD, -TINT_MOST);
  int g = num_max((int)(t >> 10 & 1023) - WHITE_FIELD, -TINT_MOST);
  int b = num_max((int)(t & 1023) - WHITE_FIELD, -TINT_MOST);
  return ((r << 20) + (g << 10) + b) & ~3;
}

unsigned fire_blaze(int hue, int white, int bright){
  int c[3];
  for (int j = 0; j < 3; j++){
    int v = pure[hue * 3 + j];
    v += (255 - v) * white / 256;
    c[j] = v * v / 255 * bright >> 8;                    /* light, not what a screen is told: far more saturated */
  }
  /* What comes out is this tone, so that no field of the sum falls below 0. */
  return skin_mix(c[0], c[1], c[2], 1) - skin_tone[SKIN_WHITE] & ~3;
}

int fire_part(int hue, int channel){ return lamp[hue * 3 + channel]; }

int fire_ink(int hue){ return inks[hue]; }

int fire_screen(int hue, int heat){ return screens[hue * 8 + num_clamp(heat, 0, 7)]; }

void fire_lamp(int x, int y, int reach, int hue, int strength){
  /* A picture has room for LAMPS of them only. Whatever is too far away to shine on the grid that the light is worked out
   * on (light.h), which goes GRID_ASIDE blocks beyond the picture at most, takes no place from what does. */
  int far = (num_min(reach, LAMP_REACH) + GRID_ASIDE) << BLOCK_SHIFT;
  int dx = (x >> 8) - scene->view.x;
  int dy = (y >> 8) - scene->view.y;
  if (dx < -far || dy < -far || dx > SCREEN_W + far || dy > SCREEN_H + far) return;
  short* l = lamp + hue * 3;
  scene_lamp(x, y, reach, strength * l[0] >> 8, strength * l[1] >> 8, strength * l[2] >> 8);
}
