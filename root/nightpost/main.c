/* NIGHT POST runs in user mode. The terminal owns keyboard translation and
 * restores its display after exec returns. Mouse and VGA access use the CRT
 * traps. No privileged I/O, threads, TLS, or manual register use is needed. */
#include "nightpost.h"
#include "sound.h"
#include "../crt/fcntl.h"
#include "../crt/mouse.h"
#include "../crt/print.h"
#include "../crt/ps2.h"
#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/vga.h"

#define KEY_ESCAPE 27
#define RAW_RELEASE_FLAG 0x100
#define VGA_PROBE_JIFFIES 3000
#define MAX_FRAME_CATCHUP (2 * TICK_FRAMES)
#define INPUT_BUDGET 48
#define HIT_RADIUS 11
#define ALL_STAMPS ((1u << RAIL_SHIFTS) - 1u)
#define LOG_MARKER 0x80

static const char signal_keys[9] = "asdfgjkl";
static char log_path[24] = "/nightpost/dispatch.log";
static struct Desk desk;
static int manual_return;
static int layout_changed = 1;
static int quitting;
static int raw_keyboard;
static int partial_key = -1;
static unsigned char down[256];
static int mouse_buttons;

/* Read the route ledger; a new installation starts with every stamp blank. */
static unsigned load_log(void) {
  int fd = open_existing(log_path);
  if (fd < 0) return 0;
  unsigned char byte = 0;
  int count = read(fd, &byte, 1);
  close(fd);
  if (count != 1 || (byte & ~ALL_STAMPS) != LOG_MARKER) return 0;
  return byte & ALL_STAMPS;
}

/* Update the complete stamp mask in one byte without truncating the old log. */
static int save_log(void) {
  int fd = open(log_path);
  if (fd < 0) return 0;
  unsigned char byte = LOG_MARKER | desk.stamps;
  int written = write(fd, &byte, 1);
  int closed = close(fd);
  return written == 1 && closed == 0;
}

/* Pick an unfinished shift without locking any of the routes in the ledger. */
static int next_unstamped(int start) {
  int chapter = start;
  for (int i = 0; i < RAIL_SHIFTS; ++i) {
    if (chapter >= RAIL_SHIFTS) chapter = 0;
    if (!(desk.stamps & (1u << chapter))) return chapter;
    ++chapter;
  }
  return 0;
}

/* Wait for the documented VGA frame counter before taking the terminal over. */
static int probe_vga(void) {
  unsigned before = get_vga_frame_counter();
  unsigned began = get_current_jiffies();
  while (get_vga_frame_counter() == before) {
    if (get_current_jiffies() - began >= VGA_PROBE_JIFFIES) return 0;
    sleep(1);
  }
  return 1;
}

/* Start every shift on hold so the dispatcher can inspect the timetable. */
static void open_shift(int chapter) {
  desk.chapter = chapter;
  rail_start(&desk.rail, chapter);
  desk.scene = DESK_ROUTE;
  desk.paused = 1;
  desk.speed = 1;
  desk.tick_phase = 0;
  layout_changed = 1;
}

/* Return to the ledger with the just-played route still selected. */
static void open_ledger(void) {
  desk.scene = DESK_TITLE;
  layout_changed = 1;
}

/* Keep a shift paused while the player reads the dispatch manual. */
static void toggle_manual(void) {
  if (desk.scene == DESK_MANUAL) {
    desk.scene = manual_return;
  } else {
    manual_return = desk.scene;
    desk.scene = DESK_MANUAL;
    desk.paused = 1;
  }
  layout_changed = 1;
}

/* Stamp the route after the final scheduled delivery and announce outcomes. */
static void advance_shift(void) {
  int event = rail_step(&desk.rail);
  if (event & RAIL_EVENT_CLEAR) {
    desk.stamps |= 1u << desk.chapter;
    desk.save_failed = !save_log();
    sound_cue(SOUND_CLEAR);
  } else if (event & RAIL_EVENT_FAULT) {
    sound_cue(SOUND_FAULT);
  } else if (event & RAIL_EVENT_DELIVERY) {
    sound_cue(SOUND_DELIVERY);
  }
}

/* Run, retry, or advance using the same action on the clock and Enter key. */
static void route_confirm(void) {
  if (desk.rail.status == RAIL_CLEAR) {
    if (desk.chapter + 1 < RAIL_SHIFTS) open_shift(desk.chapter + 1);
    else open_ledger();
  } else if (desk.rail.status == RAIL_FAULT) {
    open_shift(desk.chapter);
  } else {
    desk.paused = !desk.paused;
  }
}

