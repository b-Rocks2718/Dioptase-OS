#ifndef QUEEN_H
#define QUEEN_H
#include "game.h"

/* Public state query and mission controls for THE QUEEN (queen.c),
 * used by m_queen.c and the test bots to react to visible and audible fight cues. */

struct QueenInfo {
  int awake;                         /* 1 during active fight */
  int stage;                         /* 0, 1, 2 */
  int act;                           /* current behaviour state */
  int open;                          /* beats remaining in open window */
  int warn;                          /* 1 if a blow is being telegraphed right now */
  int warn_beats;                    /* beats elapsed since current warning began */
  int danger;                        /* 1 if a dive, sweep, or beam is actively striking */
  int nest_fallen;                   /* 1 once stage 2 nest has been knocked down */
  int nest_target;                   /* g_target slot of hanging nest, or NONE */
  int nest_x;                        /* 16.16 m position of hanging nest */
  int nest_y;
  int nest_z;
  int lake_x;                        /* 16.16 m centre of the Golden Lake */
  int lake_y;
  int lake_z;
  int stir;                          /* 0..100 how stirred the Golden Lake is */
  int beam_x;                        /* 16.16 m active lens beam ground spot */
  int beam_y;
  int beam_z;
  int threat_dist;                   /* metres to closest incoming diver, sweep, or active beam */
};

/* How many hits each of her three stages takes. */
extern short g_queen_needs[3];
/* Fill `out` with the Queen's current observable fight state. */
void queen_info(struct QueenInfo* out);
/* Jump an awake Queen directly to `stage` (0..2) on a mission checkpoint restart. */
void queen_set_stage(int stage);
/* A beat of her end, to be called while the scene of it runs. */
void queen_falls(void);
/* 1 if Stage 2's hanging hive clutch was brought down by a bomb. */
int queen_nest_by_bomb(void);

#endif
