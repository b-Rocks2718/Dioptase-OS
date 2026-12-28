#ifndef WAVES_H
#define WAVES_H
/* Travelling water. The caller chooses the time of each new wave, including
 * retries. The result remains available until the next send. */
#include "game.h"
#define WAVE_IDLE 0
#define WAVE_RUNNING 1
#define WAVE_PASSED 2
#define WAVE_FAILED 3
#define WAVE_NONE (-M(1000))
extern int g_waves;                  /* fast guard for terrain and wind queries */

/* Reset to ordinary water and wind. */
void waves_open(void);
/* Send one of the seven seas, numbered from zero. */
void waves_send(int n);
/* A sea without a fleet, for a race: swells of these heights (metres; the table must stay) follow one another without end towards
 * a beach at x, y (whole metres) that lies towards yaw. They carry up whoever is over them and do no harm. */
void waves_roll(short* high, int many, int x, int y, int yaw);
/* Start an outward swell behind the last rank. */
void waves_release(void);
/* Advance the front, cuts and breaking water. */
void waves_beat(void);
/* Predicted surface for a falling weapon, including moving water. */
int wave_floor(int x, int y, int beats);
/* Whether a weapon exploded in the swell. A torpedo continues along
 * its own heading, vx and vy are the initial velocity per beat. */
int wave_blast(int x, int y, int z, int vx, int vy, int torpedo);
/* After flight, apply the impact of the breaking lip. */
void wave_touch(void);
/* Draw the moving water and its spray. */
void waves_draw(struct Frame* f);
/* Absolute height in 16.16 metres, WAVE_NONE off the wave. */
int wave_surface(int x, int y);
/* Vertical speed of the air in 16.16 metres a second. */
int wave_lift(int x, int y, int z);
/* For how many beats still the boats get through at this place of a crest, 0: they do not. */
int wave_gate(int v, int second);
/* How far aside of this place, 16.16 metres, the nearest gap is that is wide enough for a line of boats; WAVE_NONE: there is none
 * within reach. */
int wave_gap(int v, int second);
/* Whether a gap that is cut now stays open until the last boat is through. */
int wave_due(int second);
/* One of the four WAVE_* states above. */
int wave_state(void);
#endif
