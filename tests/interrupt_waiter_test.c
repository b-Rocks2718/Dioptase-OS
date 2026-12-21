/*
 * Interrupt waiter handoff test.
 *
 * Validates:
 * - an interrupt immediately before waiter publication is seen by the
 *   post-switch publisher, which takes the wake
 * - an interrupt immediately after publication detaches the waiter itself
 * - exactly one side owns each wake and stale events can be cleared before a
 *   driver drains or checks its device
 * - repeated pre-publication interrupts coalesce without losing the wake
 * - a publisher held up between its two steps (show the thread, then check
 *   for a signal) cannot lose the signal meant for the thread's next wait,
 *   and cannot wake that wait twice. A core can be held up there for long
 *   enough that the thread is woken, runs, and waits again: in the emulator
 *   every core is a host thread.
 * - only prepare clears the notification
 *
 * How:
 * - drive the helper's atomic operations in each possible linearized order;
 *   the held-up cases call publish's two steps separately with other
 *   operations between them
 * - use one static TCB as the single waiter and verify which operation returns
 *   ownership of it
 */

#include "../kernel/interrupt_waiter.h"
#include "../kernel/print.h"
#include "../kernel/debug.h"

static struct TCB waiter_thread;

static void expect_thread(char* message, struct TCB* got, /* Require the handoff operation to return the expected waiter. */
    struct TCB* expected){
  if (got != expected){
    int args[2] = { (int)got, (int)expected };
    say("***interrupt waiter FAIL got=0x%X expected=0x%X\n", args);
    panic(message);
  }
}

static void test_signal_before_publish(void){ /* Verify publication takes the wake for a signal that arrived before a waiter was visible. */
  struct InterruptWaiter waiter;

  interrupt_waiter_init(&waiter);
  interrupt_waiter_prepare(&waiter);

  expect_thread(
    "interrupt waiter test: pre-publication signal unexpectedly found a thread.\n",
    interrupt_waiter_signal(&waiter), NULL);
  expect_thread(
    "interrupt waiter test: publisher did not take the wake for the pending signal.\n",
    interrupt_waiter_publish(&waiter, &waiter_thread), &waiter_thread);
}

static void test_publish_before_signal(void){ /* Verify a later signal detaches an already-published waiter. */
  struct InterruptWaiter waiter;

  interrupt_waiter_init(&waiter);
  interrupt_waiter_prepare(&waiter);

  expect_thread(
    "interrupt waiter test: publisher woke without a pending signal.\n",
    interrupt_waiter_publish(&waiter, &waiter_thread), NULL);
  expect_thread(
    "interrupt waiter test: post-publication signal did not detach the thread.\n",
    interrupt_waiter_signal(&waiter), &waiter_thread);
}

static void test_prepare_clears_stale_signal(void){ /* Verify preparing a new wait discards signal state from the preceding cycle. */
  struct InterruptWaiter waiter;

  interrupt_waiter_init(&waiter);
  expect_thread(
    "interrupt waiter test: stale signal unexpectedly found a thread.\n",
    interrupt_waiter_signal(&waiter), NULL);

  interrupt_waiter_prepare(&waiter);
  expect_thread(
    "interrupt waiter test: prepare did not clear stale signal state.\n",
    interrupt_waiter_publish(&waiter, &waiter_thread), NULL);
  expect_thread(
    "interrupt waiter test: signal after prepare did not detach the thread.\n",
    interrupt_waiter_signal(&waiter), &waiter_thread);
}

static void test_prepublication_signals_coalesce(void){ /* Verify repeated early signals produce exactly one wake on publication. */
  struct InterruptWaiter waiter;

  interrupt_waiter_init(&waiter);
  interrupt_waiter_prepare(&waiter);

  expect_thread(
    "interrupt waiter test: first coalesced signal found a thread.\n",
    interrupt_waiter_signal(&waiter), NULL);
  expect_thread(
    "interrupt waiter test: second coalesced signal found a thread.\n",
    interrupt_waiter_signal(&waiter), NULL);
  expect_thread(
    "interrupt waiter test: coalesced signals did not produce one wake.\n",
    interrupt_waiter_publish(&waiter, &waiter_thread), &waiter_thread);
}

