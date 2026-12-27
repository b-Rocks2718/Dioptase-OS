#ifndef FX_H
#define FX_H

/* Fixed point and angles. Lengths are 16.16 metres in the game and units of 1/256 m in
 * the files of regions; directions are 2.14; a turn has 65536 angles, 0 is east (x) and a
 * quarter further is north (y). bcc reaches the high half of a product through its
 * builtins, gcc on the development machine through 64-bit arithmetic; both give the same
 * bits, which the tests rely on. */

#ifndef NULL
#define NULL 0
#endif

#define FIX_ONE 65536
#define FIX_HALF 32768
#define FIX_MASK 65535
#define ANGLE_TURN 65536
#define ANGLE_HALF 32768
#define ANGLE_QUARTER 16384
#define ANGLE_MASK 65535
#define DIR_ONE 16384                /* 1 in 2.14 */
#define DEGREES(n) ((n) * 65536 / 360)

/* Metres and centimetres in 16.16. */
#define M(n) ((n) * 65536)
#define CM(n) ((n) * 65536 / 100)
/* 16.16 metres to units and back. */
#define TO_UNITS(a) ((a) >> 8)
#define FROM_UNITS(a) ((a) * 256)

#ifdef DELVE_HOST
#define MULH(a, b) ((int)(((long long)(int)(a) * (long long)(int)(b)) >> 32))
#define MULHU(a, b) ((unsigned)(((unsigned long long)(unsigned)(a) * (unsigned)(b)) >> 32))
#define CLZ(a) ((unsigned)(a) ? __builtin_clz((unsigned)(a)) : 32)
#define CTZ(a) ((unsigned)(a) ? __builtin_ctz((unsigned)(a)) : 32)
#else
#define MULH(a, b) __builtin_mulh(a, b)
#define MULHU(a, b) __builtin_mulhu(a, b)
#define CLZ(a) __builtin_clz(a)
#define CTZ(a) __builtin_ctz(a)
#endif
/* (a * b) >> 16 where a call would cost too much; a and b are looked at twice. */
#define FXMUL(a, b) ((int)(((unsigned)MULH(a, b) << 16) | ((unsigned)((a) * (b)) >> 16)))
/* A length times a direction. */
#define BYDIR(a, d) FXMUL(a, (d) << 2)

#define SIN_STEPS 4096
/* sin in 2.14, for five quarters of a turn and one more entry. */
extern short g_sin[5121];

/* Fill g_sin. First of all calls. */
void fx_init(void);
int fx_mul(int a, int b);
/* a * b / c without overflow in between, for results that fit; c > 0. */
int fx_muldiv(int a, int b, int c);
/* a / b in 16.16, for quotients that fit. */
int fx_div(int a, int b);
/* In 2.14, of an angle of 65536 to the turn. */
int fx_sin(int a);
int fx_cos(int a);
/* The angle, 0..ANGLE_MASK, whose cosine goes along x and whose sine along y. */
int fx_atan2(int y, int x);
unsigned fx_isqrt(unsigned v);
/* The length of (a, b), at most 7 percent wrong. */
int fx_near_hypot(int a, int b);
/* The length of (a, b), and of (a, b, c), for lengths up to some thousand metres. */
int fx_hypot(int a, int b);
int fx_hypot3(int a, int b, int c);
int fx_abs(int a);
int fx_min(int a, int b);
int fx_max(int a, int b);
int fx_clamp(int a, int lo, int hi);
/* The way from angle a to angle b, -32768..32767. */
int fx_turn(int a, int b);
/* a moved towards b by at most step. */
int fx_toward(int a, int b, int step);
/* Next number of the generator whose state is *seed, and one below n. */
unsigned fx_rand(unsigned* seed);
int fx_random(unsigned* seed, int n);

#endif
