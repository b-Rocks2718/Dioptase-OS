/* The covers of the ground: how each looks in white light and what can be done to it (cover.h). */
#include "cover.h"

/* Parent zone selection for terrain, water and the light of day. */
int g_biome;

struct Cover g_covers[COVERS] = {
  {232, 208, 164, GRAIN_RIPPLES, 160, CUTS | VITRIFIES, 43, 150},   /* sand */
  {176, 142, 100, GRAIN_RIPPLES, 90, CUTS | VITRIFIES, 80, 60},     /* damp */
  {134, 110, 84, GRAIN_RIPPLES, 40, CUTS | SHEEN, 30, 10},          /* wet */
  {240, 226, 204, GRAIN_PEBBLES, 150, CUTS, 50, 120},               /* shells */
  {166, 156, 146, GRAIN_PEBBLES, 220, CUTS, 50, 140},               /* pebbles */
  {226, 218, 196, GRAIN_CRACKS, 170, BREAKS, 255, 170},             /* crust */
  {104, 96, 98, GRAIN_ROCK, 220, BREAKS, 255, 200},                 /* rock */
  {52, 40, 38, GRAIN_WEED, 230, BURNS, 200, 230},                   /* weed */
  {84, 116, 46, GRAIN_WEED, 220, CUTS | BURNS, 160, 60},            /* green weed */
  {156, 142, 128, GRAIN_WOOD, 220, BURNS, 255, 150},                /* wood */
  {226, 74, 62, GRAIN_CLOTH, 200, BURNS, 255, 140},                 /* cloth */
  {246, 238, 220, GRAIN_CLOTH, 200, BURNS, 255, 70},
  {36, 96, 138, GRAIN_CLOTH, 200, BURNS, 255, 210},
  {244, 190, 72, GRAIN_CLOTH, 200, BURNS, 255, 110},
  {190, 226, 240, GRAIN_NONE, 0, MELTS | SHEEN, 255, 0},            /* ice */
  {238, 240, 242, GRAIN_NONE, 0, 0, 255, 40},                       /* hard white */
  {44, 110, 190, GRAIN_NONE, 0, 0, 255, 90},
  {212, 42, 34, GRAIN_NONE, 0, 0, 255, 90},
  {250, 204, 40, GRAIN_NONE, 0, 0, 255, 90},
  {246, 242, 228, GRAIN_CLOTH, 40, BURNS, 255, 60},                 /* paper */
  {44, 48, 84, GRAIN_CLOTH, 40, BURNS, 255, 160},                   /* ink */
  {140, 152, 84, GRAIN_WEED, 160, CUTS | BURNS, 90, 80},            /* grass */
  {96, 176, 128, GRAIN_NONE, 0, BREAKS | SHEEN, 255, 60},           /* glass */
  {158, 160, 164, GRAIN_NONE, 0, SHEEN, 255, 220},                  /* metal */
  {250, 248, 240, GRAIN_PEBBLES, 120, CUTS, 60, 60},                /* laid stones */
  {54, 50, 60, GRAIN_PEBBLES, 120, CUTS, 60, 200},
  {214, 192, 156, GRAIN_NONE, 0, CUTS, 255, 100},                   /* built */
  {206, 184, 144, GRAIN_NONE, 0, CUTS, 60, 130},                    /* road */
  {198, 176, 142, GRAIN_ROCK, 120, BREAKS, 255, 130},               /* old */
  {106, 92, 80, GRAIN_CRACKS, 90, CUTS | SHEEN, 40, 30},            /* mud */
  {236, 232, 220, GRAIN_PEBBLES, 80, CUTS, 60, 20},                 /* foam */
  {18, 18, 24, GRAIN_NONE, 0, SHEEN, 255, 240},                     /* mirror */
};