static void test_held_up_publisher_keeps_later_signal(void){ /* Verify a late second step of one wait leaves the signal for the next wait in place. */
  struct InterruptWaiter waiter;

  interrupt_waiter_init(&waiter);
  interrupt_waiter_prepare(&waiter);

  // Wait 1: the publisher shows the thread and is held up before its check.
  interrupt_waiter_show(&waiter, &waiter_thread);

  // Signal 1 detaches the thread. It runs, prepares, and finds nothing to do.
  expect_thread(
    "interrupt waiter test: signal 1 did not detach the shown thread.\n",
    interrupt_waiter_signal(&waiter), &waiter_thread);
  interrupt_waiter_prepare(&waiter);

  // Signal 2 arrives before the thread is visible again.
  expect_thread(
    "interrupt waiter test: signal 2 found a thread before wait 2 showed one.\n",
    interrupt_waiter_signal(&waiter), NULL);

  // Wait 1's check runs only now. No thread is visible, so it wakes nobody,
  // and it must leave signal 2 for wait 2.
  expect_thread(
    "interrupt waiter test: wait 1's late check found a thread that was not shown.\n",
    interrupt_waiter_take_if_signalled(&waiter), NULL);

  expect_thread(
    "interrupt waiter test: wait 1's late check took signal 2 away from wait 2; the thread would sleep with an event waiting.\n",
    interrupt_waiter_publish(&waiter, &waiter_thread), &waiter_thread);
}

static void test_held_up_publisher_wakes_later_wait_once(void){ /* Verify a late second step that meets the next wait's thread hands out exactly one wake. */
  struct InterruptWaiter waiter;

  interrupt_waiter_init(&waiter);
  interrupt_waiter_prepare(&waiter);

  // As above up to signal 2: wait 1 is held up after showing the thread,
  // signal 1 wakes it, it prepares, and signal 2 finds nobody.
  interrupt_waiter_show(&waiter, &waiter_thread);
  expect_thread(
    "interrupt waiter test: signal 1 did not detach the shown thread.\n",
    interrupt_waiter_signal(&waiter), &waiter_thread);
  interrupt_waiter_prepare(&waiter);
  expect_thread(
    "interrupt waiter test: signal 2 found a thread before wait 2 showed one.\n",
    interrupt_waiter_signal(&waiter), NULL);

  // Wait 2 shows the thread, and wait 1's late check runs before wait 2's
  // own. Signal 2 is outstanding and the thread is blocked, so the late
  // check may wake it; wait 2's check must then find it gone.
  interrupt_waiter_show(&waiter, &waiter_thread);
  expect_thread(
    "interrupt waiter test: wait 1's late check did not take the thread signal 2 is owed.\n",
    interrupt_waiter_take_if_signalled(&waiter), &waiter_thread);
  expect_thread(
    "interrupt waiter test: wait 2's check woke a thread that wait 1's late check already took.\n",
    interrupt_waiter_take_if_signalled(&waiter), NULL);
}

static void test_only_prepare_clears_signal(void){ /* Verify a wake leaves the notification set until the thread prepares again. */
  struct InterruptWaiter waiter;

  interrupt_waiter_init(&waiter);
  interrupt_waiter_prepare(&waiter);

  expect_thread(
    "interrupt waiter test: early signal found a thread.\n",
    interrupt_waiter_signal(&waiter), NULL);
  expect_thread(
    "interrupt waiter test: publisher did not take the wake for the pending signal.\n",
    interrupt_waiter_publish(&waiter, &waiter_thread), &waiter_thread);

  // No prepare in between: the notification is still outstanding, so a
  // second wait returns at once instead of sleeping.
  expect_thread(
    "interrupt waiter test: publish cleared the notification; only prepare may.\n",
    interrupt_waiter_publish(&waiter, &waiter_thread), &waiter_thread);

  interrupt_waiter_prepare(&waiter);
  expect_thread(
    "interrupt waiter test: prepare did not clear the notification.\n",
    interrupt_waiter_publish(&waiter, &waiter_thread), NULL);
  expect_thread(
    "interrupt waiter test: signal after prepare did not detach the thread.\n",
    interrupt_waiter_signal(&waiter), &waiter_thread);
}

void kernel_main(void){ /* Exercise interrupt-wait publication and race arbitration. */
  say("***interrupt waiter test start\n", NULL);

  test_signal_before_publish();
  say("***interrupt waiter signal-before-publish ok\n", NULL);

  test_publish_before_signal();
  say("***interrupt waiter publish-before-signal ok\n", NULL);

  test_prepare_clears_stale_signal();
  say("***interrupt waiter prepare ok\n", NULL);

  test_prepublication_signals_coalesce();
  say("***interrupt waiter coalescing ok\n", NULL);

  test_held_up_publisher_keeps_later_signal();
  say("***interrupt waiter held-up publisher keeps the next signal ok\n", NULL);

  test_held_up_publisher_wakes_later_wait_once();
  say("***interrupt waiter held-up publisher wakes once ok\n", NULL);

  test_only_prepare_clears_signal();
  say("***interrupt waiter only prepare clears ok\n", NULL);

  say("***interrupt waiter test complete\n", NULL);
}
