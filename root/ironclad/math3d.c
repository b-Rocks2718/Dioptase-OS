#include "ironclad.h"

/*
 * Fixed-point 3D linear algebra, trigonometry, square roots, and RNG.
 * Exploits the Dioptase isa-arith extensions (__builtin_mulh, __builtin_clz,
 * hardware mul/div/divu, and cmov-friendly conditionals).
 */

static int sin_table[ANGLE_COUNT];

/* Multiply two signed 16.16 fixed-point numbers without 32-bit overflow. */
int fixmul(int a, int b) {
  return (__builtin_mulh(a, b) << 16) | (int)((unsigned)(a * b) >> 16);
}

/* Divide signed 16.16 `a` by `b`, scaling dynamically via clz to avoid overflow. */
int fixdiv(int a, int b) {
  if (b == 0) return a < 0 ? -0x7FFFFFFF : 0x7FFFFFFF;
  int neg = (a ^ b) < 0;
  unsigned ua = a < 0 ? (unsigned)(-a) : (unsigned)a;
  unsigned ub = b < 0 ? (unsigned)(-b) : (unsigned)b;
  if (ua == 0) return 0;

  int lz = __builtin_clz(ua);
  int shift_l = lz > 1 ? lz - 1 : 0;
  if (shift_l > 16) shift_l = 16;
  int shift_r = 16 - shift_l;
  unsigned den = ub >> shift_r;
  if (den == 0) return neg ? -0x7FFFFFFF : 0x7FFFFFFF;

  unsigned q = (ua << shift_l) / den;
  if (q > 0x7FFFFFFFu) q = 0x7FFFFFFFu;
  return neg ? -(int)q : (int)q;
}

/* Build the 4096-entry 16.16 sine lookup table using a 9th-order Taylor series. */
void math3d_init(void) {
  /* pi/2 in 16.16 fixed point is 102944 (1.57080078125 * 65536). */
  for (int i = 0; i <= ANGLE_QUARTER; ++i) {
    int x = (i * 102944) >> 10;
    int x2 = fixmul(x, x);
    int x3 = fixmul(x2, x);
    int x5 = fixmul(x3, x2);
    int x7 = fixmul(x5, x2);
    int x9 = fixmul(x7, x2);
    int s = x - (x3 / 6) + (x5 / 120) - (x7 / 5040) + (x9 / 362880);
    if (i == 0) s = 0;
    if (i == ANGLE_QUARTER || s > FIX_ONE) s = FIX_ONE;
    if (i < ANGLE_QUARTER) {
      sin_table[i] = s;
      sin_table[ANGLE_HALF - i] = s;
      sin_table[ANGLE_HALF + i] = -s;
      if (i > 0) sin_table[ANGLE_COUNT - i] = -s;
    } else {
      sin_table[ANGLE_QUARTER] = FIX_ONE;
      sin_table[ANGLE_HALF + ANGLE_QUARTER] = -FIX_ONE;
    }
  }
  sin_table[ANGLE_HALF] = 0;
}

/* Sine of a 12-bit angle (4096 = full turn), returning 16.16 in [-65536, 65536]. */
int isin(int angle) {
  return sin_table[angle & ANGLE_MASK];
}

/* Cosine of a 12-bit angle, returning 16.16 in [-65536, 65536]. */
int icos(int angle) {
  return sin_table[(angle + ANGLE_QUARTER) & ANGLE_MASK];
}

/* Octant rational atan2 returning a 12-bit angle in [0, 4095], 0 along +X. */
int iatan2(int y, int x) {
  if (x == 0 && y == 0) return 0;
  int ax = x < 0 ? -x : x;
  int ay = y < 0 ? -y : y;
  int angle;
  if (ax >= ay) {
    /* r = ay / ax in [0, 1] (scaled to 0..1024). atan(r) ~= r*(668 - 156*r)/512. */
    int r = (int)(((unsigned)(ay >> 2) << 10) / (unsigned)((ax >> 2) > 0 ? (ax >> 2) : 1));
    if (r > 1024) r = 1024;
    angle = (r * (668 - ((156 * r) >> 10))) >> 10;
  } else {
    int r = (int)(((unsigned)(ax >> 2) << 10) / (unsigned)((ay >> 2) > 0 ? (ay >> 2) : 1));
    if (r > 1024) r = 1024;
    angle = ANGLE_QUARTER - ((r * (668 - ((156 * r) >> 10))) >> 10);
  }
  if (x < 0) angle = ANGLE_HALF - angle;
  if (y < 0) angle = -angle;
  return angle & ANGLE_MASK;
}

/* Exact-converging integer square root using clz initial seed + 4 Newton steps. */
int isqrt32(unsigned x) {
  if (x == 0) return 0;
  int shift = ((31 - __builtin_clz(x)) >> 1) + 1;
  unsigned g = 1u << shift;
  g = (g + x / g) >> 1;
  g = (g + x / g) >> 1;
  g = (g + x / g) >> 1;
  g = (g + x / g) >> 1;
  if (g * g > x) --g;
  return (int)g;
}

