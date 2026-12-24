/* The loops of mix.s in C, with the same results to the bit, for the
 * development machine (built with -fwrapv: a product that overflows wraps as it
 * does on Dioptase). The guest test firedamp_sound compiles this file under
 * other names and compares it with the assembly. */
#include "../../mix.h"

#ifndef MIX
#define MIX(name) name
#endif

/* Add a recording at any pitch, with straight lines between its samples. */
void MIX(mix_smooth)(int* out, int n, struct Reading* r){
  unsigned frac = r->frac;
  unsigned char* at = r->at;
  int level = r->level;
  while (n-- > 0){
    int b0 = at[0];
    int b1 = at[1];
    int v = (b0 << 23) + (b1 - b0) * (int)(frac >> 9) - (1 << 30);
    *out++ += MULH(v, level);
    unsigned next = frac + r->step_frac;
    at += r->step_int + (next < frac);
    frac = next;
    level += r->slope;
  }
  r->frac = frac;
  r->at = at;
  r->level = level;
}

/* The same with steps instead of lines. */
void MIX(mix_rough)(int* out, int n, struct Reading* r){
  unsigned frac = r->frac;
  unsigned char* at = r->at;
  int level = r->level;
  while (n-- > 0){
    *out++ += MULH((at[0] - 128) << 23, level);
    unsigned next = frac + r->step_frac;
    at += r->step_int + (next < frac);
    frac = next;
    level += r->slope;
  }
  r->frac = frac;
  r->at = at;
  r->level = level;
}

/* A signal times a coefficient with 29 fraction bits. */
#define TIMES(k, x) MULH(k, x)

/* A resonance of two poles. */
void MIX(mix_pole)(int* out, int* in, int n, struct Pole* p){
  int y1 = p->y1;
  int y2 = p->y2;
  while (n-- > 0){
    int y = (TIMES(p->a, *in++) + TIMES(p->b, y1) + TIMES(p->c, y2)) << 3;
    y2 = y1;
    y1 = y;
    *out++ = y;
  }
  p->y1 = y1;
  p->y2 = y2;
}

/* The same, added to what is there. */
void MIX(mix_pole_add)(int* out, int* in, int n, struct Pole* p){
  int y1 = p->y1;
  int y2 = p->y2;
  while (n-- > 0){
    int y = (TIMES(p->a, *in++) + TIMES(p->b, y1) + TIMES(p->c, y2)) << 3;
    y2 = y1;
    y1 = y;
    *out++ += y;
  }
  p->y1 = y1;
  p->y2 = y2;
}

/* A pair of zeros and a pair of poles, in place. */
void MIX(mix_pair)(int* buf, int n, struct Pair* p){
  while (n-- > 0){
    int x = *buf;
    int z = (x >> 3) + TIMES(p->bz, p->x1) + TIMES(p->cz, p->x2);
    int y = (TIMES(p->k, z << 3) + TIMES(p->bp, p->y1) + TIMES(p->cp, p->y2)) << 3;
    p->x2 = p->x1;
    p->x1 = x;
    p->y2 = p->y1;
    p->y1 = y;
    *buf++ = y;
  }
}

/* Add noise whose level changes evenly. Returns the seed to go on with. */
int MIX(mix_noise)(int* out, int n, int seed, int level, int slope){
  unsigned s = seed;
  while (n-- > 0){
    s = s * 1664525u + 1013904223u;
    *out++ = ((int)s >> 16) * (level >> 12);
    level += slope;
  }
  return s;
}

/* Add a tone out of a table of 1024 samples. */
void MIX(mix_wave)(int* out, int n, struct Tone* t, int* table){
  unsigned phase = t->phase;
  int level = t->level;
  while (n-- > 0){
    *out++ += table[phase >> 22] * (level >> 12);
    phase += t->step;
    level += t->slope;
  }
  t->phase = phase;
  t->level = level;
}

