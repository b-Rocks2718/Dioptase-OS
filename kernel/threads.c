#include "atomic.h"
#include "machine.h"
#include "TCB.h"
#include "print.h"
#include "heap.h"
#include "threads.h"
#include "queue.h"
#include "per_core.h"
#include "debug.h"
#include "pit.h"
#include "interrupts.h"
#include "config.h"
#include "ps2.h"
#include "mouse.h"
#include "scheduler.h"
#include "vmem.h"
#include "sys.h"
#include "promise.h"
#include "audio.h"
#include "physmem.h"
#include "sd_driver.h"
#include "string.h"

// jump_to_user executes one rfe, so this is the only PSR depth from which a
// final kernel-return path can enter a user signal handler in user mode.
#define USER_RETURNABLE_PSR_DEPTH 1

struct SpinQueue global_ready_queue[PRIORITY_LEVELS][MLFQ_LEVELS];
struct SpinQueue reaper_queue;

// Holds the reaper thread's TCB while it is parked with nothing to free, and
// is empty otherwise. Protected by reaper_queue.spinlock, the lock that also
// guards the queue's contents, so that "is anything queued" and "park the
// reaper" are a single step to a core that is queueing a TCB (see reaper()).
static struct Queue reaper_parked;

volatile int n_active = 0;
bool bootstrapping = true;

int shutdown_barrier = 0;

unsigned DEFAULT_INTERRUPT_MASK = 
  GLOBAL_INT_ENABLE | 
  SD_0_INT_ENABLE | SD_1_INT_ENABLE | 
  PIT_INT_ENABLE |
  PS2_INT_ENABLE |
  MOUSE_INT_ENABLE |
  IPI_INT_ENABLE |
  AUDIO_INT_ENABLE;

// Free a thread callback wrapper and its optional argument storage.
static void free_fun(struct Fun* fun) {
  if (fun->arg != NULL) {
    free(fun->arg);
  }
  free(fun);
}

// Publish one child exit and revoke its TCB from every descriptor holder.
//
// Atomicity: state_lock serializes child_tcb and pending-signal access across
// cores.  Once this function clears child_tcb, no sender can obtain the TCB;
// only then may the caller enqueue it for reaping.
static void publish_exit(struct TCB* child, unsigned rc) {
  struct ChildDescriptor* descriptor = child->parent_promise;
  if (descriptor == NULL){
    return;
  }

  clh_lock_acquire(&descriptor->state_lock);
  assert(descriptor->child_tcb == child,
    "child exit: descriptor does not reference exiting TCB.\n");
  descriptor->child_tcb = NULL;
  clh_lock_release(&descriptor->state_lock);

  promise_set(descriptor->child_promise, (void*)rc);
  child->parent_promise = NULL;
  child_descriptor_release(descriptor);
}

// Carry the selected user signal handler and signal number across return setup.
struct SignalDelivery {
  void* handler;
  int signal;
};

// Select one pending signal for delivery or report that the thread must exit.
// The caller runs for the current live TCB in kernel mode at the final user
// return boundary, with interrupts disabled and no lock held. That TCB cannot
// run on another core at the same time. The saved user frame and address space
// remain installed; this helper neither switches modes nor changes MMU state.
//
// This runs on every final return to user mode, including after each TLB
// miss, so an empty pending bitmap is detected without state_lock (the lock
// was about 40% of a TLB miss's cost). Reading it unlocked is safe because,
// while this thread is live, other cores only ever set its pending bits, under
// state_lock, and only this thread clears them. The one-word load observes the
// bitmap either before or after any concurrent sender's update (the memory
// model is sequentially consistent), so reading zero is equivalent to taking
// the lock just before that sender did: its bit stays pending for this
// thread's next final user return, at the latest the next PIT tick while it
// runs in user mode. A nonzero bitmap takes the lock as before.
static bool has_unhandled_signal(struct TCB* child,
    struct SignalDelivery* delivery) {
  struct ChildDescriptor* descriptor = child->parent_promise;
  if (descriptor == NULL){
    return false;
  }

  // The mask belongs to this thread alone, so it needs no lock either.
  assert((child->signal_mask & ((1u << MAX_MASKABLE_SIGNAL) - 1)) == child->signal_mask,
    "child signal mask has bits set beyond MAX_MASKABLE_SIGNAL.\n");
  if (__atomic_load_n((int*)&child->pending_signals) == 0){
    return false;
  }

  clh_lock_acquire(&descriptor->state_lock);
  bool terminate = false;

  unsigned current_signals = child->pending_signals & (~child->signal_mask);
  
  unsigned nonmaskable_signals =
    current_signals & ~((1u << MAX_MASKABLE_SIGNAL) - 1);
  bool kill_signal = (current_signals & (1u << SIGNAL_KILL)) != 0;

  bool in_signal_handler = child->in_signal_handler;

  if (kill_signal){
    // cannot mask or handle kill signal
    terminate = true;
  } else if (in_signal_handler) {
    if (nonmaskable_signals != 0){
      // nonmaskable signals cannot be handled while in a signal handler
      terminate = true;
    }
    // maskable signals can wait until we exit this handler
  } else {
    // not in a signal handler
    if (current_signals != 0){
      // check for a signal handler to run
      for (int i = 0; i < MAX_SIGNALS; i++){
        if ((current_signals & (1u << i))){
          if (child->signal_handlers[i]) {
            // found a handler we can use
            assert(delivery != NULL,
              "has_unhandled_signal: delivery pointer is NULL.\n");
            delivery->handler = child->signal_handlers[i];
            delivery->signal = i;

            // clear the signal from pending_signals so we don't run it again
            child->pending_signals &= ~(1u << i);

            break;
          } else {
            // no handler and signal is not masked -> terminate
            terminate = true;
            break;
          }
        }
      }
    }
  }

  clh_lock_release(&descriptor->state_lock);
  return terminate;
}

