#ifndef NIGHTPOST_LANDSCAPE_H
#define NIGHTPOST_LANDSCAPE_H

/* Use only the full VGA rows exposed to the foreground process. */
#define LANDSCAPE_WIDTH 320
#define LANDSCAPE_HEIGHT 236
#define POSTCARD_TRAIN_X 75
#define POSTCARD_TRAIN_Y 123
#define POSTCARD_TRAIN_W 147
#define POSTCARD_TRAIN_H 27

/* Paint the selected district, or the title scene for chapter -1, into caller-owned RGB444 RAM. */
void paint_landscape(unsigned short *pixels, int chapter, unsigned variation);

/* Paint the postcard locomotive and its cars in the sprite's source rectangle. */
void paint_postcard_train(unsigned short *pixels);

#endif
