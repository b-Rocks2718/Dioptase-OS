#ifndef FIREDAMP_SIM_H
#define FIREDAMP_SIM_H
#include "world.h"

/* The simulation of matter: grains fall and pile up, liquids run and level out,
 * gases rise or creep, fire eats what burns.
 *
 * Only cells whose wake bit is set are looked at. A cell that moves or changes
 * wakes its neighbours and itself for the next step, so matter at rest costs
 * nothing and a pile falls asleep by itself. */

/* What a material does when it is awake. */
#define DOES_NOTHING 0
#define DOES_FALL 1                  /* loose grains */
#define DOES_RUN 2                   /* liquids, and heavy gases like them */
#define DOES_RISE 3                  /* a light gas: a liquid upside down */
#define DOES_DRIFT 4                 /* smoke and steam: wander upwards and fade */
#define DOES_FLAME 5
#define DOES_BURN 6                  /* a solid on fire */
#define DOES_LAVA 7
#define DOES_EAT 8                   /* acid */
#define DOES_FIZZ 9                  /* sodium */
#define DOES_GLOWER 10               /* a cinder on its way to ash */
#define DOES_CARRY 11                /* hot metal: passes the green fire on, or cools */

extern unsigned char sim_does[MATS];
extern unsigned char sim_weight[MATS]; /* what is heavier sinks through what is lighter; 255 stands still */
extern unsigned char sim_burns[MATS];  /* chance out of 256 that a flame beside it sets it on fire */
extern unsigned char sim_soft[MATS];   /* chance out of 256 that acid eats it */

/* What happened in the last steps, for the ear and for the game: how many cells
 * did what (running totals), and small explosions the game has to finish. */
#define TALLY_FLAME 0
#define TALLY_WATER 1
#define TALLY_LAVA 2
#define TALLY_GRAIN 3
#define TALLY_HISS 4
#define TALLY_ACID 5
#define TALLIES 8

#define BLASTS 32
/* A small explosion that the simulation has begun. */
struct Blast {
  int x;
  int y;
  int force;                         /* 1 a puff of gas, 2 powder, 3 sodium in water */
  int hue;                           /* of the fire that lit it */
};

/* What matter has done since somebody looked: a bit each in SimNews.seen. */
#define SEEN_STEAM 0                 /* fire has boiled water */
#define SEEN_FREEZE 1                /* cold fire: water to ice, */
#define SEEN_STILL 2                 /* lava to glass, */
#define SEEN_SNOW 3                  /* steam to snow */
#define SEEN_THAW 4                  /* snow or ice to water */
#define SEEN_OBSIDIAN 5              /* lava met water */
#define SEEN_RAIN 6                  /* steam has become water again */
#define SEEN_DAMP 7                  /* firedamp went off, */
#define SEEN_POWDER 8                /* powder did, */
#define SEEN_FIZZ 9                  /* sodium in water did, */
#define SEEN_YELLOW 10               /* yellow fire on water did */
#define SEEN_SMOTHER 11              /* a flame went out in blackdamp */
#define SEEN_UNDER 12                /* violet fire burned in water */
#define SEEN_GREEN 13                /* green fire ran along metal */
#define SEEN_MELT 14                 /* white fire melted some, */
#define SEEN_CAST 15                 /* and it became hard again */
#define SEEN_COKE 16                 /* coal has caught fire */
#define SEEN_WAX 17                  /* tallow has melted */
#define SEEN_GLOOM 18                /* the Damp has gone up in smoke */
#define SEEN_SWAMP 19                /* miasma has burned */
#define SEEN_SULPHUR 20              /* blue fire has left miasma */
#define SEEN_ACID 21                 /* something was eaten */
#define SEEN_ASH 22                  /* and something burned to ash */
#define SAW(what) (sim_news->seen |= 1 << (what))

/* What has happened in the simulation, for whoever asks. Shared memory, written only
 * by the process that moves matter. */
struct SimNews {
  int tally[TALLIES];                /* by TALLY_, what can be seen or is just beside it (sim_listen); */
  int far[TALLIES];                  /* and what is farther off */
  int seen;                          /* SEEN_ bits */
  int blast_count;                   /* ever; the newest is at (count - 1) & (BLASTS - 1) */
  struct Blast blasts[BLASTS];
};
extern struct SimNews* sim_news;

/* Reserve shared memory and set up the tables. Returns 0 or -1. */
int sim_init(void);

/* Where the picture is, its left upper corner in cells: what the next steps count
 * there goes to SimNews.tally, everything else to SimNews.far. */
void sim_listen(int x, int y);

/* One step of everything awake in the cells x0..x1, y0..y1. x0 and x1 are
 * multiples of 32; the rectangle must stay 8 cells inside the world's rim.
 * Afterwards the blocks of all cells that changed are summed up again. */
void sim_step(int x0, int y0, int x1, int y1);

/* The cell a material is made of when it is put into the world fresh. Solids of
 * the stratum have painted colours; for those this gives the look of char. */
int sim_fresh(int mat, unsigned random);

/* Let fire of a hue touch the cell at (x, y), as a flame beside it would.
 * Returns 1 if it would put the fire out. */
int sim_scorch(int x, int y, int hue, unsigned random);

/* A blast of a hue turns the powder at (x, y) into flames: some of it is told as a blow of its
 * own, as if a fire had lit it, so that one keg sets off the next. */
void sim_powder(int x, int y, int hue, unsigned random);

#endif