// Release a stopped TCB's stack, address space, descriptors, and node storage.
static void free_tcb(struct TCB* tcb) {
  assert(tcb != NULL, "trying to free resources of a NULL TCB.\n");
  assert(tcb->stack != NULL, "TCB stack is already NULL.\n");
  
  free(tcb->stack);
  free_fun(tcb->thread_fun);
  
  vmem_destroy_address_space(tcb);
  free_vme_list(tcb->vme_list);

  deallocate_all_descriptors(tcb);

  node_free(tcb->cwd);
  free(tcb->cwd_path);

  free(tcb->my_node);

  free(tcb);

  __atomic_fetch_add((int*)&n_active, -1);
}

// Whether a stopped thread is queued for the reaper. acquire_or_block() calls
// this with reaper_queue.spinlock held, once before the reaper blocks and once
// more from its block() continuation; it reads the queue and changes nothing.
static bool reaper_has_work(void* unused){
  return reaper_queue.head != NULL;
}

// Reaper thread: runs forever, freeing the resources of stopped threads.
//
// It sleeps while reaper_queue is empty and is woken by reap_tcb(), instead
// of yielding in a loop: a thread that is always runnable keeps one core out
// of its idle sleep for good and takes a share of whichever core it lands on.
//
// Preconditions: kernel mode, a daemon TCB of its own, interrupts enabled, no
// spinlock held; threads_init() has initialized reaper_queue and
// reaper_parked.
//
// Why no wakeup is lost. Everything below happens under reaper_queue.spinlock,
// so the steps of two cores cannot interleave inside one another:
//   - reaper: acquire_or_block() takes the lock and looks at the queue. If it
//     is empty the thread blocks, and its block() continuation, which runs
//     once the thread's context is saved, takes the lock again, looks again,
//     and only then either parks the TCB on reaper_parked (still empty) or
//     wakes it at once (a TCB arrived in between).
//   - reap_tcb(): appends the TCB under the lock, then takes the lock again to
//     detach whatever is on reaper_parked, and wakes it after releasing.
// So if the reaper parks, the queue was empty under the lock at that moment;
// any TCB appended later is appended by a reap_tcb() whose detach step comes
// after the parking and therefore finds the reaper and wakes it. And a parked
// TCB is detached by exactly one reap_tcb(), so the reaper is never made
// runnable twice.
//
// There is deliberately no flag saying "work arrived" for a later wait to
// consume. An earlier version waited on an InterruptWaiter, whose continuation
// publishes the waiter and then clears such a flag in two separate atomic
// steps. A core held up between those two steps (a host thread of the emulator
// can be descheduled there) could let the reaper be woken, drain, and begin
// its next wait, and then clear the flag set for that next wait: the TCB that
// set it stayed queued with the reaper asleep.
//
// Shutdown: the last normal thread's TCB is freed here like any other, which
// takes n_active to zero. The reaper then finds the queue empty and parks; it
// stays on reaper_parked through shutdown (docs/threading.md), in no scheduler
// queue, and holds no lock while parked, so scheduler teardown may destroy
// reaper_queue.
static void reaper(void){
  while (true){
    struct TCB* tcb = spin_queue_remove_all(&reaper_queue);
    if (tcb == NULL){
      acquire_or_block(&reaper_queue.spinlock, &reaper_parked, reaper_has_work, NULL);
      continue;
    }
    while (tcb != NULL){
      struct TCB* prev = tcb;
      tcb = tcb->next;
      free_tcb(prev);
    }
  }
  panic("reaper thread tried to exit\n");
}

