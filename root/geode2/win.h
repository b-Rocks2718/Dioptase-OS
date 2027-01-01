#ifndef WIN_H
#define WIN_H
#include "geo.h"

/* The window on the endless world of the sandbox.
 *
 * World coordinates (X, Z) say where something is in the world; window coordinates (x, z),
 * 0 .. WORLD_W - 1, where it is in the piece of it that is in memory. The engine and the game
 * work in window coordinates only: X = win_x + x (win_x and win_z are world.c's, for the
 * renderer and the light need them, too). They are multiples of TILE_CELLS. When the player
 * leaves the middle, the window moves by a tile, and everything that keeps a place between
 * two ticks is told so (NAME_shift). y is the same in both. */

#define SB_SURFACE 0                 /* the realms */
#define SB_HOLLOW 1
#define SB_EDGE 2
#define REALMS 3

extern int win_realm;
/* Find the memory for it, once, before the processes part. 0, or -1. */
int win_init(void);
/* Bring up a realm around a world place, everything at once. 0, or -1. */
int win_open(int realm, unsigned seed, int X, int Z);
/* Once a tick, after the player has moved and everything else has had its turn: move the
 * window if need be, and go on with the tiles that are to come. */
void win_tick(void);
/* Somebody leaves this place for another, or for another realm: ships stay behind as blocks. */
void win_close(void);
/* Is a column of the window there? */
int win_ready(int x, int z);
/* The story has the world again: its window stands still. */
void win_leave(void);
/* How many tiles are still to come; 0 when everything is there. */
int win_waiting(void);
/* Where the column (cx, cz) of a world tile is kept, both 0 .. TILE_CELLS - 1: WORLD_H blocks
 * from y = 0 up. For whoever makes a tile. */
unsigned char* win_column(int tx, int tz, int cx, int cz);
/* How long everything took the last time win_open was called, in jiffies: land, columns,
 * sun, glow, faces, what lives there. */
#define WIN_PARTS 6
extern int win_took[WIN_PARTS];
/* The same for tiles that have come up one after the other: jiffies that all processes
 * together have spent in each step of all tiles, and the tiles. */
#define TILE_STEPS 12
int win_spent(int step);
int win_tiles(void);
/* For whoever measures: line 0 the parts of win_took; line 1 the tiles that have come, those
 * that are to come, and tenths of a jiffy that each step of a tile has taken on average (WAIT: all work on light); line 2 crew_late, and
 * the longest that moving the window and taking over a tile have taken. */
char* win_news(int line);

/* ---- who may touch the blocks and the light ----
 *
 * While one plays, workers make tiles and light. The main process says win_hold before it
 * changes a block, and then has blocks and light for itself until win_tick; it waits for the
 * piece that somebody has in hand, a few milliseconds at most. (edit.c does it.) */
void win_hold(void);
/* A block that is not remembered has changed: if that has had to do with light, a tile that
 * goes and comes back will not be what it was. */
void win_passing(int x, int z, int before, int type);

/* ---- for the crew ---- */

/* In a worker, before anything that has to do with the world: where the window is now. */
void win_follow(void);
/* And where it was when a picture was begun, for whoever draws it. The window may have moved
 * on: what it has left behind then is too far away to be seen. */
void win_at(int X, int Z);
/* A piece of the tiles that are on their way, or of the light. 0: there is none. */
int win_work(void);
/* How many such pieces everybody should do between two pictures, at least: more, the nearer
 * the tiles are that are missing, and none for those that nobody would see. */
int win_hurry(void);
/* A pass over faces may not go on while light is changing: 1 if a piece of it may begin. */
int win_faces_begin(int wait);
void win_faces_end(void);
/* A piece of the work of win_open (JOB_TILE). */
void win_piece(int step, int piece);
/* Without workers win_tick does that many pieces itself. */
extern int win_pieces;

#endif
