#ifndef S_KIT_H
#define S_KIT_H

/* Things that are put down whole (s_kit.c). */

int kit_is(int item);
/* Put it down where the player looks: 1, or 0 if there is no room. */
int kit_put(int item);
/* With one in the hand: the frame of where it would stand. */
void kit_draw(struct Frame* f);

#endif