/* Play the lever cue only if the selected switch or signal exists. */
static void toggle_lever(int junction, int signal) {
  if (junction >= 0 && rail_switch(&desk.rail, junction)) {
    sound_cue(SOUND_SWITCH);
  } else if (signal >= 0 && rail_signal(&desk.rail, signal)) {
    sound_cue(SOUND_SIGNAL);
  }
}

/* Interpret one key press in the visible scene. */
static void handle_key(int key) {
  if (key == 'q') {
    quitting = 1;
    return;
  }
  if (key == 'm') {
    sound_toggle();
    return;
  }
  if (key == 'h' || (desk.scene == DESK_MANUAL &&
                    (key == KEY_ENTER || key == KEY_ESCAPE))) {
    toggle_manual();
    return;
  }
  if (desk.scene == DESK_MANUAL) return;
  if (desk.scene == DESK_TITLE) {
    if (key == KEY_ENTER || key == ' ') open_shift(desk.chapter);
    if (key == KEY_UP || key == KEY_LEFT) {
      desk.chapter = (desk.chapter + RAIL_SHIFTS - 1) % RAIL_SHIFTS;
    }
    if (key == KEY_DOWN || key == KEY_RIGHT) {
      desk.chapter = (desk.chapter + 1) % RAIL_SHIFTS;
    }
    if (key >= '1' && key < '1' + RAIL_SHIFTS) open_shift(key - '1');
    return;
  }
  if (key == KEY_ESCAPE) open_ledger();
  else if (key == 'r') open_shift(desk.chapter);
  else if (key == KEY_ENTER || key == ' ') route_confirm();
  else if (desk.rail.status == RAIL_RUNNING) {
    if (key == 'x') desk.speed = 3 - desk.speed;
    else if (key == '.' && desk.paused) {
      desk.tick_phase = 0;
      advance_shift();
    } else if (key >= '1' && key <= '9') {
      toggle_lever(key - '1', -1);
    } else {
      for (int i = 0; i < desk.rail.shift->signal_count; ++i) {
        if (key == signal_keys[i]) toggle_lever(-1, i);
      }
    }
  }
}

/* Process native release records once so host key repeat cannot flap levers. */
static void raw_event(int key, int release) {
  if (release) down[key] = 0;
  else if (!down[key]) {
    down[key] = 1;
    handle_key(key);
  }
}

/* Preserve the first byte of a raw terminal record across short reads. */
static void poll_keyboard(void) {
  for (int i = 0; i < INPUT_BUDGET && !quitting; ++i) {
    int count = fd_bytes_available(STDIN);
    if (count < 0) {
      int event = getkey();
      if (!event) return;
      raw_event(event & 255, event & RAW_RELEASE_FLAG);
    } else {
      unsigned char byte;
      if (count == 0 || read(STDIN, &byte, 1) != 1) return;
      if (!raw_keyboard) handle_key(byte == '\n' ? KEY_ENTER : byte);
      else if (partial_key < 0) partial_key = byte;
      else {
        raw_event(partial_key, byte);
        partial_key = -1;
      }
    }
  }
}

/* Constrain the relative mouse pointer to pixels represented by the board. */
static int clamp_position(int x, int limit) {
  if (x < 0) return 0;
  if (x >= limit) return limit - 1;
  return x;
}

/* Interpret a PS/2 delta byte as a signed value without signed shifts. */
static int mouse_delta(unsigned word, int shift) {
  int byte = (word >> shift) & 255;
  return byte >= 128 ? byte - 256 : byte;
}

/* A click selects the closest lever, including closely spaced sidings. */
static void click_lever(int x, int y) {
  const struct RailShift *shift = desk.rail.shift;
  int nearest = -1;
  int distance = HIT_RADIUS * HIT_RADIUS;
  for (int i = 0; i < shift->node_count; ++i) {
    const struct RailNode *node = shift->nodes + i;
    if (node->junction < 0 && node->signal < 0) continue;
    int dx = x - node->x;
    int dy = y - node->y;
    int squared = dx * dx + dy * dy;
    if (squared < distance) {
      nearest = i;
      distance = squared;
    }
  }
  if (nearest >= 0) {
    const struct RailNode *node = shift->nodes + nearest;
    toggle_lever(node->junction, node->signal);
  }
}