// Allocate a kernel-mode TCB whose first context switch enters thread_entry()
// on a fresh stack and runs thread_fun. Every field not set here is zero.
//
// Daemon TCBs (daemon()) live until shutdown and never enter user mode, so
// their storage comes from leak() and they get no stdio descriptors. Ordinary
// TCBs use reclaimable malloc() storage that free_tcb() later releases.
static struct TCB* make_tcb(struct Fun* thread_fun, enum ThreadPriority priority,
    enum CoreAffinity core_affinity, bool is_daemon){
  void* (*alloc)(unsigned) = is_daemon ? leak : malloc;

  struct TCB* tcb = alloc(sizeof(struct TCB));
  memset(tcb, 0, sizeof(struct TCB));

  unsigned* stack = alloc(TCB_STACK_SIZE);
  assert(((unsigned)stack & 3) == 0, "make_tcb: kernel stack is not 4-byte aligned.\n");
  unsigned stack_top = (unsigned)&stack[TCB_STACK_SIZE / sizeof(unsigned) - 1];
  tcb->stack = stack;
  tcb->ksp = stack_top;
  tcb->bp = stack_top;
  tcb->ra = (unsigned)thread_entry;
  tcb->thread_fun = thread_fun;
  tcb->psr = 1; // kernel mode
  tcb->imr = DEFAULT_INTERRUPT_MASK;

  tcb->can_preempt = true;
  tcb->core_affinity = core_affinity;
  tcb->priority = priority;
  tcb->mlfq_level = LEVEL_ZERO;
  tcb->remaining_quantum = TIME_QUANTUM[LEVEL_ZERO];

  tcb->cwd = &fs.root;
  tcb->cwd_path = alloc(2);
  tcb->cwd_path[0] = '/';
  tcb->cwd_path[1] = 0;

  init_descriptors(tcb, !is_daemon);

  tcb->my_node = alloc(sizeof(struct CLHNode));
  tcb->my_node->locked = false;
  tcb->my_node->interrupt_state = 0;

  tcb->is_daemon = is_daemon;
  return tcb;
}

// create a thread to run the given function, and add it to the global ready queue
void thread(struct Fun* thread_fun){
  thread_(thread_fun, NORMAL_PRIORITY, ANY_CORE);
}

// create a thread to run the given function, and add it to the global ready queue
// allows specifying the thread's priority and the core affinity
void thread_(struct Fun* thread_fun, 
    enum ThreadPriority priority, enum CoreAffinity core_affinity){
  struct TCB* tcb = make_tcb(thread_fun, priority, core_affinity, false);
  __atomic_fetch_add((int*)&n_active, 1);
  __atomic_store_n(&bootstrapping, false);

  tcb->pid = create_page_directory();
  assert_always(tcb->pid != 0,
    "thread: failed to allocate a page directory for a new kernel thread.\n");
  vmem_new_tlb_generation(tcb);

  scheduler_wake_thread(tcb);
}

// same as thread(), but doesn't modify bootstrapping or n_active
// used to make stuff like reaper threads that won't count as active threads
// and leave the system in the bootstrapping phase
// leaks mem because it assumes these threads run forever
void daemon(struct Fun* thread_fun, enum ThreadPriority priority, enum CoreAffinity core_affinity){
  scheduler_wake_thread(make_tcb(thread_fun, priority, core_affinity, true));
}

// initialize thread structures; should only be called once on one core
void threads_init(void){
  scheduler_init();
  queue_init(&reaper_parked);

  shutdown_barrier = CONFIG.num_cores;

  struct Fun* reaper_fun = leak(sizeof (struct Fun));
  reaper_fun->func = (void (*)(void *))reaper;
  reaper_fun->arg = NULL;

  daemon(reaper_fun, LOW_PRIORITY, ANY_CORE);
}

