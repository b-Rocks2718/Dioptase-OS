#ifndef FIGURE_H
#define FIGURE_H
#include "figure_format.h"
#include "figures.h"

#ifndef HOST_BUILD
/* Read one more page of an already mapped figure, or return zero. */
int figure_warm(void);
#endif

/* The names of the files, one after the other, in the order of the numbers in figures.h
 * (figure_names.c, generated; this is more than it can have). */
extern char figure_names[4096];

#endif
