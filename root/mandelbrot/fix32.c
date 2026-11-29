#include "fix32.h"

// Multiply two Q16.16 fixed-point values: bits 47..16 of the signed 64-bit
// product, assembled from its high (mulh) and low (mul) halves.
fix32 mul_fixed(fix32 a, fix32 b){
  return (fix32)(((unsigned)__builtin_mulh(a, b) << 16) | ((unsigned)(a * b) >> 16));
}

// Add two complex values component-wise.
void add_complex(struct Complex* a, struct Complex* b, 
                 struct Complex* out){
  out->x = a->x + b->x;
  out->y = a->y + b->y;
}

// Multiply two complex values in Q16.16 form.
void mul_complex(struct Complex* a, struct Complex* b, 
                 struct Complex* out){
  out->x = mul_fixed(a->x, b->x) - mul_fixed(a->y, b->y);
  out->y = mul_fixed(a->x, b->y) + mul_fixed(a->y, b->x);
}

// Compute the squared magnitude of one complex value.
fix32 norm(struct Complex* z){
  return mul_fixed(z->x, z->x) + mul_fixed(z->y, z->y);
}
