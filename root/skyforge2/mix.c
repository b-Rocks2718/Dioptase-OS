/* Fixed-point trigonometry, second-order filter coefficient builders, and
 * bit-identical C reference DSP loops for SKYFORGE 2 sound.
 *
 * On Dioptase-OS (bcc), mix.s supplies the fast assembly DSP loops while this
 * file supplies only the trig and filter setup. On the host (-DSKYFORGE_HOST
 * or -DHOST_BUILD) or when compiled with -DMIX_REF_ONLY for guest verification
 * tests, this file also supplies the exact C twins of every loop in mix.s. */
#include "mix.h"

#define UNIT29 536870912

#ifndef MIX_REF_ONLY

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

/* FNV-1a 32-bit hash over (who, text) treating '\n' as ' '. */
unsigned mix_line_hash(int who, char* text){
  unsigned h = 2166136261u;
  h = (h ^ (unsigned)(who & 255)) * 16777619u;
  if (text){
    for (int i = 0; text[i]; i++){
      unsigned c = (unsigned)(unsigned char)text[i];
      if (c == '\n') c = ' ';
      h = (h ^ c) * 16777619u;
    }
  }
  return h;
}

#endif

#ifdef SKYFORGE_HOST
#define MIX_BUILD_REF 1
#endif
#ifdef HOST_BUILD
#define MIX_BUILD_REF 1
#endif
#ifdef MIX_REF_ONLY
#define MIX_BUILD_REF 1
#endif

#ifdef MIX_BUILD_REF

#ifndef MIX_REF_SYM
#define MIX_REF_SYM(name) name
#endif

/* Multiply a sample by a Q29 resonator coefficient, matching mulh + lsl 3. */
#define TIMES29(k, x) MIX_MULH(k, x)

/* Second-order all-pole filter overwriting out. */
void MIX_REF_SYM(mix_pole)(int* out, int* in, int n, struct Pole* p){
  int y1 = p->y1;
  int y2 = p->y2;
  while (n-- > 0){
    int y = (TIMES29(p->a, *in++) + TIMES29(p->b, y1) + TIMES29(p->c, y2)) << 3;
    y2 = y1;
    y1 = y;
    *out++ = y;
  }
  p->y1 = y1;
  p->y2 = y2;
}

/* Second-order all-pole filter accumulating into out. */
void MIX_REF_SYM(mix_pole_add)(int* out, int* in, int n, struct Pole* p){
  int y1 = p->y1;
  int y2 = p->y2;
  while (n-- > 0){
    int y = (TIMES29(p->a, *in++) + TIMES29(p->b, y1) + TIMES29(p->c, y2)) << 3;
    y2 = y1;
    y1 = y;
    *out++ += y;
  }
  p->y1 = y1;
  p->y2 = y2;
}

/* White noise from a 32-bit LCG scaled by a ramping Q12 envelope. */
int MIX_REF_SYM(mix_noise)(int* out, int n, int seed, int level, int slope){
  unsigned s = (unsigned)seed;
  while (n-- > 0){
    s = s * 1664525u + 1013904223u;
    *out++ = ((int)s >> 16) * (level >> 12);
    level += slope;
  }
  return (int)s;
}

/* Accumulate a 1024-entry wavetable oscillator into out. */
void MIX_REF_SYM(mix_wave)(int* out, int n, struct Tone* t, int* table){
  unsigned phase = (unsigned)t->phase;
  int level = t->level;
  while (n-- > 0){
    *out++ += table[phase >> 22] * (level >> 12);
    phase += (unsigned)t->step;
    level += t->slope;
  }
  t->phase = (int)phase;
  t->level = level;
}

/* Accumulate a two-operator phase-modulated sine oscillator into out. */
void MIX_REF_SYM(mix_tone)(int* out, int n, struct Tone* t, int* table){
  unsigned phase = (unsigned)t->phase;
  unsigned mphase = (unsigned)t->mphase;
  int level = t->level;
  while (n-- > 0){
    unsigned at = phase + (unsigned)table[mphase >> 22] * (unsigned)t->depth;
    *out++ += table[at >> 22] * (level >> 12);
    phase += (unsigned)t->step;
    mphase += (unsigned)t->mstep;
    level += t->slope;
  }
  t->phase = (int)phase;
  t->mphase = (int)mphase;
  t->level = level;
}

/* Accumulate in * gain (Q12) into out. */
void MIX_REF_SYM(mix_add)(int* out, int* in, int n, int gain){
  while (n-- > 0) *out++ += (*in++ >> 12) * gain;
}

/* Four-line Hadamard FDN reverberator at half rate. */
void MIX_REF_SYM(mix_room)(int* out, int* in, int n, struct Room* r){
  int at = r->at;
  while (n-- > 0){
    int v[4];
    for (int k = 0; k < 4; k++){
      int x = r->line[k][(at - r->delay[k]) & (ROOM_LINE - 1)];
      r->low[k] += ((x - r->low[k]) * r->damp) >> 15;
      v[k] = r->low[k];
    }
    int x = *in++ >> 15;
    int a = v[0] + v[1];
    int b = v[0] - v[1];
    int c = v[2] + v[3];
    int d = v[2] - v[3];
    r->line[0][at] = (short)(x + (((a + c) * r->gain) >> 16));
    r->line[1][at] = (short)(x + (((b + d) * r->gain) >> 16));
    r->line[2][at] = (short)((((a - c) * r->gain) >> 16) - x);
    r->line[3][at] = (short)(((b - d) * r->gain) >> 16);
    *out++ += (v[0] - v[1] + v[2] + v[3]) << 13;
    at = (at + 1) & (ROOM_LINE - 1);
  }
  r->at = at;
}

/* Linearly upsample half-rate samples into full-rate out, overwriting out. */
int MIX_REF_SYM(mix_up_set)(int* out, int* in, int n, int last){
  while (n-- > 0){
    int x = *in++;
    out[0] = (last >> 1) + (x >> 1);
    out[1] = x;
    out += 2;
    last = x;
  }
  return last;
}

/* Quantize and clip Q27 samples to signed 16-bit PCM. */
void MIX_REF_SYM(mix_out)(short* pcm, int* in, int n){
  while (n-- > 0){
    int x = *in++ >> 12;
    if (x > 32767) x = 32767;
    if (x < -32767) x = -32767;
    *pcm++ = (short)x;
  }
}

/* Fill out with n zeroes. */
void MIX_REF_SYM(mix_clear)(int* out, int n){
  while (n-- > 0) *out++ = 0;
}

/* Largest magnitude across n samples, treating INT_MIN as 0 like mix.s. */
int MIX_REF_SYM(mix_peak)(int* in, int n){
  int top = 0;
  while (n-- > 0){
    int x = *in++;
    int minus = (int)(0u - (unsigned)x);
    if (x < minus) x = minus;
    if (top < x) top = x;
  }
  return top;
}

#endif
