#ifndef COVER_H
#define COVER_H

/* What the ground is made of: a number for each cell of the land (land.h). The numbers stand in files
 * and in saved games, so new ones go to the end. cover.c knows how each looks and behaves. */

#define COVER_SAND 0                 /* pale, dry; slides if it is steep */
#define COVER_DAMP 1                 /* darker, holds a steeper bank */
#define COVER_WET 2                  /* nearly a mirror */
#define COVER_SHELLS 3               /* broken shells in the sand */
#define COVER_PEBBLES 4
#define COVER_CRUST 5                /* dried salt and mud: only a bomb goes through */
#define COVER_ROCK 6
#define COVER_WEED 7                 /* the black forest */
#define COVER_WEED_GREEN 8
#define COVER_WOOD 9
#define COVER_CLOTH_A 10             /* the frozen dunes: four stripes */
#define COVER_CLOTH_B 11
#define COVER_CLOTH_C 12
#define COVER_CLOTH_D 13
#define COVER_ICE 14
#define COVER_HARD_WHITE 15          /* smooth, seamless, nobody knows what it is */
#define COVER_HARD_BLUE 16
#define COVER_HARD_RED 17
#define COVER_HARD_YELLOW 18
#define COVER_PAPER 19
#define COVER_INK 20
#define COVER_GRASS 21
#define COVER_GLASS 22               /* crystal: the terraces, and ground that the lance has melted */
#define COVER_METAL 23
#define COVER_STONE_WHITE 24         /* laid as patterns and paths */
#define COVER_STONE_BLACK 25
#define COVER_BUILT 26               /* houses, quays, stairs: a stamp says how it looks */
#define COVER_ROAD 27
#define COVER_OLD 28                 /* sand that has become stone */
#define COVER_MUD 29
#define COVER_FOAM 30                /* dried froth at the edge of the sea */
#define COVER_MIRROR 31              /* black, smooth, mirrors nearly everything */
#define COVERS 32

/* How a cover behaves. */
#define CUTS 1                       /* a torpedo tears it open, a bomb digs into it */
#define BREAKS 2                     /* only a bomb goes through; what is left is rubble */
#define SHEEN 4                      /* mirrors the sky a little */
#define BURNS 8                      /* the lance sets it on fire */
#define MELTS 16                     /* the lance turns it to water, */
#define VITRIFIES 32                 /* or to glass */
struct Cover {
  unsigned char r;                   /* its colour in white light */
  unsigned char g;
  unsigned char b;
  unsigned char grain;               /* GRAIN_*: which small forms it has */
  unsigned char rough;               /* how strong they are, 0..255 */
  unsigned char ways;                /* CUTS ... */
  unsigned char steep;               /* the steepest it can stand, 1/64: 43 is 34 degrees */
  unsigned char warm;                /* how much it warms the air over it, 0..255 */
};
#define GRAIN_NONE 0
#define GRAIN_RIPPLES 1
#define GRAIN_PEBBLES 2
#define GRAIN_CRACKS 3
#define GRAIN_ROCK 4
#define GRAIN_WEED 5
#define GRAIN_CLOTH 6
#define GRAIN_WOOD 7
#define GRAINS 8

extern struct Cover g_covers[COVERS];

#endif
