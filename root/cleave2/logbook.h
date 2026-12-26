#ifndef CLEAVE_LOGBOOK_H
#define CLEAVE_LOGBOOK_H
#include "regions.h"

/* The machine's log. Its lines are written in tools/logbook.py and stand on walls
 * all over the game; who has stood before one has it, and can read all of them
 * in their order at the terminal in the hall. */

/* A line of the machine's log, and the region in which it can be found. */
struct LogLine {
  int region;                        /* where it is found, or one of LOG_* */
  int time;                          /* jiffies since the machine was started */
  char* text;
};
#define LOG_START -1                 /* known from the beginning */
#define LOG_NOW -2                   /* being written all the time, until the end */
#define LOG_END -3                   /* the last one, of which only the number is missing */
#define LOG_HERE -4                  /* the one after it, when all have come together */
extern struct LogLine log_lines[LOG_LINES];            /* regions.c */

/* How many of those that have to be found have been. */
int log_found(void);

/* Show it over the darkened picture until a key is pressed. */
void log_show(void);

#endif
