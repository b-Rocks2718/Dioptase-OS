#ifndef FX_H
#define FX_H

/* Fixed point and angles. Lengths are 16.16, a block is 65536; a turn has 4096
 * angles. bcc reaches the high half of a product through its builtins, gcc on
 * the development machine through 64-bit arithmetic; both give the same bits,
 * which the tests rely on. */

#ifndef NULL
#define NULL 0
#endif

#define FIX_SHIFT 16
#define FIX_ONE 65536
#define FIX_HALF 32768
#define FIX_MASK 65535
#define ANGLE_COUNT 4096
#define ANGLE_MASK 4095
#define ANGLE_QUARTER 1024
#define SIN_TO_FIX 2                 /* g_sin is 2.14; shifted by this, 16.16 */
#define FX_RECIP_MAX 0x3FFFFFFF

#ifdef GEO_HOST
#define MULH(a, b) ((int)(((long long)(int)(a) * (long long)(int)(b)) >> 32))
#define MULHU(a, b) ((unsigned)(((unsigned long long)(unsigned)(a) * (unsigned)(b)) >> 32))
#else
#define MULH(a, b) __builtin_mulh(a, b)
#define MULHU(a, b) __builtin_mulhu(a, b)
#endif
/* (a * b) >> 16 where a call would cost too much; a and b are looked at twice. */
#define FXMUL(a, b) ((int)(((unsigned)MULH(a, b) << 16) | ((unsigned)((a) * (b)) >> 16)))

/* sin in 2.14, for five quarters of a turn: g_sin[a + ANGLE_QUARTER] is cos. */
extern short g_sin[5120];

/* Fill g_sin. First of all calls. */
void fx_init(void);
int fx_mul(int a, int b);
/* 2^32 / a for a > 0, rounded down: the reciprocal of a 16.16 number. */
int fx_recip(int a);
/* a / b in 16.16, for quotients that fit. */
int fx_div(int a, int b);
int fx_sin(int a);
int fx_cos(int a);
/* The angle, 0..ANGLE_MASK, whose cosine goes along x and whose sine along y. */
int fx_atan2(int y, int x);
unsigned fx_isqrt(unsigned v);
/* The length of (a, b), at most 7 percent wrong. */
int fx_near_hypot(int a, int b);
/* The length of (a, b) in 16.16, for lengths up to some thousand blocks. */
int fx_hypot(int a, int b);
int fx_abs(int a);
int fx_min(int a, int b);
int fx_max(int a, int b);
int fx_clamp(int a, int lo, int hi);
/* Next number of the generator whose state is *seed, and one below n. */
unsigned fx_rand(unsigned* seed);
int fx_random(unsigned* seed, int n);

#endif
