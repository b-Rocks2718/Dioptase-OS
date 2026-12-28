/* Fixed-point arithmetic for the game, the renderer and the tests. */
#include "fx.h"

short g_sin[5121];

/* The sine by adding angles: (s, c) is turned by a 4096th of a turn again and
 * again in 2.30, once round the first eighth, and the rest mirrored from that,
 * which keeps the error below the last bit kept. */
void fx_init(void){
  int s = 0;
  int c = 1073741824;                /* 1 in 2.30 */
  int ds = 1647098;                  /* sin and 1 - cos of 2 pi / 4096, 2.30 and 2.40 */
  int dc = 1293628;
  for (int i = 0; i <= 512; ++i){
    int a = (s + 32768) >> 16;
    int b = (c + 32768) >> 16;
    g_sin[i] = (short)a;
    g_sin[1024 - i] = (short)b;
    int turned = s + (MULH(c, ds) << 2) - (MULH(s, dc) >> 8);
    c = c - (MULH(s, ds) << 2) - (MULH(c, dc) >> 8);
    s = turned;
  }
  for (int i = 0; i < 1024; ++i) g_sin[1024 + i] = g_sin[1024 - i];
  for (int i = 0; i < 2048; ++i) g_sin[2048 + i] = (short)-g_sin[i];
  for (int i = 0; i <= 1024; ++i) g_sin[4096 + i] = g_sin[i];
}

int fx_mul(int a, int b){ return FXMUL(a, b); }

/* The product as two words, divided bit by bit: rare enough. */
int fx_muldiv(int a, int b, int c){
  int minus = (a ^ b) < 0;
  unsigned ua = (unsigned)fx_abs(a);
  unsigned ub = (unsigned)fx_abs(b);
  unsigned hi = MULHU(ua, ub);
  unsigned lo = ua * ub;
  if (hi == 0) lo = lo / (unsigned)c;
  else {
    unsigned d = (unsigned)c;
    if (hi >= d) lo = 0x7FFFFFFF;
    else for (int i = 0; i < 32; ++i){
      unsigned top = hi >> 31;
      hi = (hi << 1) | (lo >> 31);
      lo <<= 1;
      if (top || hi >= d){
        hi -= d;
        lo |= 1;
      }
    }
  }
  return minus ? -(int)lo : (int)lo;
}

/* The integer part first, then 16 fraction bits in two steps of 8, so that the
 * remainder does not overflow for divisors below 2^23; larger ones lose low
 * bits that cannot matter at that size. */
int fx_div(int a, int b){
  int minus = (a ^ b) < 0;
  unsigned n = (unsigned)fx_abs(a);
  unsigned d = (unsigned)fx_abs(b);
  if (d == 0) return minus ? -0x3FFFFFFF : 0x3FFFFFFF;
  while (d >= 8388608){ d >>= 1; n >>= 1; }
  unsigned q = n / d;
  unsigned r = (n - q * d) << 8;
  unsigned f = r / d;
  r = (r - f * d) << 8;
  q = (q << 16) + (f << 8) + r / d;
  return minus ? -(int)q : (int)q;
}

/* Between two entries of the table in a straight line. */
int fx_sin(int a){
  a &= ANGLE_MASK;
  int i = a >> 4;
  int s = g_sin[i];
  return s + (((g_sin[i + 1] - s) * (a & 15) + 8) >> 4);
}
int fx_cos(int a){ return fx_sin(a + ANGLE_QUARTER); }

/* Halving: the vector is turned towards the x axis by ever smaller angles of the
 * sine table; the last four bits are the sine itself, which is the angle by then. */
int fx_atan2(int y, int x){
  int angle = 0;
  if (x == 0 && y == 0) return 0;
  while (fx_abs(x) > 16383 || fx_abs(y) > 16383){ x >>= 1; y >>= 1; }
  while (fx_abs(x) < 4096 && fx_abs(y) < 4096){ x <<= 1; y <<= 1; }
  if (x < 0){ x = -x; y = -y; angle = 2048; }
  for (int step = 1024; step > 0; step >>= 1){
    int s = g_sin[step];
    int c = g_sin[step + 1024];
    if (y > 0){
      int t = (x * c + y * s) >> 14;
      y = (y * c - x * s) >> 14;
      x = t;
      angle += step;
    } else if (y < 0){
      int t = (x * c - y * s) >> 14;
      y = (y * c + x * s) >> 14;
      x = t;
      angle -= step;
    }
  }
  /* 65536 / 2 pi = 10430.4 angles to a sine of one. */
  return ((angle << 4) + (x > 0 ? y * 10430 / x : 0)) & ANGLE_MASK;
}

unsigned fx_isqrt(unsigned v){
  unsigned root = 0;
  for (unsigned bit = 0x40000000; bit; bit >>= 2){
    if (v >= root + bit){
      v -= root + bit;
      root = (root >> 1) + bit;
    } else root >>= 1;
  }
  return root;
}

int fx_near_hypot(int a, int b){
  a = fx_abs(a);
  b = fx_abs(b);
  return a > b ? a + (b >> 2) + (b >> 3) : b + (a >> 2) + (a >> 3);
}

int fx_hypot(int a, int b){
  int shift = 0;
  a = fx_abs(a);
  b = fx_abs(b);
  while (a > 32767 || b > 32767){ a >>= 1; b >>= 1; shift += 1; }
  return (int)fx_isqrt((unsigned)(a * a) + (unsigned)(b * b)) << shift;
}

/* Halved until the squares fit into a word, so large distances are exact to some thousandths only. */
int fx_hypot3(int a, int b, int c){
  int shift = 0;
  a = fx_abs(a);
  b = fx_abs(b);
  c = fx_abs(c);
  while (a > 32767 || b > 32767 || c > 32767){ a >>= 1; b >>= 1; c >>= 1; shift += 1; }
  return (int)fx_isqrt((unsigned)(a * a) + (unsigned)(b * b) + (unsigned)(c * c)) << shift;
}

int fx_abs(int a){ return a < 0 ? -a : a; }
int fx_min(int a, int b){ return a < b ? a : b; }
int fx_max(int a, int b){ return a > b ? a : b; }
int fx_clamp(int a, int lo, int hi){ return a < lo ? lo : a > hi ? hi : a; }
int fx_turn(int a, int b){ return (int)((unsigned)(b - a) << 16) >> 16; }
int fx_toward(int a, int b, int step){
  if (a < b) return a + step < b ? a + step : b;
  return a - step > b ? a - step : b;
}

unsigned fx_rand(unsigned* seed){
  unsigned v = *seed;
  if (v == 0) v = 2463534242u;
  v ^= v << 13;
  v ^= v >> 17;
  v ^= v << 5;
  *seed = v;
  return v;
}

/* 0 .. n - 1. */
int fx_random(unsigned* seed, int n){ return (int)MULHU(fx_rand(seed), (unsigned)n); }
