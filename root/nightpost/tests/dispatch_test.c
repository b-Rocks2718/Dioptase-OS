/* Compare the dispatcher's route, release, and recovery tools with live
 * trains, including the first lesson, tape wrap, scoring, and damaged saves. */
#include <assert.h>
#include <stdio.h>

#include "../dispatch.h"
#include "../records.h"
#include "../tutorial.h"

static struct DispatchTape tape;

/* A recall restores a held train and its switch and signal settings together. */
static void rewind_tape(void) {
  struct RailShift solo = *rail_shift(1);
  solo.job_count = 1;
  struct RailState state;
  rail_begin(&state, &solo);
  tape_start(&tape, &state);
  assert(rail_signal(&state, 0));
  for (int tick = 0; tick < 170; ++tick) {
    assert(!(rail_step(&state) & RAIL_EVENT_FAULT));
    tape_capture(&tape, &state);
  }
  assert(state.trains[0].waiting && tape_floor(&tape) == 50);
  assert(tape_rewind(&tape, &state, 122));
  assert(state.ticks == 122 && state.trains[0].waiting && !state.signals[0]);
  assert(!tape_rewind(&tape, &state, 158) && "a recall discards the former future");
  assert(rail_signal(&state, 0));
  while (state.status == RAIL_RUNNING) {
    rail_step(&state);
    tape_capture(&tape, &state);
  }
  assert(state.status == RAIL_CLEAR && state.delivered == 1 && state.late_jobs == 1);
  assert(state.arrival_ticks[0] == 122 + 30 + 25 + 40);
  assert(!tape_rewind(&tape, &state, 50) && "a stamped waybill cannot score twice");
}

/* Project a wrong depot and later fault without moving a live locomotive. */
static void test_forecast(void) {
  struct RailState state;
  struct Forecast forecast;
  rail_start(&state, 0);
  forecast_make(&forecast, &state, 0);
  assert(forecast.trace.terminal == SCARLET && forecast.trace.arrival == 8 + 40 + 27 + 32);
  assert(forecast.incident.tick < 0 && state.ticks == 0);
  assert(rail_switch(&state, 0));
  for (int tick = 0; tick < 60; ++tick) rail_step(&state);
  int progress = state.trains[0].progress;
  forecast_make(&forecast, &state, 0);
  assert(forecast.trace.terminal == TEAL);
  assert(forecast.incident.tick == 8 + 40 + 27 + 32);
  assert(forecast.incident.first == 0 && forecast.incident.second == -1);
  assert(state.ticks == 60 && state.trains[0].progress == progress && state.status == RAIL_RUNNING);

  rail_start(&state, 1);
  assert(rail_signal(&state, 1));
  forecast_make(&forecast, &state, 1);
  assert(forecast.trace.stop_signal == 1 && forecast.trace.arrival < 0);
}

/* Opening red too early clashes at the merge, then the same move becomes viable. */
static void test_release_window(void) {
  struct RailState state;
  rail_start(&state, 1);
  assert(rail_signal(&state, 1));
  struct RouteCards cards;
  route_cards_make(&cards, &state, 1);
  assert(cards.count == 1);
  state.orders[1] = cards.cards[0].order;
  while (state.ticks < 32) assert(!(rail_step(&state) & RAIL_EVENT_FAULT));

  struct WaybillTrace trace;
  trace_waybill(&trace, &state, 1);
  assert(trace.stop_signal == 1 && trace.stop_tick == 8 + 24);
  struct SignalRelease release;
  forecast_release(&release, &state, &trace, 1);
  assert(release.signal == 1 && release.arrival == 32 + 30 + 25 + 40);
  assert(release.horizon == 30 + 25 + 40);
  assert(release.incident.kind == RAIL_INCIDENT_JUNCTION && release.incident.tick == 32 + 30);
  assert(release.incident.first == 0 && release.incident.second == 1);
  assert(state.ticks == 32 && !state.signals[1] && train_for_job(&state, 1)->waiting);

  while (state.ticks < 57) assert(!(rail_step(&state) & RAIL_EVENT_FAULT));
  trace_waybill(&trace, &state, 1);
  forecast_release(&release, &state, &trace, 1);
  assert(release.arrival == 57 + 30 + 25 + 40 && !release.incident.reason);
  assert(release.arrival - state.ticks == release.horizon);
  assert(rail_signal(&state, 1));
  while (state.ticks < release.arrival) assert(!(rail_step(&state) & RAIL_EVENT_FAULT));
  assert(state.arrival_ticks[1] == release.arrival && state.on_time == 2);

  struct RailShift later = *rail_shift(1);
  struct RailJob job = {210, 0, SCARLET, 400, 0};
  later.jobs = &job;
  later.job_count = 1;
  rail_begin(&state, &later);
  assert(rail_signal(&state, 0));
  trace_waybill(&trace, &state, 0);
  forecast_release(&release, &state, &trace, 0);
  assert(trace.stop_tick == 210 + 24 && release.horizon == 0 && !release.incident.reason);
  assert(release.arrival == 210 + 24 + 30 + 25 + 40);
}

