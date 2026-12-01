#ifndef NIGHTPOST_H
#define NIGHTPOST_H

#include "rail.h"
#include "dispatch.h"
#include "run.h"
#include "records.h"
#include "tutorial.h"

#define DESK_WIDTH 320
#define DESK_HEIGHT 236
#define VGA_FRAMES_PER_SECOND 60
#define TICK_FRAMES (VGA_FRAMES_PER_SECOND / RAIL_HZ)
#define MENU_X 198
#define TUTORIAL_BUTTON_Y 45
#define TUTORIAL_BUTTON_H 16
#define TUTORIAL_FOOTER_Y 220
#define TUTORIAL_RESTART_X 220
#define TUTORIAL_TITLE_X 268
#define MENU_TOP 64
#define MENU_ROW 18
#define MENU_WIDTH 112
#define RUN_BUTTON_Y 175
#define RUN_BUTTON_H 18
#define SEED_BUTTON_X 192
#define SEED_BUTTON_Y 70
#define SEED_BUTTON_W 106
#define SEED_BUTTON_H 24
#define RUN_START_X 192
#define RUN_START_Y 125
#define RUN_WATCH_Y 150
#define RUN_RESUME_Y 175
#define RUN_ACTION_H 21
#define RECORD_TOP 86
#define RECORD_ROW 16
#define RECORD_LEFT 28
#define RECORD_WIDTH 138
#define CLOCK_X 232
#define CLOCK_Y 164
#define CLOCK_WIDTH 82
#define CLOCK_HEIGHT 22
#define FOCUS_Y 112
#define FOCUS_H 21
#define CARD_BUTTON_Y 136
#define CARD_BUTTON_H 11
#define CARD_ARROWS_Y 69
#define CARD_ARROWS_H 19
#define CARD_ARROW_W 17
#define CARD_FILE_Y 133
#define CARD_CLEAR_Y 146
#define CARD_ACTION_H 13
#define TAPE_LEFT 67
#define TAPE_WIDTH 237
#define TAPE_TOP 204
#define TAPE_HEIGHT 12
#define MANIFEST_TOP 64
#define MANIFEST_ROW 10

/* The desk views share one foreground display and one input loop. */
enum DeskScene {
  DESK_TITLE, DESK_ROUTE, DESK_MANUAL, DESK_RUN, DESK_REPORT, DESK_MANIFEST, DESK_PLAN,
  DESK_TUTORIAL
};

/* The desk owns one shift, its playback clock, and the physical pointer. */
struct Desk {
  struct RailState rail;
  struct Forecast forecast;
  struct SignalRelease release;
  struct RouteCards cards;
  struct Forecast card_preview;
  struct Ledger ledger;
  struct Receipt receipt;
  unsigned stamps;
  unsigned terrain;
  unsigned visual_frame;
  int chapter;
  int district;
  int scene;
  int title_tutorial;
  int tutorial_stage;
  int paused;
  int speed;
  int tick_phase;
  int focus;
  int manifest_job;
  int manifest_arrival[RAIL_MAX_JOBS];
  int card_index;
  int cab;
  int forecast_on;
  int time_span;
  int tape_first;
  int recalled;
  int recovery_tick;
  int code;
  int code_digits;
  int run_leg;
  int leg_grade[RUN_LEGS];
  int rehearsal;
  int suspended;
  int run_error;
  int record_status;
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

/* Read the waybill at a live engine's number token, or return -1. */
int desk_waybill_at(const struct Desk *desk, int x, int y);

/* Paint the changing trains, status, and pointer over the cached scene. */
void desk_draw(const struct Desk *desk);

#endif