// Switch away from the current thread and run func(arg) in the next context.
// `was` is restored when this thread resumes. The callback runs with interrupts
// enabled only when run_with_interrupts requests it; otherwise they are enabled
// after it returns. Interrupts must be disabled on entry, the current thread must
// be core->current_thread, and the callback must not modify the next TCB.
void block(unsigned was, void (*func)(void *), void *arg, bool run_with_interrupts) {
  struct PerCore* core = get_per_core();
  struct TCB* me = core->current_thread;
  struct TCB* idle = &core->idle_thread;

  assert_always(me->my_node->locked == false, "threads block: thread tried to block while holding a spinlock.\n");

  assert_always(me != idle, "threads block: idle thread attempted to block.\n");

  // The idle thread has pid 0 and never uses TLB-mapped memory, so this
  // switch keeps the TLB (see vmem_tlb_switch_needs_flush).
  context_switch(me, idle, func, arg, &core->current_thread, was, run_with_interrupts,
    false);
}

// Arguments carried from acquire_or_block() into its block() continuation.
struct AcquireOrBlock {
  struct CLHLock* lock;
  struct Queue* waiters;
  bool (*try_acquire)(void*);
  void* obj;
  struct TCB* tcb;
};

// block() continuation: runs on the idle thread after the waiter is saved.
// Either the resource became available (wake the waiter immediately) or the
// waiter is published on the queue for a later hand-off.
static void acquire_or_block_enqueue(void* arg){
  struct AcquireOrBlock* args = (struct AcquireOrBlock*)arg;

  clh_lock_acquire(args->lock);
  if (args->try_acquire(args->obj)){
    clh_lock_release(args->lock);
    scheduler_wake_thread(args->tcb);
  } else {
    queue_add(args->waiters, args->tcb);
    clh_lock_release(args->lock);
  }
}

void acquire_or_block(struct CLHLock* lock, struct Queue* waiters,
    bool (*try_acquire)(void*), void* obj){
  clh_lock_acquire(lock);
  bool acquired = try_acquire(obj);
  clh_lock_release(lock);
  if (acquired){
    return;
  }

  unsigned was = interrupts_disable();
  struct AcquireOrBlock args;
  args.lock = lock;
  args.waiters = waiters;
  args.try_acquire = try_acquire;
  args.obj = obj;
  args.tcb = get_current_tcb();
  block(was, acquire_or_block_enqueue, &args, true);
}

// called when a new thread first runs
// calls the thread's main function and calls stop() when it returns
void thread_entry(void) {
  struct TCB* current_tcb = get_current_tcb();
  struct Fun* thread_fun = current_tcb->thread_fun;
  unsigned rc = 0;
  if (thread_fun != NULL) {
    // Catch corrupted thread trampoline state before an indirect branch can jump to 0x0.
    if (thread_fun->func == NULL) {
      int args[4] = {
        get_core_id(),
        (int)current_tcb,
        (int)thread_fun,
        (int)thread_fun->arg
      };
      say("| thread_entry null func core=%d tcb=0x%X fun=0x%X arg=0x%X\n", args);
      panic("thread_entry: thread_fun->func is NULL.\n");
    }
    rc = (*(unsigned (*)(void *))thread_fun->func)(thread_fun->arg);
  }

  // Thread cleanup:
  // stop() places thread in reaper queue
  // reaper thread eventually frees thread

  stop(rc);
}

// empty function to pass into context_switch
// when we don't need to run any callback
static void nothing(void* unused) {}

