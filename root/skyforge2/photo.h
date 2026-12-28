#ifndef PHOTO_H
#define PHOTO_H
/* A photograph is a rectangular array of 0x0BGR pixels in shared memory.
 * Set or replace a slot on the parent between pictures, after icons_load.
 * Storage stays with the caller and must remain live and unchanged until
 * crew_wait drains the last bank using those pixels. A new registration
 * only updates future pictures. NULL clears a slot. Bad slots or sizes return -1. */
#define PHOTO_SLOTS 32               /* one per bit of the album word */
int photo_set(int number, unsigned short* pixels, int width, int height);
#endif
