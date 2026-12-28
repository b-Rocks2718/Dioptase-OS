#ifndef SPAN_H
#define SPAN_H
/* The shared rasterizer takes eye-space triangles, clips them, and walks
 * their edges. Texture coordinates and light travel divided by depth. */
#include "draw.h"
#include "frame.h"
#include "texture.h"

/* Air and shelter are private to the current band, like the haze table. */
extern int sheltered;
/* Brightness of ordinary lamps for this view, 0..16. Signals stay lit. */
extern int lamp_level;
extern int snow_limit;
/* Use the mixed hour, before local flakes shorten the visibility ramp.
 * The approach at 35 m still shows the skyline. */
#define FLAT_SKY_M 30
void old_begin(struct Scene* s);
void weather_begin(struct Scene* s);
void weather_lamps(struct Scene* s);
void weather_draw(struct Frame* f);

/* Panorama with the band of stars above it. */
#define FLATS_HORIZON 3
/* Use the same far-plane rule in the direct path and the cost report. */
int chunk_visible(struct Chunk* k, int poor);

/* Private poor-corner scratch, reused after the main world pass. */
struct Vertex;
struct Group* visible_group(void);
struct Vertex* mirror_project(struct Chunk* k);
void mirror_draw(struct Frame* f);

#define BEHIND 16                    /* outcode for the near clipping plane */
/* Test projected winding only when the two products fit signed words. */
#define BACK_FACE(ax,ay,bx,by) ((unsigned)(((ax)+32768)|((ay)+32768)|((bx)+32768)|((by)+32768)) < 65536 && (ax)*(by) < (ay)*(bx))

/* Coordinates in road units, positive y down. A negative z is behind us.
 * Projected coordinates are in sixteenths of a pixel. */
struct Vertex {
  int x; int y; int z;
  int r; int g; int b;
  int sx; int sy; int q;
  int outside;
};

/* Only the guest crew reserves shared preparation buffers. Host and
 * single-process drawing always retain the direct reference path. */
int draw_pool(void);
/* Called after the crew post: take jobs from `next` until there are none, for bands that end at `edges`, and become band
 * `who`. Returns how many this process has done; *all: how many there are. Nobody may draw before all are done. At most
 * eight bands. */
int draw_prepare(struct Frame* f, int who, int hands, int* edges, int* next, int* all);

/* Whoever draws more than one band of the same picture says before each of them which it is. */
void draw_band_is(int which);

/* Reserve the projected figures before forking. */
int figure_pool(void);
/* The first jobs are the figures: how many, and one of them. Whoever draws says whether they have been worked out. */
int figure_jobs(struct Frame* f);
void figure_prepare(struct Frame* f, int i, int hands, int* edges);
/* Whoever draws more than one band says which comes next, as draw_band_is does. */
void figure_band(int which);
void figures_prepared(int are);
int bands_prepared(void);
/* The same for the light on the road before cars: work out where beam i of the scene lies. */
int beam_pool(void);
void beam_prepare(int i);
/* And for strokes and glows. */
int glow_jobs(struct Frame* f);
void glow_prepare(struct Frame* f, int i);

/* Renderer-only additions to Picture.flags, resolved by texture name.
 * SEA_PIXEL is private to the surface buffer alongside FACE_WET and FACE_ROAD. */
#define LIGHT_BITS 0x7C1F07C0       /* minimum light in the three DTEX palette fields */
#define PICTURE_SEA 256
#define PICTURE_POST 512
#define PICTURE_MIRROR 1024
#define MIRROR_PIXEL 2              /* surface byte, alongside FACE_WET */
#define SEA_PIXEL 1
/* Surface properties stay with the closest pixel for the lighting pass. */
extern unsigned char surface[75520];
/* Conservative union of the materials which reached this band. */
extern int band_materials;
extern int draw_reference;
/* Worker-private detail level for this order, also used by direct C. */
extern int g_effort;
extern struct Scene* drawing;
extern int top_row; extern int end_row;
#define PAIR_STRIDE 264              /* 128 pixels plus any initial phase */
/* For every pixel of a row, by the last two bits of y and x: what the
 * dither adds to the light, and which part of span_shade it uses. */
extern unsigned span_pairs[1056];
extern unsigned char span_shade[4096];
extern unsigned char span_fog[4096];
/* A sixteenth of span_fog, all there is to it from 256 on: 0 to 255, then
 * 256 + depth / 16 for the middle of sixteen. */
extern unsigned char span_mist[512];
/* The haze is so short that its steps can be seen within one face. */
extern int span_close;
/* Where facet.s finds the tables of this process. */
struct LineTables {
  unsigned char* material;           /* surface */
  unsigned* dots;                    /* span_pairs */
  unsigned char* fog;                /* span_fog */
  unsigned short* haze;
};
extern struct LineTables span_tables;
/* Transform a 16.16 world position into camera space. */
void eye_point(struct Vertex* p, int x, int y, int z);
/* Project a camera-space point and classify it against this band. */
void project_point(struct Vertex* p);
/* Rasterize a clockwise face, taking UVs in 11.5 texels. */
void paint_face(struct Vertex* verts, struct Face* f, struct Picture* tex);
/* What the ordinary painter in facet.s does not know: pictures of the film
 * and memory. */
#define FACE_SPECIAL (FACE_FILM | FACE_OLD)
/* Half of a face without what lay behind the near plane, with its own corners. */
struct Piece {
  struct Vertex v[4];
  struct Face f;
};
int span_cut(struct Piece* o, struct Vertex* pts, struct Face* f, int mid);
/* A triangle with corners of its own instead of those in the face. */
void paint_three(struct Vertex* a, struct Vertex* b, struct Vertex* c, struct Face* f, struct Picture* tex);
/* Build tables shared by all faces and select the current haze. */
int span_init(void);
/* Allocate the private panorama and cloud layers before drawing. */
int sky_init(void);
/* Haze lookup for small solid-colour panels at a depth in road units. */
unsigned short* panel_haze(int z);
/* Convert display colours with a four by four ordered dither. */
int display_colour(unsigned rgb, int x, int y);
/* Local material flags outside the eight bits of a road face. */
#define CAST_BEAM 256
#define CAST_GLASS 512
#define CAST_SHADOW 1024
#define CAST_LENS 2048
/* Register lamp tags before the road reflections and figure passes. */
void figure_lights(struct Frame* f);
/* Lights of the visible group, including emitters in other bands. */
extern int light_count;
/* World lamps stop at GLOWS_MAX. Leave another eight tags per beam
 * for moving lights even on a road full of advertising. */
#define LIGHT_SLOTS 516              /* GLOWS_MAX + 8 * BEAMS_MAX */
extern struct Glow lights[LIGHT_SLOTS];
/* Register a light at a point in the world, once per worker. */
void light_put(int x, int y, int z, int size, int colour, int mirrors);
/* Add without carries between channels. */
unsigned short light_add(unsigned pixel, unsigned colour);
#endif