// Enter a user signal handler on the thread's dedicated signal stack.
//
// Preconditions:
// - The caller executes in kernel mode on behalf of the currently installed,
//   non-idle user TCB. That TCB's PID and kernel stack are active on this core.
// - handler names executable memory in that TCB's user address space.
// - signal_stack_top names the top of the current image's writable signal
//   stack and no signal handler is already active.
//
// Postconditions:
// - sigreturn() clears in_signal_handler and resumes this kernel activation,
//   allowing the interrupted user context to be restored by its trap or
//   exception wrapper.
// - exit(), a handler fault, or a normal C return leaves in_signal_handler set;
//   the current TCB is then published as exited and is never rescheduled.
//
// Concurrency and CPU state:
// - The current TCB cannot execute concurrently on another core. Final-return
//   delivery and current-thread exception delivery therefore own
//   in_signal_handler and signal_handlers without ChildDescriptor.state_lock.
// - Signals sent from other cores mutate pending_signals under state_lock and
//   are observed by a later final user-return path after this handler
//   completes. The
//   architecture memory model is sequentially consistent.
// - jump_to_user performs the kernel-to-user transition and preserves the
//   kernel continuation on the TCB's current kernel stack. Because
//   jump_to_user replaces architectural r31 with the signal-stack pointer, the
//   original user r31 is explicitly restored before the suspended context
//   continues.
// - PSR must be exactly 1. jump_to_user executes one rfe, so a larger nesting
//   depth would leave the handler in kernel mode, where r31 aliases KSP rather
//   than the user signal-stack pointer.
static void run_user_signal_handler(void* handler, unsigned arg1,
    unsigned arg2) {
  struct TCB* me = get_current_tcb();
  assert(me != NULL,
    "signal delivery: current TCB is NULL while entering user handler.\n");
  assert(!me->in_signal_handler,
    "signal delivery: attempted nested user signal handler entry.\n");

  // Make handler activation atomic with respect to PIT return processing. If
  // interrupts remained enabled between selecting a signal and setting
  // in_signal_handler, a PIT could select a second signal in that window and
  // create a nested handler despite the no-nesting contract.
  unsigned caller_imr = interrupts_disable();
  unsigned saved_user_sp = get_user_sp();
  me->in_signal_handler = true;
  assert(get_cr0() == USER_RETURNABLE_PSR_DEPTH,
    "signal delivery: user handler entry requires PSR depth 1.\n");

  /*
   * interrupts_disable() clears the complete IMR, including every individual
   * device-enable bit. Restore the caller's lower mask bits before rfe, but
   * keep IMR[31] clear so no interrupt can enter between publishing
   * in_signal_handler and jump_to_user saving its kernel continuation. Per the
   * ISA, rfe sets the global-enable bit while retaining these lower bits.
   */
  interrupts_restore(caller_imr & ~GLOBAL_INT_ENABLE);
  int rc = jump_to_user((unsigned)handler, me->signal_stack_top, arg1, arg2);

  // A handler returns here through a nested sigreturn trap. That trap's
  // return-to-kernel path leaves interrupts enabled, but the suspended outer
  // wrapper may have entered with interrupts disabled (notably PIT). Prevent
  // another interrupt from observing the handler's user SP, restore the
  // suspended user SP, then re-establish the caller's exact IMR.
  interrupts_disable();
  set_user_sp(saved_user_sp);
  interrupts_restore(caller_imr);
  if (me->in_signal_handler) {
    // The handler did not call sigreturn(). This includes an explicit exit,
    // a user exception that aborted its nested jump_to_user(), and a normal
    // return through an undefined return address on the fresh signal stack.
    stop(rc);
  }
}

// Arrange a user return through the current thread's selected signal handler.
bool try_run_current_signal_handler(int signal, unsigned arg1, unsigned arg2) {
  if (signal < 0 || signal >= MAX_SIGNALS){
    return false;
  }

  struct TCB* me = get_current_tcb();
  if (me == NULL || me->in_signal_handler ||
      me->signal_handlers[signal] == NULL){
    return false;
  }

  run_user_signal_handler(me->signal_handlers[signal], arg1, arg2);
  return true;
}

// Linearize sigreturn with cross-core signal publication.
//
// Preconditions:
// - The current non-idle user TCB is executing the TRAP_SIGRETURN continuation
//   in kernel mode, and in_signal_handler is true.
// - No spinlock is held on entry. Interrupts may be enabled by trap entry.
//
// Postconditions:
// - If a nonmaskable signal was published before state_lock is acquired, the
//   current TCB terminates through stop() and this function does not return.
// - Otherwise in_signal_handler becomes false while holding the same
//   state_lock used by cross-core senders. A sender ordered after that clear is
//   a post-handler send and leaves its bit pending for a later final return.
// - The caller's exact IMR is restored on the returning path.
void finish_current_signal_handler(void) {
  unsigned caller_imr = interrupts_disable();
  struct TCB* me = get_current_tcb();
  assert(me != NULL,
    "signal return: current TCB is NULL while completing sigreturn.\n");
  assert(me->in_signal_handler,
    "signal return: sigreturn completion requires an active handler.\n");

  bool terminate = false;
  struct ChildDescriptor* descriptor = me->parent_promise;
  if (descriptor != NULL) {
    clh_lock_acquire(&descriptor->state_lock);
    unsigned eligible = me->pending_signals & ~me->signal_mask;
    unsigned maskable_bits = (1u << MAX_MASKABLE_SIGNAL) - 1;
    terminate = (eligible & ~maskable_bits) != 0;
    if (!terminate) {
      me->in_signal_handler = false;
    }
    clh_lock_release(&descriptor->state_lock);
  } else {
    // The initial process has no parent descriptor and therefore no external
    // signal sender. It still uses the same interrupt-atomic state transition.
    me->in_signal_handler = false;
  }

  if (terminate) {
    stop((unsigned)-1);
  }

  interrupts_restore(caller_imr);
}

