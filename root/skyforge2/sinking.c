/* Wet sand settles in storeys, split along a wandering diagonal. One low
 * corner lets go first. A spur of the dry side stands until the end. The
 * game thread changes a single 12 by 16 patch between picture batches. */
#include "sea_run.h"
#include "stamp.h"
#include "spark.h"

#define HILLS 6
#define PATCHES 20                   /* 5 by 4 patches per sweep */
#define SWEEPS 32
static short cx[HILLS] = {4300,4100,4100,4500,4500,3950};
static short cy[HILLS] = {4000,3800,4200,4200,3800,4780};
static int cursor[HILLS];
static int next_hill;

/* Do not carry a pending settlement through a restart. */
void towers_open(void){
  next_hill = 0;
  for (int i = 0; i < HILLS; ++i) cursor[i] = -1;
}

/* A repeated cue must not cut into the hill a second time. */
void towers_fall(int k){
  if ((unsigned)k>=HILLS || cursor[k]>=0) return;
  cursor[k] = 0;
  audio_effect(SFX_TOWER_FALL,190);
}

/* Lower a strip by a fraction of its remaining height. The fissure and the
 * damp corner start earlier. The last sweep leaves only the rounded toe. */
static void settle(int k, int tick){
  int tile = tick%PATCHES;
  int pass = tick/PATCHES;
  int x0 = cx[k]/4-30 + tile%5*12;
  int y0 = cy[k]/4-32 + tile/5*16;
  int changed = 0, wet = 0;
  for (int y = y0; y<y0+16; ++y) for (int x = x0; x<x0+12; ++x){
    int u = x*4+2-cx[k], v = y*4+2-cy[k];
    int r = u*u+v*v;
    if (r>113*113) continue;
    int at = LAND_AT(x,y);
    int crack = u-v/2 + (fx_sin((v+17*k)*610)>>11);
    int delay = crack < -45 ? 0 : fx_abs(crack)<5 ? 1 : 4;
    if (crack>32 && r<5200) delay = 13;
    int age = pass-delay;
    if (age<0) continue;
    int floor = HEIGHT(271) - r/18;
    int h = g_ground[at]-floor;
    if (h<=0) continue;
    int left = (delay == 13 ? 31 : 22+delay) - pass;
    int drop = left>0 ? fx_max(1,h/(left+1)) : h;
    if (left>1 && (age%5)==3) drop = fx_min(h,drop*2);
    if (!age) stamp_gone(at);
    g_ground[at] -= drop;
    g_cover[at] = COVER_DAMP;
    if (g_ground[at]<g_sea){
      g_water[at] = (unsigned short)(g_sea-g_ground[at]);
      g_from[at] = FROM_SEA;
      g_cover[at] = COVER_WET;
      wet = 1;
    }
    if (!changed && !(tick%3)) spark_burst(M(x*4),M(y*4),HEIGHT_TO_FIX(g_ground[at])+M(3),
                                            PER_BEAT(1040),5,92,1280,0x8BE,SPARK_PUFF);
    changed = 1;
  }
  if (!changed) return;
  land_dirty(x0,y0,x0+11,y0+15);
  land_changed(x0,y0,x0+11,y0+15);
  if (wet && pass==SWEEPS-1) water_wake(x0,y0,x0+11,y0+15);
}

/* Round robin keeps the same budget even when the cues overlap. */
void towers_beat(void){
  for (int i = 0; i < HILLS; ++i){
    int k = next_hill;
    next_hill = (next_hill+1)%HILLS;
    if (cursor[k]<0 || cursor[k]>=SWEEPS*PATCHES) continue;
    settle(k,cursor[k]++);
    return;
  }
}
