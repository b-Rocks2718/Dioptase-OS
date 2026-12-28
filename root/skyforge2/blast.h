#ifndef BLAST_H
#define BLAST_H
/* Combat paint has its own clock and pools. Reset between missions,
 * advance before each simulation beat, then emit events for that beat.
 * Call on the parent only. Positions and velocities are 16.16 metres
 * and metres per beat, as for sparks. Colours are display 0x0BGR. */
#include "frame.h"

#define BLAST_SMALL 0
#define BLAST_MEDIUM 1
#define BLAST_LARGE 2
#define BLAST_THORN 4                /* OR into size for a violet plasma burst */
#define TRACER_THORN 0xfae           /* violet-white shot or engine */
#define TRAIL_MISSILE 0
#define TRAIL_SMOKE 1
#define TRAIL_VAPOUR 2

void blast_clear(void);
void blast_beat(void);
/* A burst inherits some of the carrier's velocity and lives on its own. */
void fx_burst(int size, int x, int y, int z, int vx, int vy, int vz);
/* Emit a tracer at the current head once per moving round per beat.
 * Pass zero for warm gold. Engine power ranges from 0 to 256. A warm
 * engine colour selects amber, zero or a cool colour selects blue. */
void fx_tracer(int x, int y, int z, int vx, int vy, int vz, int colour);
void fx_engine(int x, int y, int z, int power, int colour);
/* Submit the player exhausts from bird_draw. */
void fx_jet(struct Frame* f, struct FigureDraw* d, int boost);
/* Keep the handle while the source moves. A zero result from trail_point
 * means the handle has expired. Stopping a trail lets its smoke disperse. */
int trail_new(int kind);
int trail_point(int id, int x, int y, int z);
void trail_end(int id);

/* Picture internals, initialized before fork and prepared once on the
 * parent. Workers write only the rows assigned to them by the crew. */
int blast_init(void);
void blast_prepare(struct Frame* f);
void blast_draw(int first, int last);
#endif
