/* Rehearse the generated timetables with the rail engine, including signals
 * and express service. Verify that players can file the reserved routes. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../dispatch.h"
#include "../run.h"

/* The booking used by rehearsal must be available from the dispatch desk. */
static void check_cards(struct RailState *state, int job, const struct RunPath *path) {
  struct RouteCards cards;
  route_cards_make(&cards, state, job);
  int found = 0;
  for (int i = 0; i < cards.count; ++i) {
    const struct RouteCard *card = cards.cards + i;
    if (card->count != path->count) continue;
    if (memcmp(card->nodes, path->nodes, sizeof(*card->nodes) * card->count)) continue;
    assert(card->arrival + path->hold == path->arrival[path->count - 1]);
    state->orders[job] = card->order;
    struct WaybillTrace trace;
    trace_waybill(&trace, state, job);
    assert(trace.arrival == card->arrival && trace.terminal == state->shift->jobs[job].color);
    state->orders[job] = 0;
    found = 1;
  }
  assert(found && "the booked route must be a legal card for this waybill");
}

/* A district is complete only when every reserved waybill arrives by its due tick. */
static void rehearse(int code, int leg, int *saw_hold, int *saw_express) {
  struct RunRound round;
  struct RailState state;
  assert(run_generate(&round, code, leg, 0) && "every valid run code must generate a leg");
  assert(round.shift.job_count == run_leg_mail(leg));
  assert(round.shift.node_count < RUN_MAX_NODES && round.shift.edge_count < RUN_MAX_EDGES);
  assert(round.shift.junction_count <= RAIL_MAX_JUNCTIONS);
  assert(round.shift.signal_count <= RAIL_MAX_SIGNALS);
  rail_begin(&state, &round.shift);
  int end = 0;
  for (int i = 0; i < round.shift.job_count; ++i) {
    const struct RailJob *job = round.jobs + i;
    const struct RunPath *path = round.paths + i;
    assert(job->tick > 0 && (!i || round.jobs[i - 1].tick <= job->tick));
    assert(path->count > 2 && path->count <= RUN_PATH_NODES);
    assert(path->arrival[0] == job->tick && path->nodes[0] == job->start);
    assert(round.nodes[path->nodes[path->count - 1]].terminal == job->color);
    assert(job->due > path->arrival[path->count - 1]);
    check_cards(&state, i, path);
    if (job->due > end) end = job->due;
    *saw_express |= job->express;
  }
  while (state.status == RAIL_RUNNING && state.ticks <= end) {
    run_reference(&round, &state);
    rail_step(&state);
    for (int i = 0; i < RAIL_MAX_TRAINS; ++i) *saw_hold |= state.trains[i].waiting;
  }
  if (state.status != RAIL_CLEAR || state.on_time != round.shift.job_count) {
    fprintf(stderr, "Code %04d, leg %d stopped at tick %d, node %d. %s (%d of %d on time)\n",
            code, leg + 1, state.ticks, state.incident.node,
            state.incident.reason ? state.incident.reason : "Expected all mail delivered by the deadline",
            state.on_time, round.shift.job_count);
  }
  assert(state.status == RAIL_CLEAR && "the reservations must clear in the actual dispatch engine");
  assert(state.on_time == round.shift.job_count && !state.late_jobs);
  assert(state.delivered_jobs == (1u << round.shift.job_count) - 1u);
}

/* Reloading a code preserves the printed track diagram and waybill timings. */
static void repeat_code(void) {
  struct RunRound first;
  struct RunRound second;
  assert(!run_generate(&first, -1, 0, 0));
  assert(!run_generate(&first, RUN_CODE_COUNT, 0, 0));
  assert(!run_generate(&first, 0, RUN_LEGS, 0));
  assert(run_generate(&first, 7143, 3, 0));
  assert(run_generate(&second, 7143, 3, 0));
  assert(first.terrain == second.terrain);
  assert(first.shift.node_count == second.shift.node_count);
  assert(!memcmp(first.nodes, second.nodes, sizeof(first.nodes[0]) * first.shift.node_count));
  assert(!memcmp(first.jobs, second.jobs, sizeof(first.jobs[0]) * first.shift.job_count));
  assert(run_generate(&second, 7144, 3, 0) && first.terrain != second.terrain);
}

/* Verify the planner across the code space and exercise replay stability. */
int main(int argc, char **argv) {
  int stride = argc == 2 && !strcmp(argv[1], "--all") ? 1 : 97;
  int saw_hold = 0;
  int saw_express = 0;
  int played = 0;
  repeat_code();
  for (int code = 0; code < RUN_CODE_COUNT; code += stride) {
    for (int leg = 0; leg < RUN_LEGS; ++leg) {
      rehearse(code, leg, &saw_hold, &saw_express);
      ++played;
    }
  }
  assert(saw_hold && saw_express);
  printf("NIGHT POST: %d generated legs cleared by their reservations\n", played);
  return 0;
}