// Consume at most one asynchronous signal at a true final kernel-to-user
// boundary.
//
// Preconditions:
// - The current thread's syscall/fault/interrupt continuation has completed;
//   it holds no spinlock, has accepted every wakeup handoff, and is
//   preemptible.
// - The wrapper still owns the saved user register/EPC/EFG frame and will
//   restore it only after this function returns.
// - cr0 is exactly 1, so jump_to_user's one rfe enters user mode.
//
// Postconditions:
// - No eligible signal: the pending bitmap is unchanged.
// - Handled signal: one lowest-numbered pending bit is consumed and the
//   handler has completed through sigreturn before this function returns.
// - Default action or SIGNAL_KILL: stop() publishes exit and this function
//   never returns.
//
// Ordering: an atomic empty-bitmap read can defer a later concurrent send to
// the next final return; otherwise ChildDescriptor.state_lock serializes
// selection and consumption with cross-core senders. The current TCB exclusively
// owns its mask, handler table, and in_signal_handler state under the
// sequentially-consistent memory model.
void process_pending_signals_before_user_return(void) {
  assert(get_cr0() == USER_RETURNABLE_PSR_DEPTH,
    "signal return: final user return requires PSR depth 1.\n");

  // Keep interrupts disabled from pending-bit selection through either
  // handler activation or the no-delivery decision. This closes the interval
  // in which a PIT return could otherwise select a second signal before
  // in_signal_handler becomes visible.
  unsigned caller_imr = interrupts_disable();
  struct PerCore* core = get_per_core();
  struct TCB* me = core->current_thread;

  assert(me != NULL,
    "signal return: current TCB is NULL at final user return.\n");
  assert(me != &core->idle_thread,
    "signal return: idle thread cannot return to user mode.\n");
  assert(me->can_preempt,
    "signal return: final user return reached with preemption disabled.\n");
  assert_always(me->my_node != NULL && !me->my_node->locked,
    "signal return: final user return reached while holding a spinlock.\n");

  struct SignalDelivery delivery = {NULL, -1};
  if (has_unhandled_signal(me, &delivery)) {
    stop((unsigned)-1);
  }

  if (delivery.handler != NULL) {
    /*
     * has_unhandled_signal() ran with the complete IMR cleared. Reinstall the
     * final-return caller's device mask with global delivery still disabled so
     * run_user_signal_handler() can carry those bits through its own atomic
     * activation window and into rfe.
     */
    interrupts_restore(caller_imr & ~GLOBAL_INT_ENABLE);
    run_user_signal_handler(delivery.handler, delivery.signal, 0);
  }

  interrupts_restore(caller_imr);
}

// cleanup and shutdown the system
void kernel_shutdown(void){
  interrupts_disable(); // move from interrupt-based keyboard handling to polling

  // wait for other cores to finish what they are doing
  spin_barrier_sync(&shutdown_barrier);

  // Core 0 will print results and shut down the system, 
  // other cores will wait for this to happen
  if (get_core_id() == 0) {
    ext2_destroy(&fs);
    ps2_destroy();
    mouse_destroy();
    audio_destroy();
    trap_destroy();
    sd_destroy();
    vmem_global_destroy();
    scheduler_destroy();
    physmem_destroy_locks();
    heap_destroy();

    say("| Finished in %d jiffies\n", (int*)&current_jiffies);
    
    physmem_check_leaks();

    if (CONFIG.use_vga){
      say("| Press Q to exit...\n", NULL);

      // Wait for a full 'q' key cycle (make then break).
      // This avoids accidental exit from a stray/glitched make event.
      int saw_q_make = 0;
      while (true) {
        int key = waitkey_raw();

        int is_release = ((key & 0xFF00) != 0);
        key &= 0xFF;

        if (!is_release) {
          saw_q_make = (key == 'q' || key == 'Q');
          continue;
        }

        if (saw_q_make && (key == 'q' || key == 'Q')) break;
        saw_q_make = 0;
      }
    } else {
      say("| Halting...\n", NULL);
    }

    while (true) shutdown();
  } else {
    while (true) pause();
  }
}

