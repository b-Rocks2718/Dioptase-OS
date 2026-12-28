#ifndef WIND_H
#define WIND_H
#include "land.h"

/* The air over the land (wind.c). It has one direction and strength for the hour; the land turns it upwards on the
 * slopes that face it and lets it fall behind them, and warm ground sends up columns. */

struct Wind {
  int yaw;                           /* where it blows to, 65536 to the turn */
  int speed;                         /* 16.16 m a second */
  int sun;                           /* 0..256: how much the ground warms */
};
extern struct Wind g_wind;

/* A column of rising air that is known by its place (THING_COLUMN). */
struct Column {
  int x;                             /* 16.16 m */
  int y;
  int reach;                         /* metres from its middle to where it ends */
  int bottom;                        /* metres over the ground, */
  int top;                           /* likewise */
  int up;                            /* 16.16 m a second in its middle; 0: there is none */
};
#define COLUMNS_MAX 48
extern struct Column g_column[COLUMNS_MAX];
extern int g_columns_up;

int wind_init(void);
/* Take the land's large forms in, all at once after loading, a few cells with every beat while playing. */
void wind_open(void);
void wind_beat(void);
/* The air's own speed at a place, 16.16 m a second: to the east, to the north, up. */
void wind_at(int x, int y, int z, int* out);

#endif