/* The lesson must show an early clash and offer a safe opening before mail is late. */
static void test_first_dispatch(void) {
  struct RailShift practice;
  struct RailState rail;
  tutorial_begin(&rail, &practice);
  assert(practice.job_count == 2 && rail.ticks == 8 + 24);
  const struct RailTrain *jade = train_for_job(&rail, TUTORIAL_JADE_JOB);
  assert(jade && jade->waiting && !rail.signals[TUTORIAL_JADE_SIGNAL]);
  assert(rail_switch(&rail, TUTORIAL_EXIT_SWITCH));

  struct WaybillTrace trace;
  struct SignalRelease release;
  trace_waybill(&trace, &rail, TUTORIAL_JADE_JOB);
  forecast_release(&release, &rail, &trace, TUTORIAL_JADE_JOB);
  assert(!tutorial_release_clear(&release) && release.incident.kind == RAIL_INCIDENT_JUNCTION);
  int due = practice.jobs[TUTORIAL_JADE_JOB].due;
  while (!tutorial_release_clear(&release) && rail.ticks < due) {
    assert(!(rail_step(&rail) & RAIL_EVENT_FAULT));
    trace_waybill(&trace, &rail, TUTORIAL_JADE_JOB);
    forecast_release(&release, &rail, &trace, TUTORIAL_JADE_JOB);
  }
  assert(tutorial_release_clear(&release) && release.arrival < due);
  assert(rail_signal(&rail, TUTORIAL_JADE_SIGNAL));
  while (rail.status == RAIL_RUNNING && rail.ticks < due) rail_step(&rail);
  assert(rail.status == RAIL_CLEAR && rail.on_time == 2);
  assert(rail.arrival_ticks[TUTORIAL_JADE_JOB] == release.arrival);
}

/* File opposite routes for the first Heron wave while the levers disagree. */
static void test_route_cards(void) {
  struct RailShift pair = *rail_shift(2);
  pair.job_count = 2;
  struct RailState state;
  rail_begin(&state, &pair);
  tape_start(&tape, &state);
  struct RailIncident warning;
  forecast_incident(&warning, &state, 200);
  assert(warning.tick == 75 && warning.edge == 3 && warning.first == 0 && warning.second == 1);
  assert(state.ticks == 0 && !state.incident.reason);

  struct RouteCards left;
  struct RouteCards right;
  route_cards_make(&left, &state, 0);
  route_cards_make(&right, &state, 1);
  assert(left.count == 2 && left.current == 0 && right.count == 2 && right.current == 0);
  assert(left.cards[0].arrival == 9 + 17 + 19 + 29 + 28 + 29 + 18);
  assert(right.cards[1].arrival == 9 + 18 + 28 + 28 + 28 + 19 + 17);
  state.orders[0] = left.cards[0].order;
  state.orders[1] = right.cards[1].order;
  assert(rail_switch(&state, 0));
  assert(rail_signal(&state, 0));
  for (int tick = 0; tick < 34; ++tick) {
    assert(!(rail_step(&state) & RAIL_EVENT_FAULT));
    tape_capture(&tape, &state);
  }
  struct WaybillTrace trace;
  trace_waybill(&trace, &state, 0);
  assert(trace.stop_signal == 0 && train_for_job(&state, 0)->waiting);
  route_cards_make(&left, &state, 0);
  assert(left.count == 2 && left.current == 0 && left.cards[0].arrival == 34 + 19 + 29 + 28 + 29 + 18);
  route_cards_make(&right, &state, 1);
  assert(right.count == 1 && right.current == 0 && right.cards[0].arrival == 147);

  state.orders[0] = 0;
  route_cards_make(&left, &state, 0);
  assert(left.current == 1);
  assert(tape_rewind(&tape, &state, 30));
  assert(state.orders[0] && state.orders[1] && !state.signals[0]);
  assert(rail_signal(&state, 0));
  forecast_incident(&warning, &state, 200);
  assert(warning.tick < 0 && state.ticks == 30);
  while (state.status == RAIL_RUNNING && state.ticks < 200) rail_step(&state);
  assert(state.status == RAIL_CLEAR && state.on_time == 2);
  assert(state.junctions[0] == 1 && state.junctions[1] == 0 && state.ticks == 153);
}

