/* The keyboard: raw presses and releases from the terminal become controls that are held and
 * controls that were pressed since the last beat (input.h). A key that is hit between two beats
 * counts for one of them, however short it was. */
#include "../crt/sys.h"
#include "../crt/terminal.h"
#include "../crt/ps2.h"
#include "../crt/mouse.h"
#include "fx.h"
#include "input.h"

static unsigned char down[256];      /* by key: 1 while it is held, 2 if that is to mean nothing now */
static int half_record = -1;         /* key code whose second byte is still to come */
static int latched;                  /* controls pressed since the last beat */

/* What a key does. */
static int control_of(int key){
  if (key == 'w') return IN_GAS;
  if (key == KEY_UP) return IN_GAS | IN_UP;
  if (key == 's') return IN_BRAKE;
  if (key == KEY_DOWN) return IN_BRAKE | IN_DOWN;
  if (key == 'a' || key == KEY_LEFT) return IN_LEFT;
  if (key == 'd' || key == KEY_RIGHT) return IN_RIGHT;
  if (key == ' ') return IN_DRIFT | IN_OK;
  if (key == KEY_LEFT_SHIFT || key == KEY_RIGHT_SHIFT) return IN_RUSH;
  if (key == 'q') return IN_SHUNT_L;
  if (key == 'e') return IN_SHUNT_R;
  if (key == 'f') return IN_FLASH;
  if (key == 'r') return IN_RADIO;
  if (key == 'z') return IN_BACK;
  if (key == 'c') return IN_CAMERA;
  if (key == 'm' || key == KEY_TAB) return IN_MAP;
  if (key == 'p' || key == KEY_BACKSPACE) return IN_MENU;
  if (key == KEY_ENTER) return IN_OK;
  return 0;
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
  while (getmouse() != 0);           /* the mouse is not used, but its events must not pile up */
}

void input_open(void){
  set_keyboard_raw(1);
  input_clear();
}

void input_close(void){ set_keyboard_raw(0); }

void input_clear(void){
  poll();
  latched = 0;
  /* Whoever still holds the key that has chosen a line of a menu does not mean to drift. */
  for (int k = 0; k < 256; k++) if (down[k] && !(control_of(k) & (IN_GAS | IN_BRAKE | IN_LEFT | IN_RIGHT))) down[k] = 2;
}

void input_beat(struct Input* in){
  poll();
  int held = 0;
  for (int k = 0; k < 256; k++) if (down[k] == 1) held |= control_of(k);
  in->held = held | latched;
  in->pressed = latched;
  in->turn = 0;
  latched = 0;
}
