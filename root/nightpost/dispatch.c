#include "dispatch.h"

/* A new recording begins before the first dispatcher's action. */
void tape_start(struct DispatchTape *tape, struct RailState *state) {
  tape->newest = 0;
  tape->count = 1;
  tape->states[0] = *state;
}

/* Store only completed, safe ticks so recovery always lands before an incident. */
void tape_capture(struct DispatchTape *tape, struct RailState *state) {
  if (state->status != RAIL_RUNNING) return;
  const struct RailState *recent = tape->states + tape->newest;
  if (recent->shift != state->shift || state->ticks != recent->ticks + 1) {
    tape_start(tape, state);
    return;
  }
  if (++tape->newest == TAPE_CAPACITY) tape->newest = 0;
  if (tape->count < TAPE_CAPACITY) ++tape->count;
  tape->states[tape->newest] = *state;
}

/* A full ring's oldest snapshot is one slot after its newest. */
int tape_floor(const struct DispatchTape *tape) {
  int oldest = tape->newest + 1 - tape->count;
  if (oldest < 0) oldest += TAPE_CAPACITY;
  return tape->states[oldest].ticks;
}

/* Restore from the contiguous snapshot window and trim abandoned snapshots. */
int tape_rewind(struct DispatchTape *tape, struct RailState *state, int tick) {
  if (state->status == RAIL_CLEAR || state->ticks <= tick || state->ticks == 0) return 0;
  int first = tape_floor(tape);
  if (tick < first) tick = first;
  int discarded = tape->states[tape->newest].ticks - tick;
  if (discarded < 0 || discarded >= tape->count) return 0;
  tape->newest -= discarded;
  if (tape->newest < 0) tape->newest += TAPE_CAPACITY;
  tape->count -= discarded;
  *state = tape->states[tape->newest];
  return 1;
}

/* A waybill keeps its identity even after another service reuses its slot. */
const struct RailTrain *train_for_job(const struct RailState *state, int job) {
  for (int slot = 0; slot < RAIL_MAX_TRAINS; ++slot) {
    const struct RailTrain *train = state->trains + slot;
    if (train->active && train->job == job) return train;
  }
  return 0;
}

/* Pending and held trains are both available from the desk's selector. */
int next_waybill(const struct RailState *state, int after) {
  int count = state->shift->job_count;
  int job = after;
  for (int i = 0; i < count; ++i) {
    if (++job >= count) job = 0;
    if (!(state->delivered_jobs & (1u << job))) return job;
  }
  return -1;
}

/* Keep screen labels and input routing on the same letter assignment. */
int relay_key(int signal) {
  static const char keys[9] = "asdfgjkl";
  return keys[signal];
}

/* Walk one itinerary without moving any of the other trains. */
static void trace_route(struct WaybillTrace *trace, const struct RailState *state,
                        int job_index, int all_green) {
  trace->count = 0;
  trace->arrival = -1;
  trace->terminal = -1;
  trace->stop_signal = -1;
  trace->stop_tick = -1;
  const struct RailShift *shift = state->shift;
  if (!shift || job_index < 0 || job_index >= shift->job_count ||
      (state->delivered_jobs & (1u << job_index))) return;
  const struct RailJob *job = shift->jobs + job_index;
  const struct RailTrain *train = train_for_job(state, job_index);
  int from = job->start;
  int edge = rail_job_exit(state, job_index, -1, from);
  int duration = 0;
  int arrival = job->tick;
  if (train) {
    from = train->from;
    edge = train->edge;
    duration = train->duration - train->progress;
    arrival = state->ticks;
  } else if (edge >= 0) {
    duration = rail_block_ticks(shift->edges + edge, job->express);
  }
  trace->nodes[trace->count++] = from;
  unsigned seen = 1u << from;
  while (edge >= 0 && trace->count < ROUTE_NODES) {
    const struct RailEdge *block = shift->edges + edge;
    int to = rail_neighbor(block, from);
    if (seen & (1u << to)) return;
    trace->nodes[trace->count++] = to;
    seen |= 1u << to;
    arrival += duration;
    int signal = shift->nodes[to].signal;
    if (!all_green && signal >= 0 && !state->signals[signal]) {
      trace->stop_signal = signal;
      trace->stop_tick = arrival;
      return;
    }
    edge = rail_job_exit(state, job_index, from, to);
    if (edge < 0) {
      trace->terminal = shift->nodes[to].terminal;
      trace->arrival = arrival;
    } else {
      duration = rail_block_ticks(shift->edges + edge, job->express);
    }
    from = to;
  }
}

/* The map trace ends at the first signal preventing further movement. */
void trace_waybill(struct WaybillTrace *trace, const struct RailState *state, int job_index) {
  trace_route(trace, state, job_index, 0);
}

/* Travel time with open signals gives a lower bound on arrival. */
int green_arrival(const struct RailState *state, int job) {
  struct WaybillTrace trace;
  trace_route(&trace, state, job, 1);
  if (trace.arrival < 0 || trace.terminal != state->shift->jobs[job].color) return -1;
  return trace.arrival;
}