/* A route card cannot reverse a train after it has left the last useful point. */
static void test_missed_turn(void) {
  struct RailState state;
  rail_start(&state, 0);
  assert(rail_switch(&state, 0));
  for (int tick = 0; tick < 49; ++tick) rail_step(&state);
  struct RouteCards cards;
  route_cards_make(&cards, &state, 0);
  assert(!cards.count && cards.current == -1);
}

/* The wrong yard is more than five seconds past the last useful turnout. */
static void test_recall_to_point(void) {
  struct RailState state;
  rail_start(&state, 0);
  tape_start(&tape, &state);
  while (state.status == RAIL_RUNNING && state.ticks < 200) {
    rail_step(&state);
    tape_capture(&tape, &state);
  }
  assert(state.incident.kind == RAIL_INCIDENT_DEPOT && state.incident.first == 1);
  assert(state.arrival_ticks[0] == 8 + 40 + 27 + 32);
  int safe = tape_route_tick(&tape, state.incident.first);
  assert(safe == 62 + 40 && safe < state.ticks - RECALL_TICKS);
  assert(tape_rewind(&tape, &state, safe));
  assert(!(state.delivered_jobs & 1) && state.arrival_ticks[0] == 0);
  assert(rail_switch(&state, 0));
  while (state.ticks < 62 + 40 + 27 + 32) assert(!(rail_step(&state) & RAIL_EVENT_FAULT));
  assert(state.delivered == 2 && state.arrival_ticks[1] == 62 + 40 + 27 + 32);
}

/* Express time rounds up block by block, and a train may deliver one tick late. */
static void test_deadline(void) {
  struct RailShift solo = *rail_shift(0);
  struct RailJob job = {8, 0, SCARLET, 82, 1};
  solo.jobs = &job;
  solo.job_count = 1;
  struct RailState state;
  rail_begin(&state, &solo);
  while (state.status == RAIL_RUNNING) rail_step(&state);
  assert(state.ticks == 8 + 30 + 21 + 24);
  assert(state.delivered_jobs == 1 && state.late_jobs == 1 && state.on_time == 0);
  job.due = 83;
  rail_begin(&state, &solo);
  while (state.status == RAIL_RUNNING) rail_step(&state);
  assert(!state.late_jobs && state.on_time == 1 && state.status == RAIL_CLEAR);
}

/* Recover the saved code and compare records without letting a corrupt entry rank. */
static void test_ledger(void) {
  struct Ledger ledger = {0};
  struct Receipt receipt = {4317, 24, 2};
  unsigned char bytes[RECEIPT_BYTES];
  receipt_write(bytes, &receipt);
  struct Receipt restored;
  assert(receipt_read(&restored, bytes));
  assert(restored.code == 4317 && restored.on_time == 24 && restored.recoveries == 2);
  assert(receipt_score(&restored) == 24 * 100 + 10 * 25 - 2 * 25);
  assert(ledger_add(&ledger, &restored));
  restored.recoveries = 3;
  assert(!ledger_add(&ledger, &restored) && ledger.count == 1);
  restored.recoveries = 0;
  assert(ledger_add(&ledger, &restored) && ledger.count == 1);
  for (int i = 0; i < 10; ++i) {
    struct Receipt higher = {5000 + i, 25 + i, 0};
    assert(ledger_add(&ledger, &higher));
  }
  assert(ledger.count == 5 && ledger.best[0].code == 5009 && ledger.best[4].code == 5005);
  assert(!ledger_add(&ledger, &receipt));
  bytes[4] ^= 1;
  assert(!receipt_read(&restored, bytes) && "a bad checksum must leave the receipt unpublished");
}

/* Run the pure planning and persistence fixtures on the host. */
int main(void) {
  rewind_tape();
  test_forecast();
  test_release_window();
  test_first_dispatch();
  test_route_cards();
  test_missed_turn();
  test_recall_to_point();
  test_deadline();
  test_ledger();
  puts("NIGHT POST: route cards, release windows, tutorial, recall, deadlines, and receipts passed");
  return 0;
}
