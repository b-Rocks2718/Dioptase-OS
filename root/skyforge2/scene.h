#ifndef SCENE_H
#define SCENE_H
#include "game.h"

/* Moments in which the eye leaves us and looks at something (scene.c): something large that falls, a giant's end, the
 * crossing. The land goes on meanwhile; we wait in the air. */

struct Shot {
  int from[3];                       /* the eye, 16.16 m: where it begins */
  int to[3];                         /* and ends */
  int see0[3];                       /* what it looks at, likewise */
  int see1[3];
  int beats;
};

/* Play these one after the other. `cut` is what happens at the beginning of each (its number), or NULL. The shots are copied. */
#define SHOTS_MOST 12
void scene_play(struct Shot* shots, int n, void (*cut)(int shot));
/* A shot that circles a place: from `yaw`, `turn` angles far, at a distance and a height over it, metres. */
void shot_round(struct Shot* s, int x, int y, int z, int yaw, int turn, int far, int high, int beats);
int scene_runs(void);
void scene_beat(struct Input* in);
/* Instead of the eye behind us. */
void scene_eye(struct Camera* c);
/* Whoever holds a key for a second goes on. */
void scene_stop(void);
/* An eye at a place that looks at another one. */
void eye_look(struct Camera* c, int* from, int* at, int roll);

#endif
