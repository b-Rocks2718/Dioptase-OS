#ifndef FIREDAMP_SIGN_H
#define FIREDAMP_SIGN_H

/* The crystal of a salt hangs over whatever wants that fire: over a voice while it sings, over a note of the harp, over a
 * crust or a flower that he has just hit with another fire (game_wants). It is the icon that stands beside the lantern
 * while that salt burns, and it lies over the picture, so that no light of a hall changes its colours. */

/* One hangs at a place (1/256 cells) in this picture: that of a hue or, as in game_wants, of a special. There are only two
 * or three places for icons: when more ask at once the nearest ones get them. */
void sign_show(int x, int y, int what);

/* For the game: before anybody asks for one, and when the rest of that layer has been written. */
void sign_clear(void);
void sign_draw(void);

#endif
