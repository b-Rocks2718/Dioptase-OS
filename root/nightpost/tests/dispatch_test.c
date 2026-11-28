/* Exercise dispatcher tools that must use the same ticks, fields, and routes
 * as actual rail motion. Cover tape wrap, forecast isolation, and damaged saves. */
#include <assert.h>
#include <stdio.h>

#include "../dispatch.h"
#include "../records.h"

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
  assert(state.status == RAIL_CLEAR && state.on_time == 1);
  assert(!tape_rewind(&tape, &state, 50) && "a stamped waybill cannot score twice");
}

/* Project a wrong depot and later fault without moving a live locomotive. */
static void test_forecast(void) {
  struct RailState state;
  struct Forecast forecast;
  rail_start(&state, 0);
  forecast_make(&forecast, &state, 0);
  assert(forecast.terminal == SCARLET && forecast.arrival == 8 + 40 + 27 + 32);
  assert(forecast.incident_tick < 0 && state.ticks == 0);
  assert(rail_switch(&state, 0));
  for (int tick = 0; tick < 60; ++tick) rail_step(&state);
  int progress = state.trains[0].progress;
  forecast_make(&forecast, &state, 0);
  assert(forecast.terminal == TEAL);
  assert(forecast.incident_tick == 8 + 40 + 27 + 32);
  assert(state.ticks == 60 && state.trains[0].progress == progress && state.status == RAIL_RUNNING);

  rail_start(&state, 1);
  assert(rail_signal(&state, 1));
  forecast_make(&forecast, &state, 1);
  assert(forecast.stop_signal == 1 && forecast.arrival < 0);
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
  test_deadline();
  test_ledger();
  puts("NIGHT POST: recall, forecast, deadlines, and receipt checks passed");
  return 0;
}