/* The voice before its throat: pulses out of a table, with breath in them. */
void MIX(mix_glottis)(int* out, int n, struct Glottis* g, int* table){
  unsigned phase = g->phase;
  int level = g->level;
  int breath = g->breath;
  unsigned seed = g->seed;
  int last = g->last;
  while (n-- > 0){
    int* e = table + 2 * (phase >> 22);
    int pulse = e[0] * (level >> 12);
    int share = ((e[1] * g->puff) >> 12) + g->steady;
    seed = seed * 1664525u + 1013904223u;
    int noise = (int)seed >> 16;
    int d = ((noise - last) * share) >> 12;
    last = noise;
    *out++ = pulse + d * (breath >> 12);
    phase += g->step;
    level += g->slope;
    breath += g->breath_slope;
  }
  g->phase = phase;
  g->level = level;
  g->breath = breath;
  g->seed = seed;
  g->last = last;
}

/* Add one buffer to another, with a gain in 1/4096. */
void MIX(mix_add)(int* out, int* in, int n, int gain){
  while (n-- > 0) *out++ += (*in++ >> 12) * gain;
}

/* An echo that gets duller each time it comes back. */
void MIX(mix_comb)(int* buf, int n, struct Comb* c){
  int at = c->at;
  int low = c->low;
  while (n-- > 0){
    int d = c->line[(at - c->delay) & (COMB_LINE - 1)];
    low += MULH(d - low, c->damp) << 1;
    int y = *buf + (MULH(low, c->gain) << 1);
    c->line[at] = y;
    *buf++ = y;
    at = (at + 1) & (COMB_LINE - 1);
  }
  c->at = at;
  c->low = low;
}

/* The room around everything: four echoes that feed each other, one sample of theirs for two. */
void MIX(mix_room)(int* out, int* in, int n, struct Room* r){
  int at = r->at;
  int last = r->last;
  for (; n > 0; n -= 2){
    int v[4];
    for (int k = 0; k < 4; k++){
      int x = r->line[k][(at - r->delay[k]) & (ROOM_LINE - 1)];
      r->low[k] += ((x - r->low[k]) * r->damp) >> 15;
      v[k] = r->low[k];
    }
    /* The pair, as one sample of the room. */
    int x = (in[0] >> 16) + (in[1] >> 16);
    in += 2;
    int a = v[0] + v[1];
    int b = v[0] - v[1];
    int c = v[2] + v[3];
    int d = v[2] - v[3];
    int echo = (b + c) * r->wet;
    out[0] += (last >> 1) + (echo >> 1);
    out[1] += echo;
    out += 2;
    last = echo;
    r->line[0][at] = x + (((a + c) * r->gain) >> 16);
    r->line[1][at] = x + (((b + d) * r->gain) >> 16);
    r->line[2][at] = (((a - c) * r->gain) >> 16) - x;
    r->line[3][at] = ((b - d) * r->gain) >> 16;
    at = (at + 1) & (ROOM_LINE - 1);
  }
  r->at = at;
  r->last = last;
}

/* From half the rate of the device to all of it. */
void MIX(mix_up)(int* out, int* in, int n, int* held){
  /* w0 .. w4: the five samples before x. Each sum of a pair loses 5 bits
   * before it is weighed, so that 178 times one stays within 32 bits; the
   * device keeps only the top 16 of 28 anyway. */
  int w0 = held[0];
  int w1 = held[1];
  int w2 = held[2];
  int w3 = held[3];
  int w4 = held[4];
  while (n-- > 0){
    int x = *in++;
    int mid = 150 * ((w2 + w3) >> 5) - 25 * ((w1 + w4) >> 5) + 3 * ((w0 + x) >> 5);
    out[0] = mid >> 3;
    out[1] = w3;
    out += 2;
    w0 = w1;
    w1 = w2;
    w2 = w3;
    w3 = w4;
    w4 = x;
  }
  held[0] = w0;
  held[1] = w1;
  held[2] = w2;
  held[3] = w3;
  held[4] = w4;
}

/* Into the samples of the device, cut off at its limits. */
void MIX(mix_out)(short* pcm, int* in, int n){
  while (n-- > 0){
    int x = *in++ >> 12;
    if (x > 32767) x = 32767;
    if (x < -32767) x = -32767;
    *pcm++ = (short)x;
  }
}

/* Silence. */
void MIX(mix_clear)(int* out, int n){
  while (n-- > 0) *out++ = 0;
}
