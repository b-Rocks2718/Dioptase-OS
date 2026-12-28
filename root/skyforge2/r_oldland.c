/* THE TAKEN LAND: black spines with violet tips stand where grass was and ripple with the wind. */
#include "region.h"
#include "land_load.h"
#include "spark.h"

#define TUFT_GRID 56                 /* metres between possible roots */
#define GRASS_REACH 490

/* Nothing to get ready here. */
void oldland_open(void){ }

/* It has only its grass, which needs no beat. */
void oldland_beat(void){ }

/* A clump shares one gust. The stiff lower half bends less than the
 * pale tip, and each blade is set at a slightly different rake. */
static void tuft(struct Frame* f, int x, int y, int z, int height, int phase, int far){
  int lean = 10 + (fx_sin(phase)>>11);
  int root[3], mid[3], tip[3];
  root[0] = x;
  root[1] = y;
  root[2] = z-M(1);
  int blades = far>M(280) ? 2 : 4;
  for (int i = 0; i<blades; ++i){
    int yaw = g_wind.yaw + i*19793;
    int h = height - i*4;
    int dx = fx_cos(yaw)*i*16 + fx_cos(g_wind.yaw)*lean*4;
    int dy = fx_sin(yaw)*i*16 + fx_sin(g_wind.yaw)*lean*4;
    mid[0] = x+dx/4;
    mid[1] = y+dy/4;
    mid[2] = z+M(h*3/5);
    tip[0] = x+dx;
    tip[1] = y+dy;
    tip[2] = z+M(h)-M(lean)/4;
    stroke_add(f,root,mid,550,398,i&1 ? 0x413 : 0x523,STROKE_LIT);
    stroke_add(f,mid,tip,398,22,i&1 ? 0xC38 : 0x93D,STROKE_LIGHT);
  }
}

/* Scatter from cell coordinates, so roots stay fixed as the eye moves.
 * A cut or a fire removes its clump without any extra persistent state. */
static void grass(struct Frame* f){
  int cx = (f->cam.x>>16)/TUFT_GRID, cy = (f->cam.y>>16)/TUFT_GRID;
  int half = GRASS_REACH/TUFT_GRID + 1;
  int c = fx_cos(g_wind.yaw), s = fx_sin(g_wind.yaw);
  for (int j = cy-half; j<=cy+half; ++j) for (int i = cx-half; i<=cx+half; ++i){
    unsigned h = (unsigned)(i*373 + j*613)*2654435761u;
    int x = i*TUFT_GRID + (int)(h>>16 & 31);
    int y = j*TUFT_GRID + (int)(h>>8 & 31);
    if (y<7270 || y>=8192 || x<3020 || x>=8192 || land_cover(M(x),M(y))!=COVER_GRASS) continue;
    int far, z = land_ground(M(x),M(y));
    if (!in_sight(f,M(x),M(y),z+M(25),M(44),&far) || far>M(GRASS_REACH)) continue;
    int high = 33 + (int)(h>>26)*2/3;
    if (x<4100 && x>3690 && y<7760 && y>7380) high = 24;
    int phase = ((x*c+y*s)>>6) - g_beats*286;
    tuft(f,M(x),M(y),z,high,phase,far);
    if (far<M(283) && (h&3)==0){
      int lift=(g_beats+phase)&255;
      glow_add(f,M(x)+c*lift/3,M(y)+s*lift/3,z+M(high)+M(lift)/3,146+(fx_sin(lift*128)>>7),0xE7F,GLOW_ROUND);
    }
    if (f->strokes>STROKES_MAX-96) return;
  }
}

/* Grass, while the eye is in the north of the land. */
void oldland_draw(struct Frame* f){
  if (f->cam.y > M(6550)) grass(f);
}
