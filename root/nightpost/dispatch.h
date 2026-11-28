#ifndef NIGHTPOST_DISPATCH_H
#define NIGHTPOST_DISPATCH_H

#include "rail.h"

#define RECALL_TICKS 50
#define TAPE_CAPACITY 121
#define FORECAST_TICKS 60
#define FORECAST_NODES 20

/* A twelve-second circular tape of consecutive, incident-free snapshots.
 * The single dispatcher owns it, and all snapshots borrow the active shift. */
struct DispatchTape {
  struct RailState states[TAPE_CAPACITY];
  int newest;
  int count;
};

/* A route traced with the points as set, plus the first incident the full
 * simulation sees if the dispatcher makes no changes in the next six seconds. */
struct Forecast {
  int count;
  int nodes[FORECAST_NODES];
  int arrival;
  int terminal;
  int stop_signal;
  int incident_tick;
  int incident_node;
  const char *incident;
};

/* Start a tape for one immutable shift, forgetting any previous railway. */
void tape_start(struct DispatchTape *tape, struct RailState *state);

/* Record one fresh tick, retaining the latest twelve seconds of safe states. */
void tape_capture(struct DispatchTape *tape, struct RailState *state);

/* Return the earliest tick available on the current tape. */
int tape_floor(const struct DispatchTape *tape);

/* Restore a previous tick and discard the superseded future. A completed
 * shift has already been stamped and cannot be reopened by the tape. */
int tape_rewind(struct DispatchTape *tape, struct RailState *state, int tick);

/* Look up a live service by waybill index, independent of the reusable slots. */
const struct RailTrain *train_for_job(const struct RailState *state, int job);

/* Select the next unfinished waybill, including one still at its platform. */
int next_waybill(const struct RailState *state, int after);

/* Return the keyboard letter printed by a signal's lever. */
int relay_key(int signal);

/* Forecast on a private copy of the dispatcher, leaving its controls intact. */
void forecast_make(struct Forecast *forecast, struct RailState *state, int job);

#endif
