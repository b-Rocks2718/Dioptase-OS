#include "tutorial.h"

#define TUTORIAL_ROSE_JOB 0

/* Stage the first wave so the player has a live decision from the first screen. */
void tutorial_begin(struct RailState *rail, struct RailShift *practice) {
  const struct RailShift *bridge = rail_shift(TUTORIAL_DISTRICT);
  /* Bcc rejects copying the const source directly. Borrow its map and first wave. */
  struct RailShift wave = {"FIRST DISPATCH", bridge->brief, bridge->node_count,
    bridge->edge_count, bridge->junction_count, bridge->signal_count,
    TUTORIAL_JADE_JOB + 1, bridge->nodes, bridge->edges, bridge->jobs, bridge->switches};
  *practice = wave;
  rail_begin(rail, practice);

  /* Rose's filed route frees the player to set the exit for Jade. */
  struct RouteCards rose;
  route_cards_make(&rose, rail, TUTORIAL_ROSE_JOB);
  if (rose.count) rail->orders[TUTORIAL_ROSE_JOB] = rose.cards[0].order;
  rail_signal(rail, TUTORIAL_JADE_SIGNAL);
  struct WaybillTrace jade;
  trace_waybill(&jade, rail, TUTORIAL_JADE_JOB);
  while (rail->ticks < jade.stop_tick && rail->status == RAIL_RUNNING) {
    rail_step(rail);
  }
}

/* The player may open Jade's signal once its preview has room to proceed. */
int tutorial_release_clear(const struct SignalRelease *release) {
  return release->signal == TUTORIAL_JADE_SIGNAL && release->arrival >= 0 &&
      release->horizon > 0 && !release->incident.reason;
}
