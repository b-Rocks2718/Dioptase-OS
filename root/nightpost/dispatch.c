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

/* Trace this engine's route as if present points stay set. The full forecast
 * below checks whether other engines invalidate that itinerary. */
static void trace_waybill(struct Forecast *forecast, const struct RailState *state,
                          int job_index) {
  const struct RailShift *shift = state->shift;
  if (job_index < 0 || job_index >= shift->job_count ||
      (state->delivered_jobs & (1u << job_index))) return;
  const struct RailJob *job = shift->jobs + job_index;
  const struct RailTrain *train = train_for_job(state, job_index);
  int from = job->start;
  int edge = rail_exit_edge(state, -1, from);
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
  forecast->nodes[forecast->count++] = from;
  unsigned seen = 1u << from;
  while (edge >= 0 && forecast->count < FORECAST_NODES) {
    const struct RailEdge *block = shift->edges + edge;
    int to = block->a == from ? block->b : block->a;
    if (seen & (1u << to)) return;
    forecast->nodes[forecast->count++] = to;
    seen |= 1u << to;
    arrival += duration;
    int signal = shift->nodes[to].signal;
    if (signal >= 0 && !state->signals[signal]) {
      forecast->stop_signal = signal;
      return;
    }
    edge = rail_exit_edge(state, from, to);
    if (edge < 0) {
      forecast->terminal = shift->nodes[to].terminal;
      forecast->arrival = arrival;
    } else {
      duration = rail_block_ticks(shift->edges + edge, job->express);
    }
    from = to;
  }
}

/* Reuse the rail engine to forecast simultaneous arrivals and block conflicts. */
void forecast_make(struct Forecast *forecast, struct RailState *state, int job) {
  forecast->count = 0;
  forecast->arrival = -1;
  forecast->terminal = -1;
  forecast->stop_signal = -1;
  forecast->incident_tick = -1;
  forecast->incident_node = -1;
  forecast->incident = 0;
  if (!state->shift || state->status != RAIL_RUNNING) return;
  trace_waybill(forecast, state, job);
  struct RailState copy = *state;
  for (int i = 0; i < FORECAST_TICKS && copy.status == RAIL_RUNNING; ++i) rail_step(&copy);
  if (copy.status == RAIL_FAULT) {
    forecast->incident_tick = copy.ticks;
    forecast->incident_node = copy.fault_node;
    forecast->incident = copy.fault;
  }
}
