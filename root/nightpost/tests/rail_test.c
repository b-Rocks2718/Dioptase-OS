/*
 * Drive the dispatcher with recorded lever changes. Every timetable should
 * clear, while known wrong routes and conflicting moves should stop the
 * simulation and preserve their incident on the board.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../rail.h"

/* One lever change after the specified tick and before the following tick. */
struct Lever {
  int tick;
  int junction;
  int signal;
};

/* Negative control indices leave that set of levers alone. */
#define POINT(tick, index) {tick, index, -1}
#define SIGNAL(tick, index) {tick, -1, index}
#define COUNT(items) (sizeof(items) / sizeof((items)[0]))

/* Replay a human-executable dispatch and verify the terminal state and events. */
static void clear_shift(int chapter, const struct Lever *changes, size_t count) {
  struct RailState state;
  rail_start(&state, chapter);
  size_t next = 0;
  int events = 0;
  int last_dispatch = state.shift->jobs[state.shift->job_count - 1].tick;
  while (state.status == RAIL_RUNNING && state.ticks < last_dispatch + 300) {
    while (next < count && changes[next].tick == state.ticks) {
      const struct Lever *lever = &changes[next++];
      if (lever->junction >= 0) assert(rail_switch(&state, lever->junction));
      if (lever->signal >= 0) assert(rail_signal(&state, lever->signal));
    }
    int delivered_before = state.delivered;
    events = rail_step(&state);
    assert(((events & RAIL_EVENT_DELIVERY) != 0) == (state.delivered > delivered_before));
  }
  if (state.status != RAIL_CLEAR) {
    fprintf(stderr, "%s stopped at tick %d, node %d: %s (%d delivered)\n",
            state.shift->name, state.ticks, state.incident.node,
            state.incident.reason ? state.incident.reason : "dispatch did not finish", state.delivered);
    for (int i = 0; i < RAIL_MAX_TRAINS; ++i) {
      const struct RailTrain *train = &state.trains[i];
      if (!train->active) continue;
      fprintf(stderr, "  train %d, color %d: %d -> %d at %d/%d\n",
              i, train->color, train->from, train->to, train->progress, train->duration);
    }
  }
  assert(state.status == RAIL_CLEAR && "each shift must have a collision-free solution");
  assert(state.next_job == state.shift->job_count);
  assert(state.delivered == state.shift->job_count);
  assert(state.on_time == state.delivered && "the authored solutions meet every deadline");
  assert(events & RAIL_EVENT_CLEAR);
  assert(!rail_step(&state) && "a finished shift should stop advancing");
  assert(next == count);
}

/* Check every authored timetable, including the three-route final dispatch. */
static void play_campaign(void) {
  const struct Lever meadow[] = {
    POINT(52, 0), POINT(170, 0)
  };
  const struct Lever gloam[] = {
    SIGNAL(0, 1), SIGNAL(67, 1), POINT(90, 1), SIGNAL(100, 1),
    POINT(130, 1), SIGNAL(161, 1), POINT(190, 1)
  };
  const struct Lever heron[] = {
    POINT(0, 1), POINT(150, 0), POINT(150, 1), POINT(305, 0), POINT(305, 1)
  };
  const struct Lever frost[] = {
    POINT(50, 0), POINT(90, 0), POINT(100, 2), POINT(130, 0), POINT(130, 1),
    POINT(165, 0), POINT(170, 2), POINT(190, 1), POINT(234, 0), POINT(235, 2),
    POINT(252, 1), POINT(330, 2)
  };
  const struct Lever harbor[] = {
    SIGNAL(0, 1), POINT(0, 0), POINT(0, 2), POINT(0, 3), SIGNAL(57, 1),
    POINT(175, 3), SIGNAL(250, 2), POINT(270, 0), POINT(270, 1),
    POINT(270, 2), POINT(270, 3), SIGNAL(285, 2), POINT(400, 0)
  };
  const struct Lever dawn[] = {
    SIGNAL(0, 1), POINT(0, 0), POINT(0, 3), POINT(0, 4),
    SIGNAL(45, 1), POINT(68, 1), POINT(149, 5), POINT(172, 5),
    POINT(260, 0), POINT(260, 4), SIGNAL(280, 0), SIGNAL(310, 0),
    POINT(355, 2), POINT(395, 5), POINT(470, 5),
    POINT(520, 1), POINT(520, 4), SIGNAL(540, 1), SIGNAL(540, 2),
    SIGNAL(590, 2), SIGNAL(591, 1), POINT(625, 3),
    POINT(694, 0), POINT(694, 5), POINT(726, 0), POINT(740, 5)
  };
  clear_shift(0, meadow, COUNT(meadow));
  clear_shift(1, gloam, COUNT(gloam));
  clear_shift(2, heron, COUNT(heron));
  clear_shift(3, frost, COUNT(frost));
  clear_shift(4, harbor, COUNT(harbor));
  clear_shift(5, dawn, COUNT(dawn));
}

/* A recorded failure includes the location and remains unchanged on later ticks. */
static void expect_incident(int chapter, const char *reason, int node) {
  struct RailState state;
  rail_start(&state, chapter);
  int events = 0;
  while (state.status == RAIL_RUNNING && state.ticks < 300) events = rail_step(&state);
  assert(events & RAIL_EVENT_FAULT);
  assert(state.status == RAIL_FAULT);
  assert(!strcmp(state.incident.reason, reason));
  assert(state.incident.node == node && state.incident.tick == state.ticks);
  int failed_tick = state.ticks;
  assert(!rail_step(&state));
  assert(state.ticks == failed_tick);
  assert(!rail_switch(&state, 0));
  rail_start(&state, chapter);
  assert(state.status == RAIL_RUNNING && state.ticks == 0 && !state.incident.reason);
  for (int i = 0; i < RAIL_MAX_TRAINS; ++i) assert(!state.trains[i].active);
}

/* Changing a signal holds the same engine at the same spot until green. */
static void wait_at_red(void) {
  struct RailState state;
  rail_start(&state, 1);
  assert(rail_signal(&state, 1));
  for (int i = 0; i < 40; ++i) rail_step(&state);
  const struct RailTrain *train = &state.trains[1];
  assert(train->active && train->waiting && train->to == 4);
  assert(train->progress == train->duration);
  for (int i = 0; i < 27; ++i) rail_step(&state);
  assert(train->waiting && train->to == 4 && train->progress == train->duration);
  assert(rail_signal(&state, 1));
  rail_step(&state);
  assert(!train->waiting && train->from == 4 && train->to == 2 && train->progress == 1);
}

/* Exercise a wrong depot, a simultaneous arrival, and a head-on block conflict. */
int main(void) {
  assert(!rail_shift(-1));
  assert(!rail_shift(RAIL_SHIFTS));
  play_campaign();
  expect_incident(0, "MAIL AT THE WRONG DEPOT", 3);
  expect_incident(1, "TWO TRAINS AT ONE JUNCTION", 2);
  expect_incident(2, "TWO TRAINS ON ONE BLOCK", 3);
  wait_at_red();
  puts("NIGHT POST: all six timetables and incident cases passed");
  return 0;
}