/* 3D Euclidean length of a 16.16 vector without overflow up to +-2048 units. */
int vec3_len(int dx, int dy, int dz) {
  int ax = dx < 0 ? -dx : dx;
  int ay = dy < 0 ? -dy : dy;
  int az = dz < 0 ? -dz : dz;
  int m = ax;
  if (ay > m) m = ay;
  if (az > m) m = az;
  if (m == 0) return 0;

  /* Scale components so max component sits around 16384 (squares < 3*2^28). */
  int lz = __builtin_clz((unsigned)m);
  int shift = 17 - lz;
  unsigned sx, sy, sz;
  if (shift > 0) {
    sx = (unsigned)(ax >> shift);
    sy = (unsigned)(ay >> shift);
    sz = (unsigned)(az >> shift);
    int r = isqrt32(sx * sx + sy * sy + sz * sz);
    return r << shift;
  } else {
    int lsh = -shift;
    sx = (unsigned)(ax << lsh);
    sy = (unsigned)(ay << lsh);
    sz = (unsigned)(az << lsh);
    int r = isqrt32(sx * sx + sy * sy + sz * sz);
    return r >> lsh;
  }
}

/* Normalize `*v` in place to unit length (FIX_ONE = 65536). */
void vec3_normalize(struct Vec3* v) {
  int len = vec3_len(v->x, v->y, v->z);
  if (len <= 0) {
    v->x = 0;
    v->y = FIX_ONE;
    v->z = 0;
    return;
  }
  v->x = fixdiv(v->x, len);
  v->y = fixdiv(v->y, len);
  v->z = fixdiv(v->z, len);
}

/* Build a local-to-world 3x3 rotation matrix from yaw (Y), pitch (X), roll (Z).
 * At (0,0,0): +X = right, +Y = up, +Z = forward. */
void mat3_from_euler(struct Mat3* out, int yaw, int pitch, int roll) {
  int cy = icos(yaw), sy = isin(yaw);
  int cp = icos(pitch), sp = isin(pitch);
  int cr = icos(roll), sr = isin(roll);

  /* Forward (+Z column): (sy*cp, sp, cy*cp) */
  int fx = fixmul(sy, cp);
  int fy = sp;
  int fz = fixmul(cy, cp);

  /* Unrolled right (+X): (cy, 0, -sy); unrolled up (+Y): (-sy*sp, cp, -cy*sp) */
  int rx0 = cy;
  int rz0 = -sy;
  int ux0 = -fixmul(sy, sp);
  int uy0 = cp;
  int uz0 = -fixmul(cy, sp);

  /* Apply roll around forward axis: R = cr*R0 + sr*U0, U = -sr*R0 + cr*U0 */
  int rx = fixmul(cr, rx0) + fixmul(sr, ux0);
  int ry = fixmul(sr, uy0);
  int rz = fixmul(cr, rz0) + fixmul(sr, uz0);

  int ux = -fixmul(sr, rx0) + fixmul(cr, ux0);
  int uy = fixmul(cr, uy0);
  int uz = -fixmul(sr, rz0) + fixmul(cr, uz0);

  /* Columns are Right, Up, Forward so m * local_vec = world_vec. */
  out->m[0][0] = rx; out->m[0][1] = ux; out->m[0][2] = fx;
  out->m[1][0] = ry; out->m[1][1] = uy; out->m[1][2] = fy;
  out->m[2][0] = rz; out->m[2][1] = uz; out->m[2][2] = fz;
}

/* Transpose a 3x3 rotation matrix (computing its inverse for orthonormal bases). */
void mat3_transpose(struct Mat3* out, const struct Mat3* in) {
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) {
      out->m[r][c] = in->m[c][r];
    }
  }
}

/* Multiply two 3x3 16.16 rotation matrices (`out = a * b`). */
void mat3_mul(struct Mat3* out, const struct Mat3* a, const struct Mat3* b) {
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) {
      out->m[r][c] = fixmul(a->m[r][0], b->m[0][c]) +
                     fixmul(a->m[r][1], b->m[1][c]) +
                     fixmul(a->m[r][2], b->m[2][c]);
    }
  }
}

/* Transform vector `v` by 3x3 matrix `m` using 16.16 fixed-point products. */
struct Vec3 mat3_mul_vec(const struct Mat3* m, struct Vec3 v) {
  struct Vec3 r;
  r.x = fixmul(m->m[0][0], v.x) + fixmul(m->m[0][1], v.y) + fixmul(m->m[0][2], v.z);
  r.y = fixmul(m->m[1][0], v.x) + fixmul(m->m[1][1], v.y) + fixmul(m->m[1][2], v.z);
  r.z = fixmul(m->m[2][0], v.x) + fixmul(m->m[2][1], v.y) + fixmul(m->m[2][2], v.z);
  return r;
}

/* Xorshift32 pseudo-random generator for procedural terrain and combat FX. */
unsigned rng_next(unsigned* state) {
  unsigned x = *state;
  if (x == 0) x = 0x9E3779B9u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *state = x;
  return x;
}

/* Uniform pseudo-random integer in inclusive range [lo, hi]. */
int rng_range(unsigned* state, int lo, int hi) {
  if (hi <= lo) return lo;
  unsigned span = (unsigned)(hi - lo + 1);
  return lo + (int)(rng_next(state) % span);
}
