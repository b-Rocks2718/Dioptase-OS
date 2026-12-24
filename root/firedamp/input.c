/* Keyboard and mouse; see input.h. Runs in the main process. */
#include "../crt/sys.h"
#include "../crt/terminal.h"
#include "../crt/ps2.h"
#include "../crt/mouse.h"
#include "../crt/unistd.h"
#include "num.h"
#include "input.h"

#define PRESSES 32

int input_x = 320;
int input_y = 240;
int input_moved = -100000;
int input_wheel;

static int half_record = -1;         /* key code whose second byte is still to come */
static int presses[PRESSES];
static int press_in;
static int press_out;
static int buttons;                  /* mouse buttons held */

/* Note that a key has gone down. Presses that nobody asks for are lost once PRESSES of
 * them wait. */
static void press(int key){
  input_held[key] = 1;
  if ((press_in + 1) % PRESSES == press_out) return;
  presses[press_in] = key;
  press_in = (press_in + 1) % PRESSES;
}

void input_open(void){
  set_keyboard_raw(1);
  /* The system has kept what the mouse did at the shell. */
  while (getmouse() != 0);
  input_calm();
}

void input_close(void){
  set_keyboard_raw(0);
}

void input_calm(void){
  input_poll();
  press_in = 0;
  press_out = 0;
}

void input_poll(void){
  unsigned char buf[32];
  int event;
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
      if (buf[i] == TERMINAL_RAW_RELEASE) input_held[key] = 0;
      else if (!input_held[key]) press(key);
    }
  }
  while ((event = getmouse()) != 0){
    int held = MOUSE_BUTTONS(event);
    int changed = held ^ buttons;
    input_x = num_clamp(input_x + MOUSE_DX(event), 0, 639);
    input_y = num_clamp(input_y + MOUSE_DY(event), 0, 479);
    input_moved = get_vga_frame_counter();
    input_wheel += MOUSE_WHEEL(event);
    if (changed & MOUSE_BUTTON_LEFT){
      if (held & MOUSE_BUTTON_LEFT) press(KEY_CLICK_LEFT);
      else input_held[KEY_CLICK_LEFT] = 0;
    }
    if (changed & MOUSE_BUTTON_RIGHT){
      if (held & MOUSE_BUTTON_RIGHT) press(KEY_CLICK_RIGHT);
      else input_held[KEY_CLICK_RIGHT] = 0;
    }
    buttons = held;
  }
}

int input_key(void){
  if (press_in == press_out) return 0;
  int key = presses[press_out];
  press_out = (press_out + 1) % PRESSES;
  return key;
}
