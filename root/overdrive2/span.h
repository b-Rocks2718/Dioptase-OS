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
/* Called after the crew post and before its preparation barrier. */
void draw_prepare(struct Frame* f, int who, int hands, int* edges, int* next);

/* Reserve the projected car before forking. Only worker zero writes it. */
int figure_pool(void);
/* Prepare the leading full car before the same barrier as world geometry. */
void figure_prepare(struct Frame* f, int who);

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
/* Transform a 16.16 world position into camera space. */
void eye_point(struct Vertex* p, int x, int y, int z);
/* Project a camera-space point and classify it against this band. */
void project_point(struct Vertex* p);
/* Rasterize a clockwise face, taking UVs in 11.5 texels. */
void paint_face(struct Vertex* verts, struct Face* f, struct Picture* tex);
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
