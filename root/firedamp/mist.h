#ifndef FIREDAMP_MIST_H
#define FIREDAMP_MIST_H

/* The mist on heavy air. Blackdamp takes the light much as ordinary darkness does, and nobody
 * would see where it begins, though it puts out every fire: so a thin mist lies on top of it
 * and drifts to and fro. */

/* Look for the top of it in some columns of the picture; once a tick. */
void mist_tick(void);

/* Put it into the scene. */
void mist_draw(void);

#endif
