/* Keyboard and mouse; see input.h. */
#include "../crt/sys.h"
#include "../crt/terminal.h"
#include "../crt/ps2.h"
#include "../crt/mouse.h"
#include "fx.h"
#include "input.h"
#include "game.h"
#include "sand.h"

#define PRESSES 32

int input_speed = 5;
int input_invert;
int input_edge = 1;
int input_pages;

/* By key: 1 while it is held, 2 if that began too long ago to mean anything
 * now; see input_calm. */
static unsigned char down[256];
static int half_record = -1;         /* key code whose second byte is still to come */
static int presses[PRESSES];
static int press_in;
static int press_out;
static int buttons;                  /* mouse buttons held */
static int latched;                  /* controls pressed since the last tick, however briefly */
static int chosen;                   /* a place of the belt */
static int wheel;                    /* steps not yet reported */

static int move_x;                   /* mouse motion not yet turned into looking */
static int move_y;
static int carry_x;                  /* fractions left over, 1/16 angle units */
static int carry_y;

/* Only motion is reported, and none while the pointer is outside the window.
 * Where it is has to be worked out from that, and comes out wrong whenever it
 * has left the window and come back somewhere else. What matters is whether it
 * has just been pushed over the edge, and either of two things tells: it was
 * about to get there, as far as its place is known; or it has stopped in full
 * flight where the same has happened before. A hand slows down before it stops,
 * and what stops one twice at the same place is the edge. */
struct Axis {
  int at;                            /* where the pointer seems to be, 0..limit */
  int beyond;                        /* pixels it has gone on in one direction where the window ends */
  int limit;
  int speed[3];                      /* in the last pictures, newest first: pixels * 4 per refresh */
  int pushed;                        /* over the edge: -1, 0 or 1 */
  int flight;                        /* which way it went if it had not slowed down, or 0 */
  int wall[2];                       /* where such a motion has ended, towards 0 and towards limit */
};
static struct Axis px;
static struct Axis py;

/* The emulator can also hold on to the pointer (F10, --capture-mouse). Then there
 * is no edge, and motion goes on for ever: more of it in one go than the window is
 * wide tells. What tells the opposite is motion that has been stopped in full
 * flight a few times. */
static int captured;                 /* > 0: it does; so many such stops are forgiven */
#define ENDLESS 420                  /* pixels beyond the edge; not all of the width, as the place of
                                        the pointer is not that uncertain */
#define FORGIVEN 4

#define NOWHERE -1000                /* no wall known */
#define SWIFT 8                      /* speed at which hands do not stop at once */
#define HELD 20                      /* refreshes over the edge that must have been meant */

static int push_time;                /* ticks the pointer has been over the edge */
static int moved_at;                 /* refresh of the last motion ... */
static int polled_at;                /* ... and of the last look for one */

static int key_time;                 /* ticks an arrow key has been held */

/* Angle units (65536 to the turn) per pixel of slow motion. */
static int speeds[10] = {50, 14, 20, 28, 38, 50, 66, 86, 110, 140};

/* What a key does in the sandbox, which has more to do with fewer hands. */
static int sand_control(int key){
  if (key == KEY_TAB || key == 'b') return IN_PALETTE;
  if (key == KEY_CLICK_MIDDLE || key == 'v') return IN_PICK;
  if (key == 'm') return IN_MAP;
  if (key == 'n') return IN_BOOK;
  if (key == 'z') return IN_ROOT;
  if (key == 'x') return IN_BELL;
  if (key == 'g') return IN_BUILD;
  if (key == 'u') return IN_UNDO;
  if (key == 'y') return IN_REDO;
  if (key == 'h') return IN_BARE;
  return 0;
}

/* What a key does while playing. */
static int control_of(int key){
  if (sand_on){
    int own = sand_control(key);
    if (own) return own;
  }
  if (key == 'w') return IN_FORWARD;
  if (key == 's') return IN_BACK;
  if (key == 'a') return IN_LEFT;
  if (key == 'd') return IN_RIGHT;
  if (key == ' ') return IN_JUMP;
  if (key == KEY_LEFT_SHIFT || key == KEY_RIGHT_SHIFT) return IN_RUN;
  if (key == 'e' || key == KEY_ENTER) return IN_USE;
  if (key == KEY_CLICK_LEFT || key == 'q') return IN_DIG;
  if (key == KEY_CLICK_RIGHT || key == 'r') return IN_PUT;
  if (key == 'c' || key == KEY_LEFT_CTRL) return IN_DOWN;
  if (key == 'm' || key == 'p' || key == KEY_BACKSPACE) return IN_MENU;
  if (key == 'z') return IN_HOLD;
  if (key == 'f') return IN_FLY;
  if (key == 'b') return IN_PALETTE;
  if (key == 't') return IN_TIME;
  return 0;
}

