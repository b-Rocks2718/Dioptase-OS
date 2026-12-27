#ifndef INPUT_H
#define INPUT_H

/* What the player does in one beat: the keys (input.c), or a script on the development machine. */
struct Input {
  int held;                          /* IN_*: controls that are down */
  int pressed;                       /* those that went down since the last beat */
  int turn;                          /* mouse to the right, -256..256, 0 when it is not used */
};
#define IN_GAS 1
#define IN_BRAKE 2
#define IN_LEFT 4
#define IN_RIGHT 8
#define IN_DRIFT 16
#define IN_RUSH 32                   /* overdrive */
#define IN_SHUNT_L 64
#define IN_SHUNT_R 128
#define IN_FLASH 256
#define IN_RADIO 512
#define IN_BACK 1024                 /* look back */
#define IN_CAMERA 2048
#define IN_MAP 4096
#define IN_MENU 8192
#define IN_UP 16384                  /* in menus */
#define IN_DOWN 32768
#define IN_OK 65536

#define KEY_TAB 9

/* Take the keyboard over, and give it back. */
void input_open(void);
void input_close(void);
/* Everything since the last beat. */
void input_beat(struct Input* in);
/* Forget what was pressed (after a menu, a change of region). */
void input_clear(void);
#endif
