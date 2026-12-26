/* The loops of span.s in C, with the same results bit for bit. The development
 * machine runs these; the guest test cleave_guest compares them with the
 * assembly (it compiles this file with SPAN(name) giving other names). What each
 * of them is for is said in raster.h and surf.h, how it is done quickly in span.s. */
#include "../../fx.h"
#include "../../render.h"
#include "../../raster.h"
#include "../../surf.h"

#ifndef SPAN
#define SPAN(name) name
#endif

void SPAN(span_fill)(unsigned short* dst, int n, int color){
  while (n-- > 0) *dst++ = color;
}

/* Sum of two display colours, each channel stopping at full. */
static int SPAN(add_colors)(int a, int b){
  int rb = (a & 0xF0F) + (b & 0xF0F);
  int g = (a & 0x0F0) + (b & 0x0F0);
  int over = (rb & 0x1010) | (g & 0x100);
  over -= over >> 4;
  return ((rb & 0xF0F) | (g & 0x0F0) | over) & 0xFFF;
}

void SPAN(span_add)(unsigned short* dst, int n, int color){
  while (n-- > 0){
    *dst = SPAN(add_colors)(*dst, color);
    dst++;
  }
}

void SPAN(span_add_row)(unsigned short* dst, int n, unsigned short* src){
  while (n-- > 0){
    *dst = SPAN(add_colors)(*dst, *src++);
    dst++;
  }
}

void SPAN(span_dim)(unsigned short* dst, int n){
  while (n-- > 0){
    *dst = (*dst >> 1) & 0x777;
    dst++;
  }
}

void SPAN(span_dark)(unsigned short* dst, int n){
  while (n-- > 0){
    *dst -= (*dst >> 2) & 0x333;
    dst++;
  }
}

void SPAN(span_veil)(unsigned short* dst, int n, int k){
  while (n-- > 0){
    int c = *dst;
    *dst++ = (((c & 0xF0F) * k >> 4) & 0xF0F) | (((c & 0x0F0) * k >> 4) & 0x0F0);
  }
}

void SPAN(span_glaze)(unsigned short* dst, int n, int phase){
  while (n-- > 0){
    int c = *dst;
    int most = phase < 9 || (phase >= 44 && phase < 47) ? 0x332 : 0x110;
    *dst++ = c - ((c >> 3) & 0x111) + (((0xFFF - c) >> 2) & most);
    phase = (phase + 1) & 63;
  }
}

void SPAN(span_mix)(unsigned* out, unsigned* a, unsigned* b, int wa, int wb, int n){
  while (n-- > 0) *out++ = (*a++ * wa + *b++ * wb) << 4;
}

void SPAN(span_lit)(unsigned short* dst, unsigned* src, unsigned* light, int runs){
  while (runs-- > 0){
    unsigned rb = light[0];
    unsigned g = light[1];
    int drb = (int)(light[2] - rb) >> 2;
    int dg = (int)(light[3] - g) >> 2;
    rb += drb >> 1;
    g += dg >> 1;
    for (int pair = 0; pair < 4; pair++){
      for (int i = 0; i < 2; i++){
        unsigned d = src[1] >> 16;
        unsigned red = src[0] * (rb >> 24) + d;
        unsigned blue = (src[0] >> 16) * ((rb >> 8) & 255) + d;
        unsigned green = src[1] * (g >> 24) + d;
        *dst++ = ((red >> 12) & 15) | ((green >> 8) & 0xF0) | ((blue >> 12) << 8);
        src += 2;
      }
      rb += drb;
      g += dg;
    }
    light += 2;
  }
}

void SPAN(span_half)(unsigned short* dst, unsigned short* row0, unsigned short* row1, int n, int odd){
  for (int x = 0; x < n; x++){
    int d = odd ? ((x & 1) ? 1 : 3) : ((x & 1) ? 2 : 0);
    int rb = (row0[0] & 0xF0F) + (row0[1] & 0xF0F) + (row1[0] & 0xF0F) + (row1[1] & 0xF0F) + d * 0x101;
    int g = (row0[0] & 0xF0) + (row0[1] & 0xF0) + (row1[0] & 0xF0) + (row1[1] & 0xF0) + (d << 4);
    *dst++ = ((rb >> 2) & 0xF0F) | ((g >> 2) & 0xF0);
    row0 += 2;
    row1 += 2;
  }
}

void SPAN(span_column)(unsigned short* dst, unsigned short* src, int n){
  while (n-- > 0){
    *dst++ = *src;
    src += ATLAS_PITCH / 2;
  }
}

void SPAN(span_copy)(unsigned short* dst, unsigned short* src, int n){
  while (n-- > 0) *dst++ = *src++;
}

void SPAN(copy_rows)(void* to, void* from, int blocks){
  int* d = (int*)to;
  int* s = (int*)from;
  for (int i = blocks * 16; i > 0; i--) *d++ = *s++;
}

void SPAN(list_add)(unsigned short** at, int n, int entry, unsigned short* full){
  for (int i = 0; i < n; i++){
    if (at[i] >= full) continue;
    *at[i] = entry;
    at[i] += SCR_H;
  }
}
