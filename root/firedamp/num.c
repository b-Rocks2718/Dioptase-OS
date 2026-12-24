/* Arithmetic without floating point; see num.h. */
#include "num.h"

static short sines[TURN];
unsigned num_seed = 1;

int num_min(int a, int b){ return a < b ? a : b; }
int num_max(int a, int b){ return a > b ? a : b; }

int num_bits(int bits){
  int n = 0;
  for (; bits; bits &= bits - 1) n++;
  return n;
}
int num_abs(int a){ return a < 0 ? -a : a; }
int num_clamp(int v, int lo, int hi){ return v < lo ? lo : v > hi ? hi : v; }

void num_init(void){
  /* Bhaskara's formula, good to 1/600: for x of a half turn H,
   * sin = 16 x (H - x) / (5 H H - 4 x (H - x)). */
  for (int x = 0; x < 512; x++){
    int n = x * (512 - x);
    int s = n * 4096 / (81920 - (n >> 2));
    sines[x] = s;
    sines[x + 512] = -s;
  }
}

int num_sin(int angle){ return sines[angle & 1023]; }
int num_cos(int angle){ return sines[(angle + 256) & 1023]; }

int num_root(unsigned n){
  if (n < 2) return n;
  int r = 1 << ((33 - __builtin_clz(n)) >> 1);   /* not less than the root */
  while (1){
    int next = (r + (int)(n / (unsigned)r)) >> 1;
    if (next >= r) return r;
    r = next;
  }
}

int num_length(int x, int y){
  return num_root((unsigned)(x * x) + (unsigned)(y * y));
}

int num_angle(int x, int y){
  int ax = num_abs(x);
  int ay = num_abs(y);
  if (ax == 0 && ay == 0) return 0;
  while (ax > 32767 || ay > 32767){
    ax >>= 1;
    ay >>= 1;
  }
  /* The arc tangent of z = small / large is close to z (128 + 44.5 (1 - z)). */
  int z = ax > ay ? ay * 4096 / ax : ax * 4096 / ay;
  int a = z * (128 * 256 + (44 * 256 + 128) * (4096 - z) / 4096 >> 4) >> 16;
  if (ay > ax) a = 256 - a;
  if (x < 0) a = 512 - a;
  if (y < 0) a = 1024 - a;
  return a & 1023;
}

int num_turn(int a, int b){
  int d = (b - a) & 1023;
  return d > 512 ? d - 1024 : d;
}

int num_toward(int v, int goal, int step){
  if (v < goal) return v + step > goal ? goal : v + step;
  return v - step < goal ? goal : v - step;
}

int num_random(int n){
  num_seed = num_seed * 1664525u + 1013904223u;
  return (int)((num_seed >> 12) % (unsigned)n);
}

int num_spread(int n){
  return num_random(2 * n + 1) - n;
}

/* FNV-1a: each byte is laid in by exclusive or, then the whole is multiplied
 * by the prime 16777619 = 2^24 + 2^8 + 0x93, written as shifts and sums so that
 * nothing but 32-bit unsigned wrapping is asked of the compiler. */
int num_sum(char* text){
  unsigned char* s = (unsigned char*)text;
  unsigned h = 0x811C9DC5;
  while (*s){
    h ^= *s++;
    h += (h << 1) + (h << 4) + (h << 7) + (h << 8) + (h << 24);
  }
  return (int)h;
}
