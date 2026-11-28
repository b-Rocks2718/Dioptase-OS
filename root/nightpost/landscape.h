#ifndef NIGHTPOST_LANDSCAPE_H
#define NIGHTPOST_LANDSCAPE_H

/* Use only the full VGA rows exposed to the foreground process. */
#define LANDSCAPE_WIDTH 320
#define LANDSCAPE_HEIGHT 236

/* Paint the selected district, or the title scene for chapter -1, into caller-owned RGB444 RAM. */
void paint_landscape(unsigned short *pixels, int chapter);

#endif