/* Dispatch clicks in the active scene using the same actions as the keys. */
static void click_desk(int x, int y) {
  if (desk.scene == DESK_MANUAL) {
    toggle_manual();
  } else if (desk.scene == DESK_TITLE) {
    if (x >= MENU_X && x < MENU_X + MENU_WIDTH && y >= MENU_TOP &&
        y < MENU_TOP + MENU_ROW * RAIL_SHIFTS) {
      open_shift((y - MENU_TOP) / MENU_ROW);
    } else if (y >= 207 && x < 147) {
      open_shift(desk.chapter);
    } else if (y >= 207 && x >= MENU_X) {
      toggle_manual();
    }
  } else if (x >= CLOCK_X && x < CLOCK_X + CLOCK_WIDTH &&
             y >= CLOCK_Y && y < CLOCK_Y + CLOCK_HEIGHT) {
    route_confirm();
  } else if (desk.rail.status == RAIL_RUNNING) {
    click_lever(x, y);
  }
}

/* Accumulate relative screen-pixel motion and click only on make edges. */
static void poll_mouse(void) {
  for (int i = 0; i < INPUT_BUDGET; ++i) {
    unsigned event = getmouse();
    if (!event) return;
    desk.mouse_visible = 1;
    desk.mouse_x = clamp_position(desk.mouse_x + mouse_delta(event, 8),
                                  DESK_WIDTH * 2);
    desk.mouse_y = clamp_position(desk.mouse_y + mouse_delta(event, 16),
                                  DESK_HEIGHT * 2);
    int buttons = MOUSE_BUTTONS(event);
    if ((buttons & MOUSE_BUTTON_LEFT) && !(mouse_buttons & MOUSE_BUTTON_LEFT)) {
      click_desk(desk.mouse_x >> 1, desk.mouse_y >> 1);
    }
    mouse_buttons = buttons;
  }
}

/* Keep the timetable proportional to VGA frames, with bounded catch-up when
 * foreground rendering briefly misses a beat. Hold freezes even interpolation. */
static void run_clock(unsigned frames) {
  if (desk.scene != DESK_ROUTE || desk.paused ||
      desk.rail.status != RAIL_RUNNING) return;
  if (frames > MAX_FRAME_CATCHUP) frames = MAX_FRAME_CATCHUP;
  desk.tick_phase += (int)frames * desk.speed;
  while (desk.tick_phase >= TICK_FRAMES && desk.rail.status == RAIL_RUNNING) {
    desk.tick_phase -= TICK_FRAMES;
    advance_shift();
  }
  if (desk.rail.status != RAIL_RUNNING) desk.tick_phase = 0;
}

/* Enter the foreground desk, then hand keyboard, display, and PCM back on exit. */
int main(void) {
  if (!probe_vga()) {
    puts("nightpost: VGA frame clock did not advance; boot with VGA enabled\n");
    return 1;
  }
  puts("\x1b[?25l\x1b[2J");
  raw_keyboard = set_keyboard_raw(1) == 0;
  if (!desk_open()) {
    if (raw_keyboard) set_keyboard_raw(0);
    return 1;
  }
  desk.stamps = load_log();
  desk.chapter = next_unstamped(0);
  desk.mouse_x = TILE_ROW_WIDTH * TILE_HEIGHT / 2;
  desk.mouse_y = TILE_COL_HEIGHT * TILE_HEIGHT / 2;
  open_ledger();
  sound_start();
  unsigned frame = get_vga_frame_counter();
  while (!quitting) {
    unsigned now = get_vga_frame_counter();
    run_clock(now - frame);
    frame = now;
    desk.visual_frame = now;
    poll_keyboard();
    poll_mouse();
    desk.muted = sound_muted();
    if (quitting) break;
    if (layout_changed) {
      layout_changed = 0;
      desk_scene(&desk);
      frame = get_vga_frame_counter();
    }
    desk_draw(&desk);
    sound_update();
    do {
      sleep(1);
    } while (get_vga_frame_counter() == frame);
  }
  sound_stop();
  if (raw_keyboard) set_keyboard_raw(0);
  if (desk.save_failed && !save_log()) {
    puts("nightpost: could not write /nightpost/dispatch.log; check SD1\n");
  }
  return 0;
}
