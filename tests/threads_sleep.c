/*
 * Sleep test.
 *
 * Validates:
 * - sleep blocks a thread for at least SLEEP_JIFFIES ticks
 * - sleeping threads eventually resume
 * - multiple sleepers with different delays can all complete
 *
 * How:
 * - start one measured sleeper and record the observed jiffy delta
 * - wait for it with a timeout so the test fails cleanly if it never resumes
 * - then launch three fixed-delay sleepers on core 0, the longest first, to
 *   exercise a few more wakeup times and their order
 */

#include "../kernel/threads.h"
#include "../kernel/pit.h"
#include "../kernel/heap.h"
#include "../kernel/print.h"
#include "../kernel/debug.h"
#include "../kernel/machine.h"

#define SLEEP_JIFFIES 8
#define MAX_WAIT_JIFFIES 300

static int done = 0;
static unsigned observed_sleep = 0;

// Sleep once and record how many jiffies elapsed.
static void sleeper_thread(void* arg) {
  (void)arg;

  unsigned start = current_jiffies;
  sleep(SLEEP_JIFFIES);
  unsigned end = current_jiffies;

  observed_sleep = end - start;
  __atomic_store_n(&done, 1);
}

// Sleep for a short fixed delay and report completion.
static void sleep_1(void* arg) {
  sleep(25);
  say("*** sleep_1 ok\n", NULL);
}

// Sleep for a medium fixed delay and report completion.
static void sleep_2(void* arg) {
  sleep(50);
  say("*** sleep_2 ok\n", NULL);
}

// Sleep for the longest fixed delay and report completion.
static void sleep_3(void* arg) {
  sleep(75);
  say("*** sleep_3 ok\n", NULL);
}

// Launch a few more sleepers to exercise staggered wakeup ordering, and outlast
// them. The .ok file expects the order of their deadlines, which are only 25
// jiffies apart. When cores run freely, one of them can stand still for longer
// than that, so the order is certain only if this thread and its sleepers share
// a core. They run on core 0, because it counts the jiffies.
static void staggered_sleeps(void* arg) {
  struct Fun* sleep_1_fun = malloc(sizeof(struct Fun));
  struct Fun* sleep_2_fun = malloc(sizeof(struct Fun));
  struct Fun* sleep_3_fun = malloc(sizeof(struct Fun));
  assert(sleep_1_fun != NULL && sleep_2_fun != NULL && sleep_3_fun != NULL,
    "sleep test: Fun allocation failed.\n");

  sleep_1_fun->func = sleep_1;
  sleep_1_fun->arg = NULL;
  sleep_2_fun->func = sleep_2;
  sleep_2_fun->arg = NULL;
  sleep_3_fun->func = sleep_3;
  sleep_3_fun->arg = NULL;

  thread_(sleep_3_fun, NORMAL_PRIORITY, CORE_0);
  thread_(sleep_1_fun, NORMAL_PRIORITY, CORE_0);
  thread_(sleep_2_fun, NORMAL_PRIORITY, CORE_0);

  sleep(100);

  say("***sleep test complete\n", NULL);
}

// Run the measured sleeper first, then a few fixed-delay follow-up sleeps.
void kernel_main(void) {
  say("***sleep test start\n", NULL);

  struct Fun* fun = malloc(sizeof(struct Fun));
  assert(fun != NULL, "sleep test: Fun allocation failed.\n");
  fun->func = sleeper_thread;
  fun->arg = NULL;
  thread(fun);

  // Wait for the measured sleeper with a timeout.
  unsigned wait_start = current_jiffies;
  while (__atomic_load_n(&done) == 0) {
    unsigned elapsed = current_jiffies - wait_start;
    if (elapsed > MAX_WAIT_JIFFIES) {
      int args[2] = { (int)elapsed, MAX_WAIT_JIFFIES };
      say("***sleep FAIL timeout elapsed=%d max=%d\n", args);
      panic("sleep test: sleeper did not resume\n");
    }
    yield();
  }

  // The measured sleep must last at least the requested duration.
  if (observed_sleep < SLEEP_JIFFIES) {
    int args[2] = { (int)observed_sleep, SLEEP_JIFFIES };
    say("***sleep FAIL slept=%d expected_min=%d\n", args);
    panic("sleep test: resumed too early\n");
  }

  struct Fun* staggered_fun = malloc(sizeof(struct Fun));
  assert(staggered_fun != NULL, "sleep test: Fun allocation failed.\n");
  staggered_fun->func = staggered_sleeps;
  staggered_fun->arg = NULL;
  thread_(staggered_fun, NORMAL_PRIORITY, CORE_0);
}
