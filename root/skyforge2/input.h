#ifndef INPUT_H
#define INPUT_H

/* What the player does in one beat: the keys (input.c), or a script on the development machine. */
struct Input {
  int held;                          /* IN_*: controls that are down */
  int pressed;                       /* those that went down since the last beat */
};
#define IN_DOWN 1                    /* nose down: the key S, unless the setting says otherwise */
#define IN_UP 2
#define IN_LEFT 4
#define IN_RIGHT 8
#define IN_FLARE 32
#define IN_DROP 64                   /* the special weapon */
#define IN_PUSH 128                  /* boost */
#define IN_ROLL 256
#define IN_BACK 2048                 /* look back */
#define IN_CAMERA 4096
#define IN_MAP 8192                  /* the goals */
#define IN_MENU 16384
#define IN_OK 32768
#define IN_LIST_UP 131072            /* the arrow keys and W S in lists: never turned round */
#define IN_LIST_DOWN 262144
#define IN_FIRE 524288               /* guns */
#define IN_BRAKE 1048576
#define IN_LOOP 2097152              /* a half loop */
#define IN_SWAP 4194304              /* the other special weapon */
#define IN_NEXT 8388608              /* another target */

/* Take the keyboard over, and give it back. */
void input_open(void);
void input_close(void);
/* Everything since the last beat. */
void input_beat(struct Input* in);
/* Forget what was pressed (after a menu, a change of scene). */
void input_clear(void);
#endif
