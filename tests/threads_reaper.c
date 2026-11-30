/*
 * Thread reaper test.
 *
 * Validates:
 * - every thread that exits is freed by the reaper, including the last one
 *   of a burst, with nothing else going on to prompt it
 *
 * Why:
 * - the reaper sleeps while its queue is empty and the exit path wakes it
 *   (threads.c: reaper() and reap_tcb()). If that wakeup could be lost, the
 *   TCB queued last would stay unfreed until some later thread happened to
 *   exit, and shutdown, which waits for n_active to reach zero, would hang
 *   without saying why. This test looks for the stuck TCB directly.
 *
 * How:
 * - n_active counts the normal TCBs that have not been freed; thread()
 *   increments it and the reaper's free_tcb() decrements it
 * - bursts of workers exit, a few at once and a few after some yields, so
 *   that exits land on different cores and at different moments relative to
 *   the reaper going to sleep; the first burst is a single thread, the case
 *   in which nothing but the wakeup can get the TCB freed
 * - after each burst the main thread only sleeps, and n_active must return
 *   to its starting value within REAP_DEADLINE jiffies
 */

#include "../kernel/threads.h"
#include "../kernel/heap.h"
#include "../kernel/print.h"
#include "../kernel/debug.h"
#include "../kernel/pit.h"

#define ROUNDS 6
// Far longer than reaping takes (a few jiffies), far shorter than a test timeout.
#define REAP_DEADLINE 3000

#define BURSTS 8
static int burst_sizes[BURSTS] = {1, 2, 3, 5, 8, 13, 21, 34};

static int ran = 0;

// Yield as many times as the argument says, then exit by returning.
static void worker(void* arg) {
  int yields = *(int*)arg;
  for (int i = 0; i < yields; i++) {
    yield();
  }
  __atomic_fetch_add(&ran, 1);
}

// Start `count` workers; worker k yields k % 4 times before it exits. The
// reaper frees each worker's Fun and argument with its TCB.
static void spawn_burst(int count) {
  for (int k = 0; k < count; k++) {
    int* yields = malloc(sizeof(int));
    assert(yields != NULL, "threads reaper test: argument allocation failed.\n");
    *yields = k % 4;

    struct Fun* fun = malloc(sizeof(struct Fun));
    assert(fun != NULL, "threads reaper test: Fun allocation failed.\n");
    fun->func = worker;
    fun->arg = yields;

    thread(fun);
  }
}

// Sleep until n_active is back to `expected`, or panic at the deadline: a TCB
// that is still unfreed then is one the reaper was never woken for.
static void wait_for_reaper(int round, int size, int expected) {
  unsigned start = current_jiffies;
  while (__atomic_load_n((int*)&n_active) != expected) {
    if (current_jiffies - start > REAP_DEADLINE) {
      int args[4] = { round, size, __atomic_load_n((int*)&n_active), expected };
      say("***threads reaper FAIL round=%d burst=%d n_active=%d expected=%d\n", args);
      panic("threads reaper test: an exited thread was not freed; the reaper missed its wakeup.\n");
    }
    sleep(1);
  }
}

// Run every burst ROUNDS times and check that each is reaped completely.
void kernel_main(void) {
  say("***threads reaper test start\n", NULL);

  int base = __atomic_load_n((int*)&n_active);
  int total = 0;
  for (int round = 0; round < ROUNDS; round++) {
    for (int b = 0; b < BURSTS; b++) {
      spawn_burst(burst_sizes[b]);
      total += burst_sizes[b];
      wait_for_reaper(round, burst_sizes[b], base);
    }
  }

  if (__atomic_load_n(&ran) != total) {
    int args[2] = { __atomic_load_n(&ran), total };
    say("***threads reaper FAIL ran=%d expected=%d\n", args);
    panic("threads reaper test: a worker was freed without having run.\n");
  }

  int args[2] = { ROUNDS * BURSTS, total };
  say("***threads reaper ok bursts=%d threads=%d\n", args);
  say("***threads reaper test complete\n", NULL);
}
