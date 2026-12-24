#ifndef FIREDAMP_FIRE_H
#define FIREDAMP_FIRE_H
#include "cell.h"

/* What fire looks like in each of its hues (cell.h), for everything that is not
 * a cell: sparks, projectiles, gills, lamps. One hue more than the world knows
 * stands for the cold glimmer of the Damp. */
#define HUE_DAMP 8
#define FIRE_HUES 9

/* Work out the tables. Call after skin_init. */
void fire_init(void);

/* A glowing tone, from 0 dull to 7 white hot. */
unsigned fire_tone(int hue, int heat);

/* What skin_tint has to be for a part that is painted in glowing white, so that it
 * has the colour of a fire. */
unsigned fire_tint(int hue);

/* What skin_tint has to be for something in SKIN_WHITE, so that it blazes in the pure
 * colour of a fire: mixed with white, 0..256, and with so much of its brightness, 0..256. */
unsigned fire_blaze(int hue, int white, int bright);

/* The tones as colours for drawing creatures (skin.h). */
#define SKIN_FIRES 176               /* FIRE_HUES x 8 of them, up to 247 */
#define SKIN_FIRE(hue, heat) (SKIN_FIRES + ((hue) << 3) + (heat))

/* A part of the colour, 0..256, by channel: 0 red, 1 green, 2 blue. */
int fire_part(int hue, int channel);

/* Light of a hue at a place: how many blocks it reaches, and how strong it is
 * (1024 = full light close by). */
void fire_lamp(int x, int y, int reach, int hue, int strength);

/* The colour for a cell of the tile layer, RGB332. */
int fire_ink(int hue);

/* The same heat as a colour of the screen, for sprites. */
int fire_screen(int hue, int heat);

#endif