// idle thread loop
// calls to block() context switch to here, 
// where we decide which thread to run next and switch to it
void event_loop(void) {
  /* only the idle thread can enter this function */
  while (__atomic_load_n(&bootstrapping) ||
      (__atomic_load_n((int*)&n_active) > 0)) {
    // on each iteration, try to find a thread to switch to

    struct PerCore* core = get_per_core();
    assert_always(core != NULL, "per-core data is NULL.\n");
    if (core->current_thread != &core->idle_thread) {
      int args[2] = {get_core_id(), (int)core->current_thread};
      say("core %d current thread: 0x%X\n", args);
      panic("only idle thread can enter event loop.\n");
    }

    struct TCB* me = core->current_thread;
    struct TCB* next = schedule_next_thread();

    if (next == NULL) {
      // no work to do
      pause();
      continue;
    }

    // The scheduler cannot infer a safe user-return boundary from saved PSR.
    // A just-woken TCB may still be suspended inside a syscall/fault after a
    // semaphore or lock handoff. Resume its kernel continuation unchanged;
    // the final trap/interrupt/exception epilogue processes pending signals
    // only after that continuation has released its resources.
    int was = interrupts_disable();
    bool flush_tlb = vmem_tlb_switch_needs_flush(next);
    context_switch(me, next, nothing, NULL, &core->current_thread, was, true,
      flush_tlb);
  }

  kernel_shutdown();
}

// set up thread context for the first thread on this core (which is now the idle thread)
void bootstrap(void){
  int imr = get_imr();
  assert_always((imr & GLOBAL_INT_ENABLE) == 0,
    "interrupts should be disabled when bootstrapping thread context.\n");

  int me = get_core_id();
  assert_always(me >= 0 && me < MAX_CORES, "bootstrap: core id is outside idle CLH node table.\n");
  struct PerCore* core = get_per_core();
  struct TCB* tcb = &core->idle_thread;

  // Every field not set below is zero. The idle thread never enters user mode,
  // never runs thread_entry(), and is never reaped, so it needs no thread_fun,
  // descriptors, address space, or signal state.
  memset(tcb, 0, sizeof(struct TCB));
  tcb->is_daemon = true;
  tcb->can_preempt = false;
  tcb->core_affinity = me;
  tcb->priority = NORMAL_PRIORITY;
  tcb->psr = 1;
  tcb->stack = (unsigned*)(IDLE_STACKS_TOP - (me * IDLE_STACK_SIZE));

  assert_always(per_core_data[me].idle_clh_node != NULL, "bootstrap: idle CLH node table was not initialized.\n");
  tcb->my_node = per_core_data[me].idle_clh_node;

  core->current_thread = tcb;
}

// voluntarily yield the CPU and re-queue the current thread
void yield(void){
  unsigned was = interrupts_disable();
  struct TCB* tcb = get_current_tcb();
  scheduler_charge_yield(tcb);
  block(was, local_queue_add, (void*)tcb, true);
}

// add a thread to the reaper queue to have its resources freed by the reaper thread
static void reap_tcb(void* tcb){
  struct TCB* terminal = (struct TCB*)tcb;
  assert(terminal != NULL, "thread reap: terminal TCB is NULL.\n");

  /*
   * Preconditions: this callback runs after stop() has disabled preemption,
   * published the child result, revoked ChildDescriptor.child_tcb, and
   * context-switched permanently away from terminal. No other subsystem may
   * manufacture a terminal transition by placing a blocked TCB here.
   *
   * Postcondition: reaper_queue is the sole owner responsible for freeing the
   * TCB, and the reaper thread is awake or about to be. parent_promise == NULL
   * is the locally checkable proof that any child descriptor and wait_child()
   * promise were handled before publication.
   *
   * CPU state: kernel mode on this core's idle thread, as a block()
   * continuation run with interrupts enabled, holding no spinlock on entry.
   * That is thread context: the scheduler wake below may take a ready
   * queue's spin lock, as acquire_or_block_enqueue() does from the same kind
   * of continuation.
   *
   * Ordering (see reaper()): the TCB is appended first, and only then is the
   * parked reaper detached, both under reaper_queue.spinlock. The lock is
   * released before the wake, so it is never held across the scheduler's
   * locks. The terminal TCB is not touched after the append: from then on the
   * reaper may free it.
   */
  assert(terminal->parent_promise == NULL,
    "thread reap: TCB still has a parent descriptor; termination bypassed stop()/exit publication.\n");
  spin_queue_add(&reaper_queue, terminal);
  clh_lock_acquire(&reaper_queue.spinlock);
  struct TCB* parked = queue_remove(&reaper_parked);
  clh_lock_release(&reaper_queue.spinlock);
  if (parked != NULL){
    scheduler_wake_thread(parked);
  }
}