/* Simulate reservations on a copy so an inspection cannot move a train. */
void forecast_incident(struct RailIncident *incident, struct RailState *state, int ticks) {
  struct RailIncident empty = {0, -1, -1, -1, -1, -1, RAIL_INCIDENT_NONE};
  *incident = empty;
  if (!state->shift || state->status != RAIL_RUNNING) return;
  struct RailState copy = *state;
  for (int i = 0; i < ticks && copy.status == RAIL_RUNNING; ++i) rail_step(&copy);
  if (copy.status == RAIL_FAULT) *incident = copy.incident;
}

/* Keep the selected itinerary and the whole-railway warning independent. */
void forecast_make(struct Forecast *forecast, struct RailState *state, int job) {
  trace_waybill(&forecast->trace, state, job);
  forecast_incident(&forecast->incident, state, FORECAST_TICKS);
}

/* Probe the release through the arrival or twenty seconds, whichever comes first.
 * A train outside that window has yet to reach the lever being tested. */
void forecast_release(struct SignalRelease *release, struct RailState *state,
                      const struct WaybillTrace *trace, int job) {
  release->signal = trace->stop_signal;
  release->arrival = -1;
  release->horizon = 0;
  struct RailIncident empty = {0, -1, -1, -1, -1, -1, RAIL_INCIDENT_NONE};
  release->incident = empty;
  if (trace->stop_signal < 0 || state->status != RAIL_RUNNING) return;
  release->arrival = green_arrival(state, job);
  int until = state->ticks + TRAFFIC_PREVIEW_TICKS;
  if (release->arrival >= 0 && release->arrival < until) until = release->arrival;
  if (trace->stop_tick >= until) return;
  release->horizon = until - state->ticks;
  struct RailState copy = *state;
  copy.signals[trace->stop_signal] = 1;
  forecast_incident(&release->incident, &copy, release->horizon);
}

/* Search storage is shared by branches. Each accepted card copies the walk. */
struct CardSearch {
  const struct RailShift *shift;
  const struct RailJob *job;
  struct RouteCards *choices;
  struct RouteCard walk;
};

/* A train cannot reverse in a block or pass from one trailing branch to another. */
static void find_cards(struct CardSearch *search, int from, int here, unsigned seen,
                       int depth, int arrival, unsigned order) {
  if (depth >= ROUTE_NODES || search->choices->count == ROUTE_CHOICES) return;
  const struct RailShift *shift = search->shift;
  search->walk.nodes[depth] = here;
  int terminal = shift->nodes[here].terminal;
  if (from >= 0 && terminal >= 0) {
    if (terminal == search->job->color) {
      search->walk.count = depth + 1;
      search->walk.arrival = arrival;
      search->walk.order = order;
      search->choices->cards[search->choices->count++] = search->walk;
    }
    return;
  }
  seen |= 1u << here;
  for (int i = 0; i < shift->edge_count; ++i) {
    const struct RailEdge *edge = shift->edges + i;
    int next = rail_neighbor(edge, here);
    if (next < 0 || (seen & (1u << next))) continue;
    int turn = rail_turn(shift, from, here, next);
    if (turn == RAIL_BLOCKED) continue;
    unsigned onward = order;
    if (turn != RAIL_THROUGH) {
      onward |= (unsigned)turn << (shift->nodes[here].junction * RAIL_POINT_BITS);
    }
    find_cards(search, here, next, seen, depth + 1,
               arrival + rail_block_ticks(edge, search->job->express), onward);
  }
}

/* Select the card that agrees with the points a train would find as set. */
static int matches_order(unsigned order, const struct RailState *state, int job) {
  for (int i = 0; i < state->shift->junction_count; ++i) {
    int branch = order & ((1u << RAIL_POINT_BITS) - 1u);
    if (branch && branch != rail_points(state, job, i)) return 0;
    order >>= RAIL_POINT_BITS;
  }
  return 1;
}

/* Include the occupied block in the diagram but count only its remaining time. */
void route_cards_make(struct RouteCards *cards, const struct RailState *state, int job) {
  cards->count = 0;
  cards->current = -1;
  const struct RailShift *shift = state->shift;
  if (!shift || state->status != RAIL_RUNNING || job < 0 || job >= shift->job_count ||
      (state->delivered_jobs & (1u << job))) return;
  struct CardSearch search = {0};
  search.shift = shift;
  search.job = shift->jobs + job;
  search.choices = cards;
  const struct RailTrain *train = train_for_job(state, job);
  if (train) {
    search.walk.nodes[0] = train->from;
    find_cards(&search, train->from, train->to, 1u << train->from, 1,
               state->ticks + train->duration - train->progress, 0);
  } else {
    find_cards(&search, -1, search.job->start, 0, 0, search.job->tick, 0);
  }
  for (int i = 0; i < cards->count; ++i) {
    if (matches_order(cards->cards[i].order, state, job)) {
      cards->current = i;
      break;
    }
  }
}

/* The most recent viable snapshot is immediately before the missed facing point. */
int tape_route_tick(const struct DispatchTape *tape, int job) {
  int index = tape->newest;
  struct RouteCards cards;
  for (int i = 0; i < tape->count; ++i) {
    const struct RailState *past = tape->states + index;
    route_cards_make(&cards, past, job);
    if (cards.count) return past->ticks;
    if (--index < 0) index = TAPE_CAPACITY - 1;
  }
  return -1;
}
