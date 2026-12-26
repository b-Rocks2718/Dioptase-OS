/* Bit-identical C reference versions of the assembly DSP loops in mix.s, used
 * by host audio rendering (tools/host/listen.c) and by tests/geode2_sound to
 * verify the Dioptase assembly implementations. */
#include "../../fx.h"
#include "../../mix.h"

#ifndef MIX_REF_SYM
#define MIX_REF_SYM(name) name
#endif

/* Multiply a sample by a Q29 resonator coefficient, matching mulh + lsl 3. */
#define TIMES29(k, x) MULH(k, x)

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
