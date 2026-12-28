#ifndef COURSE_H
#define COURSE_H
#include "game.h"

/* What is being played (course.c). */
#define MODE_TITLE 0
#define MODE_WAR 1
#define MODE_RACE 2
#define MODE_DAY 3                   /* the endless battle */
#define MODE_FREE 4
#define MODE_END 5                   /* the film after the last mission (ending.c) */
extern int g_mode;

/* Read what is kept, load the land, open the title. 0, or -1. */
int course_open(void);
/* 0 when the player has had enough. */
int course_beat(struct Input* in);
void course_draw(struct Frame* f);
void course_shut(void);
/* Bring the untouched land into the maps (loop.c on the machine, tools/host/play.c here). */
void course_land(void);
/* The same later on, for whatever begins now: only what has changed; everybody goes to the beginning (game_begin). */
void course_restore(void);
void course_mission(int number);

#endif
