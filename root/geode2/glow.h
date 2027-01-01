#ifndef GLOW_H
#define GLOW_H

/* The light of the endless world (glow.c). light.c passes on what it is told while glow_on
 * is 1, so nobody else needs these. Places are those of the window. */

extern int glow_on;                  /* 1 while the sandbox is played, in every process */
/* 0, or -1. */
int glow_init(void);
/* No light and no source at all: a realm is about to come up. */
void glow_clear(void);
void glow_add(int x, int y, int z, int reach, int hue);
void glow_remove(int x, int y, int z);
void glow_change(int x, int y, int z, int before);
void glow_box_changed(int x0, int y0, int z0, int x1, int y1, int z1);
int glow_nearest(int type, int x, int y, int z, int reach, int* out);
/* Where the player is: what changes there is seen at once, all else by and by. */
extern int glow_eye_x;
extern int glow_eye_z;

/* ---- pieces of work, one at a time; nobody else may change light meanwhile (win.c) ---- */

/* Is there something to do? And is a piece of work begun that should not be left alone? */
int glow_waiting(void);
int glow_begun(void);
/* A piece of it. */
void glow_work(void);

/* ---- a tile that comes up, by the number of its slot ---- */

/* Does the block at a place of it shine, also for others of its kind? Its blocks are all there. */
int glow_shines(int slot, int cx, int y, int cz);

/* Nothing goes into it or out of it any more, and what shone in it is forgotten. */
void glow_tile_shut(int slot);
/* Its columns from the rows [from, to), but for the outermost ones: their straight sun. */
void glow_tile_sun(int slot, int from, int to);
/* The outermost ones, and with that it is open. */
void glow_tile_open(int slot);
/* The sun creeps on: GLOW_FLOWS pieces, and then over the seams. */
#define GLOW_FLOWS 3
void glow_tile_flow(int slot, int piece);
void glow_tile_seams(int slot);
/* What shines in it, or into it, gets into the queue; when glow_past says that the queue
 * has come past the number returned, all of that is done. */
int glow_tile_lamps(int slot);
int glow_past(int number);
/* Corners of its rows, and when all of them are there, the faces: GLOW_FINISHES pieces. */
#define GLOW_FINISHES 6
void glow_tile_finish(int slot, int piece, int faces);
/* Something in a tile that has gone was otherwise than it will be when it comes back: what
 * its light has done to its neighbours is worked out anew. World tile. */
void glow_tile_swayed(int tx, int tz);

/* ---- a whole window at once ---- */

#define GLOW_WORLD_STEPS 3
void glow_world_lamps(int slot);
int glow_world_pieces(int step);
void glow_world_piece(int step, int piece);
/* All corners and faces have been made: nothing is left to be done. */
void glow_settled(void);

/* ---- what light.c has for this ---- */

#define QUEUE_MAX 262144
#define QUEUE_MASK 262143
/* What passes through the queue: x | z << 8 | y << 16. */
#define PLACE_WORD(x, y, z) ((x) | (z) << 8 | (y) << 16)
extern int* light_queue;
extern unsigned char* light_seen;
extern int light_seen_now;
extern unsigned char* light_roots;
extern unsigned char light_fall[33];
extern unsigned* light_sunny;
extern unsigned* light_shady;
void light_sun_first(int cell);
void light_sun_all(void);
void light_faces_all(void);
void light_corners(int x, int z, int y0, int y1);
void light_face_anew(int x, int z);

#endif
