#ifndef PHOTO_H
#define PHOTO_H
#include "game.h"

/* The photographer (photo.c): somebody who stands beside the road with a camera on three legs. Whoever comes
 * by in style is photographed. */

/* Read those of the night that goes on. */
void photos_load(void);

/* A region has been entered. */
void photos_open(void);
/* Once a beat for each thing of this kind. */
void photo_near(int thing);
/* The camera of a thing has been lowered: we have come by without style. */
int photo_lowered(int thing);

/* While a photograph is shown the game stands still: beats since the shutter, 0 none. */
int photo_runs(void);
/* The thing whose camera it was, NONE. */
int photo_by(void);
void photo_beat(void);
/* From where it was taken; and the paper over the finished picture. */
void photo_eye(struct Camera* cam);
void photo_draw(struct Frame* f);

/* The next picture that is drawn is the one to be kept: whoever has drawn it gives it to photo_develop. */
int photo_wanted(void);
void photo_develop(unsigned short* pic);
#endif
