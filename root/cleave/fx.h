#ifndef CLEAVE_FX_H
#define CLEAVE_FX_H

/* Fixed-point arithmetic. "Qn" in a comment means n fraction bits. World
 * positions are Q16 metres, angles are 65536 to the turn, rotation matrix
 * entries are Q30. */

#define ONE_M 65536
#define TURN 65536
#define UNIT30 1073741824

#ifdef CLEAVE_HOST
#define MULH(a, b) ((int)(((long long)(int)(a) * (long long)(int)(b)) >> 32))
#define CLZ(a) ((a) ? __builtin_clz(a) : 32)
#else
#define MULH(a, b) __builtin_mulh(a, b)
#define CLZ(a) __builtin_clz(a)
#endif

/* Sine and cosine in Q30 of an angle in 1/65536 turns. */
int fx_sin(int angle);
int fx_cos(int angle);

/* Product of a Q16 number with one in Qn, in the other's format. */
int fx_mul16(int a, int b);

/* a * b where b is Q30: turns world distances by matrix entries. */
int fx_mul30(int a, int b);

/* a / b in Q16. The quotient must fit; b must not be 0. */
int fx_div16(int a, int b);

/* a * 4096 / b, limited to +-2^30. b must not be 0. */
int fx_ratio12(int a, int b);

/* Integer square and cube roots, rounded down. */
int fx_isqrt(unsigned a);
int fx_icbrt(unsigned a);

/* Angle (1/65536 turns) of the vector (x, y), measured from +x towards +y. */
int fx_atan2(int y, int x);

/* Next value of a small random generator whose state is *seed. */
unsigned fx_rand(unsigned* seed);

int fx_abs(int a);
int fx_min(int a, int b);
int fx_max(int a, int b);
int fx_clamp(int a, int lo, int hi);

#endif
