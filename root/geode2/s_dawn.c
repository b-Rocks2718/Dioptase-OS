/* The end of a day (s_dawn.h): between falling asleep and waking a picture of the sun that
 * comes up, over it nothing, under it which day it is, how far one has gone since the last
 * morning and what one has had in one's hands for the first time. Any key ends it. */
#include "s_ui.h"
#include "s_dawn.h"

#define LONG 210                     /* ticks */
#define EARLIEST 25                  /* a key before that was meant for something else */
#define MIDDLE 160
#define LINE_Y 104                   /* the horizon */
#define RADIUS 26
#define FOUND_MOST 9
static int left;                     /* ticks it is still there */
static int way_then;                 /* at the last morning: how far one had gone, and what one had had */
static unsigned had_then[16];
static int way;                      /* what is shown */
static short found[FOUND_MOST];
static int found_count;

void dawn_mark(void){
  way_then = sb.count[COUNT_WAY];
  for (int i = 0; i < 16; ++i) had_then[i] = sb.had[i];
  left = 0;
}

void dawn_begin(void){
  way = sb.count[COUNT_WAY] - way_then;
  found_count = 0;
  /* The things that are no blocks say more, so they come first. */
  for (int k = 0; k < ITEM_END && found_count < FOUND_MOST; ++k){
    int i = (k + 256) % ITEM_END;
    if ((sb.had[i >> 5] & ~had_then[i >> 5]) >> (i & 31) & 1) found[found_count++] = (short)i;
  }
  dawn_mark();
  left = LONG;
}

int dawn_tick(struct Input* in){
  if (left > 0) left -= 1;
  if (left > 10 && left < LONG - EARLIEST && in->pressed) left = 10;
  return left > 0;
}

int dawn_shown(void){ return left > 0; }

/* How wide a disc is in a row so far from its middle. */
static int chord(int off, int radius){ return (int)fx_isqrt((unsigned)fx_max(radius * radius - off * off, 0)); }

void dawn_draw(struct Frame* f){
  static short glow[12] = {0x9CF, 0x7AF, 0x69E, 0x68C, 0x66A, 0x758, 0x746, 0x634, 0x533, 0x422, 0x311, 0x211};
  static short sun[4] = {0xCFF, 0x9EF, 0x7DF, 0x5BF};
  if (!left) return;
  /* Nothing else lies over the dark, not even one's own hands. */
  f->flats = 0;
  int t = LONG - left;
  int fade = fx_max(fx_clamp(8 - t / 4, 0, 8), fx_clamp(8 - left, 0, 8));
  if (fade == 8) return;
  /* The sky over the horizon gets lighter from below, and wider. */
  int bright = fx_min(t / 6, 12);
  for (int i = 0; i < bright; ++i){
    int wide = 150 - i * i + bright * 2;
    if (wide > 8) hud_box(f, MIDDLE - wide, LINE_Y - 3 - i * 4, wide * 2, 4, glow[fx_min(i + 12 - bright, 11)], fade);
  }
  /* The sun, as far as it is up. */
  int up = fx_min(t * RADIUS / 110, RADIUS);
  for (int i = 0; i < up; ++i){
    int half = chord(RADIUS - up + i, RADIUS);
    hud_box(f, MIDDLE - half, LINE_Y - 1 - i, half * 2, 1, sun[fx_clamp(3 - (i + RADIUS - up) / 7, 0, 3)], fade);
  }
  hud_box(f, MIDDLE - 130, LINE_Y, 260, 1, 0xDEF, fx_max(fade, 2));
  /* Its light on the water below: strips that get narrower. */
  for (int i = 0; i < 5; ++i){
    int half = fx_max(up - i * 5, 0) + (fx_sin((g_ticks * 30 + i * 900) & ANGLE_MASK) * 3 >> 16);
    if (half > 2) hud_box(f, MIDDLE - half, LINE_Y + 3 + i * 3, half * 2, 1, 0x7BE, fx_max(fade, 2 + i));
  }
  fade = fx_max(fade, fx_clamp(8 - (t - 30) / 4, 0, 8));
  if (fade == 8) return;
  int n = sb.day + 1;
  int wide = hud_width("DAY ") + (n > 99 ? 27 : n > 9 ? 18 : 9);
  int x = MIDDLE - wide / 2;
  ui_large(f, n, x + hud_text(f, x, 132, "DAY ", fade), 132, fade);
  fade = fx_max(fade, fx_clamp(8 - (t - 50) / 4, 0, 8));
  if (fade == 8) return;
  if (way > 0){
    int digits = way > 9999 ? 5 : way > 999 ? 4 : way > 99 ? 3 : way > 9 ? 2 : 1;
    x = MIDDLE - (16 + digits * 9) / 2;
    ui_sign(f, SICON_WAY, x, 153, fade);
    ui_large(f, way, x + 16, 152, fx_max(fade, 2));
  }
  x = MIDDLE - (found_count * 22 - 6) / 2;
  for (int i = 0; i < found_count; ++i){
    /* One after the other. */
    int late = fx_max(fade, fx_clamp(8 - (t - 60 - i * 7) / 3, 0, 8));
    if (late < 8) ui_thing(f, found[i], 0, x + i * 22, 176, late);
  }
}
