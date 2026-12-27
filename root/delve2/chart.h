#ifndef CHART_H
#define CHART_H
/* The places one has walked through: a bit for every place of a region's net of ways. */
#define CHART_REGIONS 8
#define CHART_BYTES 3000             /* for 24000 places, as many as way.c takes */
#define CHART_STEPS 11               /* so near to the player a place becomes known: 8 m on foot */
struct Chart {
  int nodes[CHART_REGIONS];          /* how many places the net had: one that was built anew is forgotten */
  unsigned char known[24000];        /* CHART_REGIONS * CHART_BYTES */
  short have[CHART_REGIONS];         /* crystals found there, and all there are */
  short all[CHART_REGIONS];
  int opened;                        /* one has looked at the map */
};
extern struct Chart g_chart;
extern unsigned char* g_chart_here;  /* the bits of the region one is in */

/* The region has changed. */
void chart_region(void);
/* Count the crystals of the region one is in: when it is left, and for the saved game. */
void chart_count(void);
/* How many places of this region are known. */
int chart_many(void);
/* Whether there is anything to draw of this region. */
int chart_any(void);
/* Cover the sheet with what is known now, the storey bright on which the player stands. */
void chart_make(void);
/* The next storey up (1) or down (-1) becomes the bright one; 0 if there is none. */
int chart_storey(int by);
/* The sheet and what is marked on it, `dy` rows further down. */
void chart_draw(struct Frame* f, int beat, int dy);
#endif
