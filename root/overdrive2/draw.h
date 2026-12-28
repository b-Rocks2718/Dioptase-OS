#ifndef DRAW_H
#define DRAW_H
#include "road.h"

/* The renderer: chunks of world and figures, each pixel with a picture, light in three colours,
 * distance. draw.c finds out what is seen and sets up faces, facet.c (on the machine facet.s,
 * the same in assembly) fills them, span.c cuts them at the eye and knows the rest, figure.c
 * draws cars and things, sky.c what is behind everything, glow.c what shines.
 *
 * Several processes draw one picture, each a band of rows (crew.h). All of them walk through
 * the same lists; what they write are only their own rows. */

#define VIEW_W 320
#define VIEW_H 236                   /* what a user program can reach of the 240 rows there are */
#define FOCAL 170                    /* pixels: 87 degrees from side to side, at rest */

/* The eye. Its axes are 2.14 and stand at right angles; nothing says that up is up. */
struct Camera {
  int x;                             /* 16.16 m */
  int y;
  int z;
  short right[3];
  short up[3];
  short ahead[3];
  short focal;                       /* less, the faster one is */
  int edge;                          /* the road it is over, */
  int along;                         /* and where, 16.16 m: which chunks can be seen */
};

/* A colour of light: 256 is "as painted". */
struct Tint {
  short r;
  short g;
  short b;
  short spare;
};

/* The light of the hour (hour.c mixes it). */
struct Hour {
  struct Tint sky;                   /* times a corner's `sky` */
  struct Tint dusk;                  /* times its `dusk` */
  struct Tint dawn;                  /* times its `dawn` */
  struct Tint lamp;                  /* times its own lamps */
  unsigned haze;                     /* 0xRRGGBB: the colour that distance goes over into */
  int haze_near;                     /* metres: from where, */
  int haze_far;                      /* and where nothing else is left */
  unsigned sky_top;                  /* 0xRRGGBB, from the zenith */
  unsigned sky_middle;
  unsigned sky_low;                  /* to the horizon */
  int sun_yaw;                       /* 65536 to the turn, and its height; far below: no sun */
  int sun_up;
  int moon_yaw;
  int moon_up;
  short stars;                       /* 0..16 */
  short clouds;                      /* 0..16 */
  short windows;                     /* 0..16: how many are lit */
  short wet;                         /* 0..16: how much the ground mirrors */
  short rain;                        /* 0..16 */
  short snow;
  short mirror;                      /* 0..16: reflected sky in polished salt */
  int turned;                        /* how far the clouds have gone */
};

/* Light on the road before a car: laid along the samples from a place, added. */
struct Beam {
  int edge;
  int along;                         /* 16.16 m: the lamps' place on it */
  int across;
  short way;                         /* 1: along the edge, -1 against it */
  short yaw;                         /* from there, 32768 = half a turn, positive to the right */
  short reach;                       /* metres */
  short wide;                        /* metres at its far end */
  short lamps;                       /* 0..8: how many burn: narrower, dimmer, one-sided */
  short left_out;                    /* bits: which of them do not, from the left */
  unsigned colour;                   /* 0xRRGGBB */
};
#define BEAMS_MAX 12

/* A change of the sky that runs over it, a slice a beat (sky.c, sky_follow). */
#define SKY_SLICES 32
struct SkyTurn {
  int number;                        /* of the change, 1 ..; 0: nobody leads this scene's sky */
  int slices;                        /* so many show it already, the others still the one before */
  int kind;                          /* the horizon */
  struct Hour was;
  struct Hour next;
};

/* What the pictures of the world need besides the figures: filled in by the game while the
 * picture before is drawn. */
struct Scene {
  struct Camera cam;
  struct Hour hour;
  unsigned char style[256];          /* 0..16, of the lamp light of a chunk: Chunk.style */
  unsigned char hidden[128];         /* a bit for each chunk: not there now (gates, films, what broke) */
  unsigned char old;                 /* 0..16: how bright the old lamps are; 0: old roads are not there */
  unsigned char turn;                /* the state of the pictures that have several (textures_turn) */
  unsigned char spare[2];
  int time;                          /* ticks, for what moves by itself */
  int rush;                          /* 0..256: how fast one is; lamps are drawn out into lines */
  int nbeam;
  struct Beam beam[BEAMS_MAX];
  struct SkyTurn turn_sky;
};

/* The buffers of the picture being drawn. */
extern unsigned short* g_pic;        /* VIEW_W * VIEW_H pixels, 0x0BGR */
extern unsigned short* g_deep;       /* nearness of each pixel, DEEP_AT_1M at a metre, 0 far away */
#define DEEP_AT_1M 32768

/* A small picture that the game draws itself and FACE_FILM shows: 128 x 72 of 0x0BGR, in
 * memory that all processes share. */
#define FILM_W 128
#define FILM_H 72
extern unsigned short* g_film;

/* Select day, dusk, blue, night, rain, snow or dawn. Returns -1 for an unknown name. */
int hour_set(struct Hour* h, char* name);
/* Reserve this process's memory and work out tables. 0, or -1. */
int draw_init(void);
/* The sky of this scene, after the one of the picture before: once for each picture, by whoever fills it in. */
void sky_follow(struct Scene* s, int kind);
/* Can any active projector chunk reach this picture at full effort? */
int draw_has_screen(struct Scene* s);
/* What depends on the hour, when it has changed (every process by itself). */
void draw_hour(struct Hour* h);
/* Set up the eye and the band of rows for a scene. */
void draw_begin(struct Scene* s, int row0, int row1);
/* The chunks. */
void draw_world(void);
/* Behind everything, wherever nothing else is. */
void sky_draw(struct Scene* s, int row0, int row1);
/* What is laid over the road and added: headlights, streaks of lamps. */
void draw_shine(void);
/* Whether anything of a ball (16.16 m) can be seen in this band. */
int draw_sees(int x, int y, int z, int reach);

/* How much was drawn, for tuning. */
struct DrawCount {
  int chunks;
  int poor;
  int corners;
  int faces;
  int shown;                         /* triangles with at least one pixel */
  int pixels;                        /* written */
  int lost;                          /* looked at and hidden */
};
extern struct DrawCount g_count;

#endif
