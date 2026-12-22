/* Settings for the filters of mix.h. */
#include "fx.h"
#include "mix.h"

#define UNIT29 536870912

int mix_times29(int a, int b){ return MULH(a, b) << 3; }

/* e^(-pi * width / RATE), 29 fraction bits. */
static int decay(int width){
  int x = width * 67465;                         /* pi / RATE * 2^29 */
  int x2 = mix_times29(x, x);
  int x3 = mix_times29(x2, x);
  return UNIT29 - x + (x2 >> 1) - mix_times29(x3, 89478485) + (mix_times29(x3, x) >> 5);
}

void mix_tune(struct Pole* p, int f, int width){
  int r = decay(width);
  int k = fx_cos(f * 2621 / 1000);               /* 65536 / RATE */
  p->c = -mix_times29(r, r);
  p->b = mix_times29(r, k);                      /* k has one bit more: twice */
  p->a = UNIT29 - p->b - p->c;
}

void mix_band(struct Pole* p, int f, int width){
  mix_tune(p, f, width);
  /* What comes through at the top is (1 - r^2) * sin, nearly. */
  p->a = mix_times29(UNIT29 + p->c, fx_sin(f * 2621 / 1000) >> 1);
}

void mix_clear(int* out, int n){
  while (n-- > 0) *out++ = 0;
}
