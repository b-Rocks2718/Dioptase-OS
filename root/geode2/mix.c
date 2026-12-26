/* Filter coefficient builders for mix.h, using geode2's 4096-angle fixed-point
 * trigonometry (fx.h) with Q29 resonator coefficients. */
#include "fx.h"
#include "mix.h"

#define UNIT29 536870912

int mix_times29(int a, int b){ return MULH(a, b) << 3; }

/* Approximate exp(-pi * width / RATE) in Q29 via a 4th-order Taylor series. */
static int pole_decay(int width){
  int x = width * 67465;             /* pi / 25000 * 2^29 */
  int x2 = mix_times29(x, x);
  int x3 = mix_times29(x2, x);
  return UNIT29 - x + (x2 >> 1) - mix_times29(x3, 89478485) + (mix_times29(x3, x) >> 5);
}

void mix_tune(struct Pole* p, int f, int width){
  int r = pole_decay(width);
  int ang = (f * ANGLE_COUNT + RATE / 2) / RATE;
  int k = fx_cos(ang) * 16384;       /* 2 * cos in Q29 (fx_cos is Q16) */
  p->c = -mix_times29(r, r);
  p->b = mix_times29(r, k);
  p->a = UNIT29 - p->b - p->c;
}

void mix_band(struct Pole* p, int f, int width){
  mix_tune(p, f, width);
  int ang = (f * ANGLE_COUNT + RATE / 2) / RATE;
  /* Peak gain normalization: approximately (1 - r^2) * sin(w0) in Q29. */
  p->a = mix_times29(UNIT29 + p->c, fx_sin(ang) * 8192);
}
