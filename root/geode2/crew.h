#ifndef CREW_H
#define CREW_H
#include "frame.h"

/* The worker processes: they draw the pictures, and share out work that takes long
 * when a world begins. */
#define CREW_MAX 3

/* Reserve the shared memory and map the screen. 0, or -1. */
int crew_init(void);
/* Fork them. Call after all shared memory is set up. Without spare cores the main
 * process does each order itself, before it goes on. */
void crew_start(void);
/* Tell them to leave and collect them. */
void crew_stop(void);

/* The frame to fill in for the next picture. */
struct Frame* crew_frame(void);
/* Hand it over: draw it and show it with the next refresh. Waits until the picture
 * before it is on the screen. */
void crew_draw(void);
/* Wait until no picture is in progress; the main process helps along. */
void crew_wait(void);
/* Pictures shown so far, and jiffies spent drawing them. */
int crew_shown(void);
int crew_busy(void);
/* How many pictures have taken one refresh, two, or more; and [3] to [5] the same of those
 * that were drawn while tiles of the endless world were missing. */
int* crew_late(void);
/* Sharing step used by the last submitted picture, or zero at startup. */
int crew_detail(void);

/* Have pieces 0..pieces-1 of a long job done by everybody, and return when all are. */
#define JOB_LIGHT 1                  /* step, one of light.c's */
#define JOB_COLUMNS 2                /* world_rows, 8 rows a piece */
#define JOB_FACES 3                  /* light_day and light_faces, 2 rows a piece */
#define JOB_SHADE 4                  /* tables_shade, 4 slots a piece */
#define JOB_RELIGHT 5                /* light_work, one piece at a time */
#define JOB_LAND 6                   /* land_rows, 8 rows a piece (step = seed) */
#define JOB_TILE 7                   /* win_piece: tiles of the endless world */
void crew_job(int job, int step, int pieces);
/* The same, but only told to: they do it between pictures. crew_later_left says how
 * many pieces are not done yet; only one such job at a time. */
void crew_later(int job, int step, int pieces);
int crew_later_left(void);
/* 1: there are no workers, so whoever has work for them does it. */
int crew_alone(void);
/* Wait until that job is done. */
void crew_settle(void);
/* 1: what is to be done later is done at once, so that the game goes the same way every
 * time (replay.h). */
extern int crew_prompt;

/* The last picture as it stands in memory, VIEW_W x VIEW_H: after crew_wait. */
unsigned short* crew_picture(void);
/* The one before the one that has just been ordered (crew_draw): it is complete, and nobody
 * touches it until the next order. */
unsigned short* crew_before(void);

#endif