// Block the current thread until a target jiffy count is reached.
//
// Preconditions: kernel mode in a non-idle TCB; jiffies is at most INT_MAX.
// The half-range limit makes modular deadline ordering unambiguous even when
// current_jiffies + jiffies wraps through zero. User trap arguments are checked
// before entering this kernel primitive.
void sleep(unsigned jiffies){
  assert(jiffies <= INT_MAX,
    "sleep: duration exceeds the supported INT_MAX-jiffy horizon.\n");
  unsigned was = interrupts_disable();
  struct TCB* tcb = get_current_tcb();
  struct PerCore* core = get_per_core();
  assert_always(tcb != &core->idle_thread, "sleep: idle thread cannot sleep.\n");
  tcb->wakeup_jiffies = current_jiffies + jiffies;
  int args[2] = {(int)&core->sleep_queue, (int)tcb};
  block(was, sleep_queue_add, (void*)args, true);
}

// Terminate the current thread and place it on the reaper queue.
//
// Preconditions:
// - This runs in kernel mode in the current non-idle TCB's context.
// - The current TCB does not hold a spinlock and must never run again.
//
// Concurrency and CPU state:
// - Preemption remains disabled from before exit publication through the final
//   context switch. Interrupts may still run, but the PIT handler must not put
//   this terminal TCB back on a ready queue between revoking child_tcb and
//   blocking it forever.
// - publish_exit() serializes descriptor and pending-signal state with other
//   cores through ChildDescriptor.state_lock.
//
// Postcondition: this function does not return; the reaper owns current.
void stop(unsigned rc) {
  struct TCB* current = get_current_tcb();

  // Release audio ownership before exit publication, so a parent returning
  // from wait_child() never finds the device still held by this process.
  // audio_release_owner() never blocks, so this is safe on every stop() path,
  // including signal termination with interrupts disabled.
  audio_release_owner(current);

  // There is intentionally no matching preemption_restore(): after terminal
  // state becomes externally visible, this TCB may never be scheduled again.
  preemption_disable();

  assert_always(current != &get_per_core()->idle_thread,
    "idle thread cannot call stop().\n");
  assert(n_active > 0, "no active threads to stop.\n");

  publish_exit(current, rc);

  unsigned was = interrupts_disable();
  block(was, reap_tcb, current, true);

  panic("unreachable code reached in stop().\n");
}

// disable preemption and return whether it was previously enabled or not
bool preemption_disable(void){
  int was = interrupts_disable();
  struct TCB* tcb = get_current_tcb();

  // no-op if threading not initialized yet
  if (tcb == NULL) {
    interrupts_restore(was);
    return false;
  }

  bool prev = tcb->can_preempt;
  tcb->can_preempt = false;
  interrupts_restore(was);
  return prev;
}

// restore preemption to the given value
void preemption_restore(bool was){
  int intrs = interrupts_disable();
  struct TCB* tcb = get_current_tcb();

  // no-op if threading not initialized yet
  if (tcb != NULL) {
    tcb->can_preempt = was;
  }

  interrupts_restore(intrs);
}

// pin a thread to the current core, preventing it from being scheduled on other cores
enum CoreAffinity core_pin(void){
  int was = interrupts_disable();
  unsigned me = get_core_id();
  struct TCB* tcb = get_current_tcb();

  // no-op if threading not initialized yet
  if (tcb == NULL) {
    interrupts_restore(was);
    return ANY_CORE;
  }

  enum CoreAffinity prev = tcb->core_affinity;
  tcb->core_affinity = me;
  interrupts_restore(was);

  return prev;
}

// allow a thread to be scheduled on any core
void core_unpin(enum CoreAffinity prev){
  int was = interrupts_disable();
  struct TCB* tcb = get_current_tcb();

  // no-op if threading not initialized yet
  if (tcb == NULL) {
    interrupts_restore(was);
    return;
  }

  tcb->core_affinity = prev;
  interrupts_restore(was);
}
