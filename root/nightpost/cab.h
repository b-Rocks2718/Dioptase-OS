#ifndef NIGHTPOST_CAB_H
#define NIGHTPOST_CAB_H

#include "nightpost.h"

#define CAB_X 11
#define CAB_Y 42
#define CAB_WIDTH 208
#define CAB_HEIGHT 117

/* The windshield and instruments show the same occupied or departing block. */
struct CabApproach {
  int from;
  int to;
  int ticks;
};

/* Resolve the next landmark and its distance in timetable ticks. */
int cab_approach(struct CabApproach *approach, const struct Desk *desk,
                 const struct RailTrain *train);

/* Prepare the fixed sky and ground colors for one district's windshield. */
void cab_prepare(int district, unsigned terrain);

/* Paint a bounded RGB444 view into the desk's reusable windshield buffer. */
void cab_paint(unsigned short *pixels, const struct Desk *desk);

#endif
