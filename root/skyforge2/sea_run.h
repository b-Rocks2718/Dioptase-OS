#ifndef SEA_RUN_H
#define SEA_RUN_H
/* Private chart used by the boats, waves and the pilot. Coordinates run
 * towards the sun and to port of that heading, both in 16.16 metres. */
#include "fleet.h"
#include "waves.h"

#define OUTWARD (-DEGREES(158))
#define SUN_X (-15191)
#define SUN_Y (-6138)
/* Where the chart begins and which way it runs: the crossing's, or that of a race. */
extern int g_chart[4];               /* x, y, 16.16 m; cosine, sine, 2.14 */
#define SEA_X(u,v) (g_chart[0] + BYDIR((u),g_chart[2]) - BYDIR((v),g_chart[3]))
#define SEA_Y(u,v) (g_chart[1] + BYDIR((u),g_chart[3]) + BYDIR((v),g_chart[2]))
#define RUN(x,y) (BYDIR((x)-g_chart[0],g_chart[2]) + BYDIR((y)-g_chart[1],g_chart[3]))
#define PORT(x,y) (BYDIR((y)-g_chart[1],g_chart[2]) - BYDIR((x)-g_chart[0],g_chart[3]))
extern int g_mouth_x;
extern int g_run;                    /* middle of the fleet */
extern int g_embarked;               /* lights and boats belong to fleet.c */
extern int g_swell;                  /* current wave number */
extern int g_crest;                  /* position along the crossing */
extern int g_high;                   /* unbroken crest in metres */
extern int g_second;                 /* distance to second crest, or zero */

/* How much the wave stands above the sea at a hull, in 16.16 m. */
int wave_at(int u, int v);
/* Is the crossing at this offset open to a boat? */
int wave_clear(int v, int second);
/* Put the boats into deeper water at once: a flight that begins with the crossing. */
void fleet_at_sea(void);
/* Clear individual crossing records at the start of an attempt. */
void fleet_reset_pass(void);
/* Whether any boat was turned back, even if its lamp is lit again. */
int fleet_failed(void);
/* Prepare the next patch of the sinking shore. */
void towers_beat(void);
/* Restore all six towers to rest on entering a game. */
void towers_open(void);
#endif
