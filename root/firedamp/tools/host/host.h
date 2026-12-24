#ifndef FIREDAMP_HOST_H
#define FIREDAMP_HOST_H

#include <stdio.h>

/* What the stand-ins for the machine offer to the programs that test the game
 * on the development machine. */

/* The game's directory: stands for /firedamp on the guest. */
extern char* host_root;

/* Where the game's save file goes, or NULL to write nothing at all. */
extern char* host_save;

/* For trying what is left when a machine stops while a file is being written: the files
 * of a pair (save.h) are really two, and the program ends after so many bytes of a file
 * (-1: it does not). */
extern int host_apart;
extern int host_cut;

/* Refreshes of the screen that have passed: the game's clock. */
extern int host_frames;

/* 0: nothing is painted (much faster); light and matter go on. */
extern int host_paint;

/* The last picture, PICTURE_W wide, as crew.c would have shown it. */
extern unsigned short* host_picture;

/* What it was painted from (scene.h). */
extern struct Scene* host_scene;

/* What a player would see: 640 x 480 pixels of 0x0BGR, the picture with tiles
 * and sprites over it. */
void host_screen(unsigned short* out);

/* Save it as a PPM file, or append it to one that has been opened: many in a row are
 * a film for programs that take one like that. */
void host_shot(char* path);
void host_shot_to(FILE* f);

/* A key goes down or up; the same numbers as on the guest (input.h). */
void host_key(int key, int down);

/* The last sounds that were asked for, newest at (host_sounds - 1) & 63. */
struct HostSound { int frame; int effect; int loud; int pitch; };
extern struct HostSound host_sound[64];
extern int host_sounds;
extern int host_music;
extern int host_spoken;              /* last line of the script */

/* From now on everything that is to be heard is written into this file, as a timeline
 * for tools/sound/render.py. NULL to stop, which an attempt in a copy of the game must
 * do. */
void host_hear(char* path);

#endif
