#ifndef HANGAR_H
#define HANGAR_H
#include "game.h"

/* The planes that one can fly (hangar.c): eight, unlocked by missions and cups. */
#define PLANES 8
/* One of the hangar's; the first is ours from the beginning. */
struct Plane {
  char* name;
  char* words;                       /* one line for the hangar's page */
  short fig;                         /* FIG_* */
  short quick;                       /* 256: speeds as in fly.h */
  short nimble;                      /* likewise its turns */
  short armour;                      /* 256: a hit takes what it takes; more: less */
  char* how;                         /* how one gets it, while it is locked */
};
extern struct Plane g_planes[PLANES];
/* Colours of the paint, 0x0BGR; -1: as it was made. */
#define PAINTS 8
extern short g_paints[PAINTS];
/* The one that is chosen (st.plane) goes on the line: its values into me.bird. Called whenever we are set down. */
void hangar_take(void);
int plane_open(int i);

#endif
