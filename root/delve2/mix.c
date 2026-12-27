/* Fixed-point trigonometry and filter coefficient builders for DELVE 2 sound.
 * Uses pure integer arithmetic (bit-identical on bcc and host gcc) to build a
 * 4096-angle sine table and Q29 second-order resonator coefficients. */
#include "mix.h"

#define UNIT29 536870912

static short trig_sin[5120];

/* Build the 4096-angle 2.14 sine table by 2.30 angle-addition over one octant
 * and mirroring across quadrants, keeping error under one LSB. */
void mix_init_trig(void){
  if (trig_sin[MIX_ANGLE_QUARTER] != 0) return;
  int s = 0;
  int c = 1073741824;                /* 1.0 in 2.30 */
  int ds = 1647098;                  /* sin(2*pi/4096) in 2.30 */
  int dc = 1293628;                  /* (1 - cos(2*pi/4096)) in 2.40 */
  for (int i = 0; i <= 512; ++i){
    int a = (s + 32768) >> 16;
    int b = (c + 32768) >> 16;
    trig_sin[i] = (short)a;
    trig_sin[1024 - i] = (short)b;
    int turned = s + (MIX_MULH(c, ds) << 2) - (MIX_MULH(s, dc) >> 8);
    c = c - (MIX_MULH(s, ds) << 2) - (MIX_MULH(c, dc) >> 8);
    s = turned;
  }
  for (int i = 0; i < 1024; ++i) trig_sin[1024 + i] = trig_sin[1024 - i];
  for (int i = 0; i < 2048; ++i) trig_sin[2048 + i] = (short)-trig_sin[i];
  for (int i = 0; i < 1024; ++i) trig_sin[4096 + i] = trig_sin[i];
}

int mix_sin(int angle){ return trig_sin[angle & MIX_ANGLE_MASK] << 2; }
int mix_cos(int angle){ return trig_sin[(angle & MIX_ANGLE_MASK) + MIX_ANGLE_QUARTER] << 2; }

int mix_times29(int a, int b){ return MIX_MULH(a, b) << 3; }

/* Approximate exp(-pi * width / RATE) in Q29 via a 4th-order Taylor series. */
static int pole_decay(int width){
  int x = width * 67465;             /* pi / 25000 * 2^29 */
  int x2 = mix_times29(x, x);
  int x3 = mix_times29(x2, x);
  return UNIT29 - x + (x2 >> 1) - mix_times29(x3, 89478485) + (mix_times29(x3, x) >> 5);
}

void mix_tune(struct Pole* p, int f, int width){
  int r = pole_decay(width);
  int ang = (f * MIX_ANGLE_COUNT + RATE / 2) / RATE;
  int k = mix_cos(ang) * 16384;      /* 2 * cos in Q29 (mix_cos is Q16) */
  p->c = -mix_times29(r, r);
  p->b = mix_times29(r, k);
  p->a = UNIT29 - p->b - p->c;
}

void mix_band(struct Pole* p, int f, int width){
  mix_tune(p, f, width);
  int ang = (f * MIX_ANGLE_COUNT + RATE / 2) / RATE;
  /* Peak gain normalization: approximately (1 - r^2) * sin(w0) in Q29. */
  p->a = mix_times29(UNIT29 + p->c, mix_sin(ang) * 8192);
}
