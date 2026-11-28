#ifndef NIGHTPOST_H
#define NIGHTPOST_H

#include "rail.h"

#define DESK_WIDTH 320
#define DESK_HEIGHT 236
#define VGA_FRAMES_PER_SECOND 60
#define TICK_FRAMES (VGA_FRAMES_PER_SECOND / RAIL_HZ)
#define MENU_X 198
#define MENU_TOP 50
#define MENU_ROW 18
#define MENU_WIDTH 112
#define CLOCK_X 232
#define CLOCK_Y 164
#define CLOCK_WIDTH 82
#define CLOCK_HEIGHT 22

/* The title ledger, route board, and controls card share one VGA display. */
enum DeskScene { DESK_TITLE, DESK_ROUTE, DESK_MANUAL };

/* The desk owns one shift, its playback clock, and the physical pointer. */
struct Desk {
  struct RailState rail;
  unsigned stamps;
  unsigned visual_frame;
  int chapter;
  int scene;
  int paused;
  int speed;
  int tick_phase;
  int mouse_x;
  int mouse_y;
  int mouse_visible;
  int muted;
  int save_failed;
};

/* Borrow the documented VGA mappings and install transparent text tiles. */
int desk_open(void);

/* Cache the scene and copy its stationary artwork into the VGA pixel layer. */
void desk_scene(const struct Desk *desk);

/* Paint the changing trains, status, and pointer over the cached scene. */
void desk_draw(const struct Desk *desk);

#endif