/* A key has gone down: hold its control for at least one tick, and queue it for
 * the menus. A full queue loses the newest. */
static void press(int key){
  latched |= control_of(key);
  if (key >= '1' && key <= '9') chosen = key - '0';
  if (key == KEY_TAB && !sand_on) wheel += 1;
  if ((press_in + 1) % PRESSES == press_out) return;
  presses[press_in] = key;
  press_in = (press_in + 1) % PRESSES;
}

void input_calm(void){
  input_poll();
  press_in = 0;
  press_out = 0;
  latched = 0;
  chosen = 0;
  wheel = 0;
  move_x = 0;
  move_y = 0;
  px.pushed = 0;
  py.pushed = 0;
  /* Whoever still holds the key that has just chosen a line of a menu does not
   * mean to jump or to shoot. */
  for (int k = 0; k < 256; k++) if (down[k] && (control_of(k) & (IN_JUMP | IN_USE | IN_DIG | IN_PUT | IN_MENU))) down[k] = 2;
}

/* Take `at` for the pointer's place along an axis and forget what was known of
 * the window's edges. */
static void place(struct Axis* a, int at){
  a->at = at;
  a->beyond = 0;
  a->pushed = 0;
  a->flight = 0;
  a->wall[0] = NOWHERE;
  a->wall[1] = NOWHERE;
}

/* The pointer is known to be here (640 x 480). */
static void input_pointer(int x, int y){
  place(&px, x);
  place(&py, y);
}

void input_open(void){
  set_keyboard_raw(1);
  px.limit = 639;
  py.limit = 479;
  input_pointer(320, 240);
  /* The system has kept what the mouse did at the shell. A click among that,
   * into the window to be able to type, is not meant for the title. */
  while (getmouse() != 0);
  input_calm();
}

void input_close(void){
  set_keyboard_raw(0);
}

/* The last motion is over: remember where it was stopped along one axis. If it
 * went over an edge of the other axis, that is what stopped it, and nobody knows
 * how far it has moved along that edge since. */
static void settle(struct Axis* a, struct Axis* other){
  if (other->pushed && !a->pushed){
    a->wall[0] = NOWHERE;
    a->wall[1] = NOWHERE;
  } else if (a->flight){
    a->wall[a->flight > 0] = a->at;
  }
}

/* Follow the pointer along one axis: it has moved by d in the last `span`
 * refreshes, after resting for `rest`. */
static void track(struct Axis* a, int d, int span, int rest){
  int far = fx_abs(d);
  int way = (d > 0) - (d < 0);
  /* What was held over the edge comes back in right there. */
  if (rest > HELD && a->pushed * way < 0) place(a, a->pushed > 0 ? a->limit - (far >> 2) : far >> 2);
  if (rest > 1 || way * a->speed[0] <= 0){
    a->speed[0] = 0;
    a->speed[1] = 0;
  }
  a->speed[2] = a->speed[1];
  a->speed[1] = a->speed[0];
  a->speed[0] = d * 4 / span;
  int now = fx_abs(a->speed[0]);
  int before = fx_abs(a->speed[1]);
  /* The last step inside may have been cut short by the edge. */
  int swift = (now >= SWIFT && now * 5 >= before * 4) || (before >= SWIFT && before * 5 >= fx_abs(a->speed[2]) * 4);
  int next = (now > before ? now * 3 : before) * span / 4 + 3;
  int to = a->at + d;
  a->flight = swift ? way : 0;
  a->pushed = 0;
  if (way > 0 && to > a->limit - next) a->pushed = 1;
  if (way < 0 && to < next) a->pushed = -1;
  /* What cannot be if the window has an edge there. */
  if (rest > HELD || way * a->beyond < 0) a->beyond = 0;
  if (to > a->limit) a->beyond += to - a->limit;
  if (to < 0) a->beyond += to;
  if (fx_abs(a->beyond) > ENDLESS) captured = FORGIVEN;
  a->at = fx_clamp(to, 0, a->limit);
}

/* If it seems to have been stopped along an axis where it was stopped before:
 * its last full step, in quarter pixels; otherwise 0. The longer that is, the
 * further from the edge it can have been seen last. */
