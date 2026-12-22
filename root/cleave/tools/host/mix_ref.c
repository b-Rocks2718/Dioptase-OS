/* The loops of mix.s in C, with the same results bit for bit; see span_ref.c
 * for how they are used. */
#include "../../fx.h"
#include "../../mix.h"

#ifndef SPAN
#define SPAN(name) name
#endif

/* A signal times a coefficient with 29 fraction bits. */
#define TIMES(k, x) MULH(k, x)

void SPAN(mix_pole)(int* out, int* in, int n, struct Pole* p){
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

void SPAN(mix_pole_add)(int* out, int* in, int n, struct Pole* p){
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

void SPAN(mix_pair)(int* buf, int n, struct Pair* p){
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

int SPAN(mix_noise)(int* out, int n, int seed, int level, int slope){
  unsigned s = seed;
  while (n-- > 0){
    s = s * 1664525u + 1013904223u;
    *out++ = ((int)s >> 16) * (level >> 12);
    level += slope;
  }
  return s;
}

void SPAN(mix_wave)(int* out, int n, struct Tone* t, int* table){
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

void SPAN(mix_tone)(int* out, int n, struct Tone* t, int* table){
  unsigned phase = t->phase;
  unsigned mphase = t->mphase;
  int level = t->level;
  while (n-- > 0){
    unsigned at = phase + (unsigned)table[mphase >> 22] * (unsigned)t->depth;
    *out++ += table[at >> 22] * (level >> 12);
    phase += t->step;
    mphase += t->mstep;
    level += t->slope;
  }
  t->phase = phase;
  t->mphase = mphase;
  t->level = level;
}

void SPAN(mix_add)(int* out, int* in, int n, int gain){
  while (n-- > 0) *out++ += (*in++ >> 12) * gain;
}

void SPAN(mix_room)(int* out, int* in, int n, struct Room* r){
  int at = r->at;
  while (n-- > 0){
    int v[4];
    for (int k = 0; k < 4; k++){
      /* The lines have 16 bits: full scale is 4096 in them, since echoes
       * add up. */
      int x = r->line[k][(at - r->delay[k]) & (ROOM_LINE - 1)];
      r->low[k] += ((x - r->low[k]) * r->damp) >> 15;
      v[k] = r->low[k];
    }
    int x = *in++ >> 15;
    int a = v[0] + v[1];
    int b = v[0] - v[1];
    int c = v[2] + v[3];
    int d = v[2] - v[3];
    r->line[0][at] = x + (((a + c) * r->gain) >> 16);
    r->line[1][at] = x + (((b + d) * r->gain) >> 16);
    r->line[2][at] = (((a - c) * r->gain) >> 16) - x;
    r->line[3][at] = ((b - d) * r->gain) >> 16;
    *out++ += (v[0] - v[1] + v[2] + v[3]) << 13;
    at = (at + 1) & (ROOM_LINE - 1);
  }
  r->at = at;
}

void SPAN(mix_down)(int* out, int* in, int n){
  while (n-- > 0){
    *out++ = (in[0] >> 1) + (in[1] >> 1);
    in += 2;
  }
}

int SPAN(mix_up)(int* out, int* in, int n, int last){
  while (n-- > 0){
    int x = *in++;
    out[0] += (last >> 1) + (x >> 1);
    out[1] += x;
    out += 2;
    last = x;
  }
  return last;
}

void SPAN(mix_out)(short* pcm, int* in, int n){
  while (n-- > 0){
    int x = *in++ >> 12;
    if (x > 32767) x = 32767;
    if (x < -32767) x = -32767;
    *pcm++ = x;
  }
}
