#ifndef NIGHTPOST_DISPATCH_H
#define NIGHTPOST_DISPATCH_H

#include "rail.h"

#define RECALL_TICKS 50
#define TAPE_CAPACITY 121
#define FORECAST_TICKS 60
#define TRAFFIC_PREVIEW_TICKS (20 * RAIL_HZ)
#define ROUTE_NODES 20
#define ROUTE_CHOICES 4

/* A twelve-second circular tape of consecutive, incident-free snapshots.
 * The single dispatcher owns it, and all snapshots borrow the active shift. */
struct DispatchTape {
  struct RailState states[TAPE_CAPACITY];
  int newest;
  int count;
};

/* One waybill's itinerary under the current points and signal aspects. */
struct WaybillTrace {
  int count;
  int nodes[ROUTE_NODES];
  int arrival;
  int terminal;
  int stop_signal;
  int stop_tick;
};

/* The hypothetical release leaves the other signal aspects and orders in place.
 * Arrival is the best case with all greens. The horizon bounds the clash check. */
struct SignalRelease {
  int signal;
  int arrival;
  int horizon;
  struct RailIncident incident;
};

/* The first incident on the whole railway may involve other waybills. */
struct Forecast {
  struct WaybillTrace trace;
  struct RailIncident incident;
};

/* A legal path from the present position, timed with all signals green. */
struct RouteCard {
  int count;
  int nodes[ROUTE_NODES];
  int arrival;
  unsigned order;
};

/* Alternatives are in map order. Current is -1 when the points miss the yard. */
struct RouteCards {
  int count;
  int current;
  struct RouteCard cards[ROUTE_CHOICES];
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

/* Return the latest retained tick with a legal route for this waybill, or -1. */
int tape_route_tick(const struct DispatchTape *tape, int job);

/* Look up a live service by waybill index, independent of the reusable slots. */
const struct RailTrain *train_for_job(const struct RailState *state, int job);

/* Select the next unfinished waybill, including one still at its platform. */
int next_waybill(const struct RailState *state, int after);

/* Return the keyboard letter printed by a signal's lever. */
int relay_key(int signal);

/* Read the first red signal or estimate arrival, without simulating traffic. */
void trace_waybill(struct WaybillTrace *trace, const struct RailState *state, int job);

/* Estimate arrival at the correct yard with all signals open, or return -1. */
int green_arrival(const struct RailState *state, int job);

/* Find the first incident within a number of ticks on a copy of the railway. */
void forecast_incident(struct RailIncident *incident, struct RailState *state, int ticks);

/* Forecast on a private copy of the dispatcher, leaving its controls intact. */
void forecast_make(struct Forecast *forecast, struct RailState *state, int job);

/* Inspect what opening the first red now would do without touching the levers. */
void forecast_release(struct SignalRelease *release, struct RailState *state,
                      const struct WaybillTrace *trace, int job);

/* Enumerate the legal remaining paths for a live or pending waybill. */
void route_cards_make(struct RouteCards *cards, const struct RailState *state, int job);

#endif