static int again(struct Axis* a, int span){
  int step = fx_max(fx_abs(a->speed[0]), fx_abs(a->speed[1])) * span;
  return a->flight && fx_abs(a->at - a->wall[a->flight > 0]) < step / 8 + 3 ? step : 0;
}

void input_poll(void){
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
        press(key);
      }
    }
  }
  int event;
  int dx = 0;
  int dy = 0;
  while ((event = getmouse()) != 0){
    int held = MOUSE_BUTTONS(event);
    dx += MOUSE_DX(event);
    dy += MOUSE_DY(event);
    wheel += MOUSE_WHEEL(event);
    if (held & ~buttons & MOUSE_BUTTON_LEFT) press(KEY_CLICK_LEFT);
    if (held & ~buttons & MOUSE_BUTTON_RIGHT) press(KEY_CLICK_RIGHT);
    if (held & ~buttons & MOUSE_BUTTON_MIDDLE) press(KEY_CLICK_MIDDLE);
    down[KEY_CLICK_LEFT] = (unsigned char)(!(held & MOUSE_BUTTON_LEFT) ? 0 : down[KEY_CLICK_LEFT] == 2 ? 2 : 1);
    down[KEY_CLICK_RIGHT] = (unsigned char)(!(held & MOUSE_BUTTON_RIGHT) ? 0 : down[KEY_CLICK_RIGHT] == 2 ? 2 : 1);
    buttons = held;
  }
  int now = get_vga_frame_counter();
  int span = fx_clamp(now - polled_at, 1, 4);
  polled_at = now;
  if (dx || dy){
    int rest = fx_max(now - moved_at - span, 0);
    if (rest > 2){
      settle(&px, &py);
      settle(&py, &px);
    }
    track(&px, dx, span, rest);
    track(&py, dy, span, rest);
    if (!px.pushed && !py.pushed){
      /* If both look like it, it was the edge that it went for. */
      int h = again(&px, span);
      int v = again(&py, span);
      if (h && h >= v) px.pushed = px.flight;
      else if (v) py.pushed = py.flight;
      if ((h || v) && captured) captured--;
    }
    push_time = 0;
    moved_at = now;
    move_x += dx;
    move_y += dy;
  }
}

int input_key(void){
  if (press_in == press_out) return 0;
  int key = presses[press_out];
  press_out = (press_out + 1) % PRESSES;
  return key;
}

void input_tick(struct Input* in){
  int held = 0;
  for (int k = 0; k < 256; k++) if (down[k] == 1) held |= control_of(k);
  in->held = held | latched;
  in->pressed = latched;
  in->slot = chosen;
  in->scroll = wheel;
  in->key = sand_on || input_pages ? input_key() : 0;
  in->cross = (down[KEY_RIGHT] != 0) | (down[KEY_LEFT] != 0) << 1 | (down[KEY_DOWN] != 0) << 2 | (down[KEY_UP] != 0) << 3;
  in->point_x = px.at >> 1;
  in->point_y = py.at >> 1;
  latched = 0;
  chosen = 0;
  wheel = 0;

  /* Mouse: fast motion counts up to double. */
  int fast = fx_min(fx_abs(move_x) + fx_abs(move_y), 32);
  int gain = speeds[input_speed] * (32 + fast) / 2;                    /* 1/16 units */
  carry_x += move_x * gain;
  carry_y -= (input_invert ? -move_y : move_y) * gain;
  move_x = 0;
  move_y = 0;
  in->turn = carry_x / 16;
  in->look = carry_y / 16;
  carry_x -= in->turn * 16;
  carry_y -= in->look * 16;
  if (input_edge && !captured && (px.pushed || py.pushed)){
    push_time++;
    int rate = fx_clamp(push_time * 14 - 28, 0, 440);
    in->turn += px.pushed * rate;
    in->look -= (input_invert ? -py.pushed : py.pushed) * (rate >> 1);
  }

  /* Arrow keys: a tap for a small correction, faster when held. */
  int h = (down[KEY_RIGHT] != 0) - (down[KEY_LEFT] != 0);
  int v = (down[KEY_UP] != 0) - (down[KEY_DOWN] != 0);
  if (h || v){
    key_time++;
    int rate = fx_min(90 + key_time * 22, 460);
    in->turn += h * rate;
    in->look += v * (rate * 3 / 4);
  } else {
    key_time = 0;
  }
}
