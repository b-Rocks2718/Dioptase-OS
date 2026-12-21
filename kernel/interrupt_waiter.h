#ifndef INTERRUPT_WAITER_H
#define INTERRUPT_WAITER_H

#include "TCB.h"

/*
 * Single-thread waiter handoff for asynchronous kernel producers, including
 * interrupt-driven devices.
 *
 * Concurrency contract:
 * - Exactly one thread may publish itself as the waiter.
 * - Device ISRs or kernel-thread producers may signal from any core.
 * - All atomic operations use the architecture's sequentially consistent
 *   memory model; no relaxed ordering is assumed.
 * - A non-NULL TCB returned by publish or signal is detached from the waiter
 *   and owned by the caller, which must enqueue exactly one scheduler wake
 *   through the path appropriate to its execution context.
 * - event_pending is set by signal and cleared only by the waiting thread, in
 *   prepare. Signal and publish are each two atomic steps, and a core can be
 *   held up between them for any length of time (in the emulator a core is a
 *   host thread). The half that runs late must not be able to take a
 *   notification away from a wait that began in the meantime, which is why
 *   publish reads the flag and never clears it.
 * - A wake means "look again", not "your event happened": a late half can
 *   wake a wait that began after the notification it belongs to (for a
 *   signaler, at most once per signal). After waking, the thread calls
 *   prepare, checks its backing state, and waits again if nothing is there.
 *   A wait without a prepare since the last notification returns at once.
 *
 * CPU-state contract:
 * - init runs in kernel mode before any producer is enabled, or during
 *   shutdown after no producer or consumer can execute.
 * - prepare runs in the sole worker/consumer thread in kernel mode. Interrupts
 *   may be enabled; cross-core exclusion comes from the atomic event state.
 * - publish runs in the idle context after block() has completely saved the
 *   outgoing thread. Current-core interrupts are disabled, and the published
 *   TCB is neither running nor present in another scheduler queue.
 * - signal runs in kernel mode. In ISR context, global interrupts are disabled
 *   by hardware and the caller must use an interrupt-safe scheduler wake. In
 *   thread context, the caller may use the ordinary scheduler wake path.
 *   Neither caller may directly context switch or modify the returned TCB.
 *
 * Neither operation takes a lock, allocates memory, loops, or changes the
 * interrupt mask, so signal is safe for bounded-time interrupt handlers.
 */
struct InterruptWaiter {
  struct TCB* thread;
  int event_pending;
};

// Postcondition: no thread is published and no device event is pending.
void interrupt_waiter_init(struct InterruptWaiter* waiter);

/*
 * Clear event state before the owning thread drains or directly checks the
 * backing queue/device. An event concurrent with this store is safe: it is
 * either represented in that backing state or remains pending for publish.
 * Only the waiting thread calls this, and nothing else clears the flag.
 * Postcondition: earlier notifications are consumed; a later notification is
 * preserved by signal or represented in the device state the caller checks.
 */
void interrupt_waiter_prepare(struct InterruptWaiter* waiter);

/*
 * Publish one already-blocked thread. If a producer has signalled since the
 * thread's last prepare, detach and return the thread so the post-switch
 * callback can defer its wake. Otherwise leave it published and return NULL
 * for a future signal to detach.
 * Postcondition: a non-NULL return is detached; a NULL return leaves thread
 * published unless a concurrent signal already detached it. event_pending is
 * unchanged either way.
 */
struct TCB* interrupt_waiter_publish(struct InterruptWaiter* waiter,
  struct TCB* thread);

/*
 * The two atomic steps of publish, in order. Kernel code calls publish;
 * these exist separately so tests/interrupt_waiter_test.c can put other
 * operations between them, which is what a held-up core does.
 *
 * show makes the blocked thread visible to signalers. take_if_signalled
 * reads event_pending and, if a signal has arrived since the last prepare,
 * takes back whichever thread is visible (NULL if a signaler already has it).
 * A take that runs late can return a thread that a later show made visible:
 * that wake is still correct, because the thread is blocked whenever it is
 * visible and the flag says a notification is outstanding for it.
 */
void interrupt_waiter_show(struct InterruptWaiter* waiter, struct TCB* thread);
struct TCB* interrupt_waiter_take_if_signalled(struct InterruptWaiter* waiter);

/*
 * Record a producer event before looking for the waiter. Return and detach the
 * published thread, or NULL when publication has not happened yet; a later
 * publish then sees event_pending and returns the thread to that caller.
 * Postcondition: event_pending is true until the waiting thread's next
 * prepare; a non-NULL return is detached and owned exclusively by the
 * signaler.
 */
struct TCB* interrupt_waiter_signal(struct InterruptWaiter* waiter);

/*
 * Consumer side: block the calling thread until a producer signals. Call
 * prepare, drain/check the backing state, and call this only when nothing was
 * found. A signal that raced with that check makes this return after a single
 * reschedule rather than being lost.
 *
 * Preconditions: kernel mode, the sole consumer thread for this waiter, a
 * non-idle TCB, and no spinlock held. Postcondition: the thread was woken by
 * exactly one detach (publish-time or signal-time). The detach may belong to
 * a notification the thread has already acted on, so the caller checks its
 * state again and does not assume the event it waited for has happened.
 */
void interrupt_waiter_wait(struct InterruptWaiter* waiter);

// Thread-context producer: signal, then wake any detached waiter through the
// ordinary scheduler path.
void interrupt_waiter_notify(struct InterruptWaiter* waiter);

// ISR producer (interrupts disabled by hardware): signal, then defer any
// detached waiter's wake through the bounded-time interrupt wake path.
void interrupt_waiter_notify_from_interrupt(struct InterruptWaiter* waiter);

#endif // INTERRUPT_WAITER_H
