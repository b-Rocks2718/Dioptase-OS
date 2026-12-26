/* Fixed-point arithmetic shared by the game, the renderer and the tests. */
#include "fx.h"
#include "tables.h"

int fx_sin(int angle){
  int a = angle & 65535;
  int neg = a >= 32768;
  if (neg) a -= 32768;
  if (a > 16384) a = 32768 - a;
  int i = a >> 6;
  int v = sin_table[i];
  v += ((sin_table[i+1] - v) >> 6) * (a & 63);
  return neg ? -v : v;
}

int fx_cos(int angle){
  return fx_sin(angle + 16384);
}

int fx_mul16(int a, int b){
  return (MULH(a, b) << 16) | ((unsigned)(a * b) >> 16);
}

int fx_mul30(int a, int b){
  return (MULH(a, b) << 2) | ((unsigned)(a * b) >> 30);
}

/* The usual small ones. */
int fx_abs(int a){ return a < 0 ? -a : a; }
int fx_min(int a, int b){ return a < b ? a : b; }
int fx_max(int a, int b){ return a > b ? a : b; }

/* What lies nearest to a in lo..hi. */
int fx_clamp(int a, int lo, int hi){
  if (a < lo) return lo;
  if (a > hi) return hi;
  return a;
}

/* Long division: the integer part, then 16 fraction bits in two steps of 8 so
 * that the remainder never overflows for divisors below 2^23. Larger divisors
 * lose low bits that cannot matter at that size. */
int fx_div16(int a, int b){
  int neg = (a ^ b) < 0;
  unsigned n = fx_abs(a);
  unsigned d = fx_abs(b);
  while (d >= 8388608){ d >>= 1; n >>= 1; }
  unsigned q = n / d;
  unsigned r = n - q*d;
  r <<= 8;
  unsigned f = r / d;
  r = (r - f*d) << 8;
  q = (q << 16) + (f << 8) + r / d;
  return neg ? -(int)q : (int)q;
}

int fx_ratio12(int a, int b){
  int neg = (a ^ b) < 0;
  unsigned n = fx_abs(a);
  unsigned d = fx_abs(b);
  unsigned q = n / d;
  if (q >= 262143) return neg ? -1073741824 : 1073741824;
  unsigned r = n - q*d;
  if (d >= 1048576){
    int s = 12 - CLZ(d);
    /* d < 2^(20 + s), so both shifts together make the 12 bits asked for. */
    r = s >= 12 ? r / ((d >> 12) + 1) : (r << (12 - s)) / ((d >> s) + 1);
  } else {
    r = (r << 12) / d;
  }
  q = (q << 12) + r;
  return neg ? -(int)q : (int)q;
}

int fx_isqrt(unsigned a){
  unsigned bit = 1073741824;
  unsigned r = 0;
  while (bit > a) bit >>= 2;
  while (bit){
    if (a >= r + bit){
      a -= r + bit;
      r = (r >> 1) + bit;
    } else {
      r >>= 1;
    }
    bit >>= 2;
  }
  return r;
}

int fx_icbrt(unsigned a){
  unsigned r = 0;
  for (int bit = 1024; bit; bit >>= 1){
    unsigned t = r | bit;
    if (t <= 1625 && t*t*t <= a) r = t;
  }
  return r;
}

int fx_atan2(int y, int x){
  int ax = fx_abs(x);
  int ay = fx_abs(y);
  int hi = ax > ay ? ax : ay;
  int lo = ax > ay ? ay : ax;
  if (hi == 0) return 0;
  while (hi >= 32768){ hi >>= 1; lo >>= 1; }
  int t = (lo << 16) / hi;
  int i = t >> 8;
  int a = atan_table[i] + (((atan_table[i+1] - atan_table[i]) * (t & 255)) >> 8);
  if (ay > ax) a = 16384 - a;
  if (x < 0) a = 32768 - a;
  if (y < 0) a = -a;
  return a & 65535;
}

unsigned fx_rand(unsigned* seed){
  unsigned s = *seed;
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  *seed = s;
  return s;
}
