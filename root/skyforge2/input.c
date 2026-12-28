/* The keyboard: raw presses and releases from the terminal become controls that are held and
 * controls that were pressed since the last beat (input.h). A key that is hit between two beats
 * counts for one of them, however short it was. */
#include "../crt/sys.h"
#include "../crt/terminal.h"
#include "../crt/ps2.h"
#include "../crt/mouse.h"
#include "fx.h"
#include "input.h"

#define KEY_TAB 9

static unsigned char down[256];      /* by key: 1 while it is held, 2 if that is to mean nothing now */
static int half_record = -1;         /* key code whose second byte is still to come */
static int latched;                  /* controls pressed since the last beat */

/* What a key does. */
static int control_of(int key){
  if (key == 'w' || key == KEY_UP) return IN_UP | IN_LIST_UP;
  if (key == 's' || key == KEY_DOWN) return IN_DOWN | IN_LIST_DOWN;
  if (key == 'a' || key == KEY_LEFT) return IN_LEFT;
  if (key == 'd' || key == KEY_RIGHT) return IN_RIGHT;
  if (key == ' ') return IN_FIRE | IN_OK;
  if (key == 'j') return IN_FIRE;
  if (key == 'f' || key == 'k') return IN_DROP;
  if (key == KEY_LEFT_SHIFT || key == KEY_RIGHT_SHIFT) return IN_PUSH;
  if (key == 'c' || key == 'v') return IN_BRAKE;
  if (key == 'q' || key == 'l') return IN_ROLL;
  if (key == 'e' || key == 'i') return IN_FLARE;
  if (key == 'x') return IN_LOOP;
  if (key == 'r' || key == 'u') return IN_SWAP;
  if (key == 't') return IN_NEXT;
  if (key == 'z') return IN_BACK;
  if (key == 'b') return IN_CAMERA;
  if (key == 'm' || key == KEY_TAB) return IN_MAP;
  if (key == 'p' || key == KEY_BACKSPACE) return IN_MENU;
  if (key == KEY_ENTER) return IN_OK;
  return 0;
}

static int buttons;                  /* controls that the mouse holds: its left button fires, its right one is the special */

/* What the mouse has done: only its buttons count. */
static void clicks(void){
  unsigned event;
  while ((event = getmouse()) != 0){
    int now = (MOUSE_BUTTONS(event) & MOUSE_BUTTON_LEFT ? IN_FIRE : 0) | (MOUSE_BUTTONS(event) & MOUSE_BUTTON_RIGHT ? IN_DROP : 0) | (MOUSE_BUTTONS(event) & MOUSE_BUTTON_MIDDLE ? IN_ROLL : 0);
    latched |= now & ~buttons;
    buttons = now;
  }
}

/* Take in what has arrived. */
static void poll(void){
  unsigned char buf[32];
  int waiting = fd_bytes_available(STDIN);
  while (waiting > 0){
    int n = read(STDIN, buf, waiting < 32 ? waiting : 32);
    if (n <= 0) break;
    waiting -= n;
    for (int i = 0; i < n; i++){
      if (half_record < 0){
        half_record = buf[i];
        continue;
      }
      int key = half_record;
      half_record = -1;
      if (buf[i] == TERMINAL_RAW_RELEASE) down[key] = 0;
      else if (!down[key]){
        down[key] = 1;
        latched |= control_of(key);
      }
    }
  }
  clicks();
}

void input_open(void){
  set_keyboard_raw(1);
  input_clear();
}

void input_close(void){ set_keyboard_raw(0); }

void input_clear(void){
  poll();
  latched = 0;
  /* Whoever still holds the key that has chosen a line of a menu does not mean to fire. */
  for (int k = 0; k < 256; k++) if (down[k] && !(control_of(k) & (IN_UP | IN_DOWN | IN_LEFT | IN_RIGHT))) down[k] = 2;
}

void input_beat(struct Input* in){
  poll();
  int held = buttons;
  for (int k = 0; k < 256; k++) if (down[k] == 1) held |= control_of(k);
  in->held = held | latched;
  in->pressed = latched;
  latched = 0;
}
