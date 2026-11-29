#include "scheduler.h"
#include "threads.h"
#include "print.h"
#include "debug.h"
#include "queue.h"
#include "per_core.h"
#include "atomic.h"
#include "TCB.h"
#include "machine.h"
#include "interrupts.h"
#include "config.h"

#define GLOBAL_CHECK_INTERVAL 2 // check shared runnable work on every other scheduling pass so one hot local queue cannot hide runnable peers on other cores
#define MIN_LOCAL_RUNNABLE_THREADS 1 // a core only needs one admitted peer before it can keep filling opportunistically from the shared bucketed queues
#define MAX_GLOBAL_ADMISSIONS_PER_PASS 1 // one admission per pass avoids one core vacuuming a whole weighted batch before other cores can participate

// The ratios of these weights determine the relative frequency with which threads
// of different priorities are scheduled. For example, with the default weights
// of 4:2:1, high priority threads are scheduled approximately four times as
// often as low priority threads, and twice as often as mid priority threads.
#define HIGH_PRIORITY_WEIGHT 4 
#define MID_PRIORITY_WEIGHT 2
#define LOW_PRIORITY_WEIGHT 1

unsigned TIME_QUANTUM[MLFQ_LEVELS] = {2, 4, 8};
unsigned MLFQ_BOOST_INTERVAL = 256; // boost queued work often enough to avoid indefinite starvation without constantly resetting CPU-bound threads

unsigned REBALANCE_INTERVAL = 512; // rebalance often enough that per-core priority/MLFQ skew does not persist for long on 4-core runs
#define MAX_REBALANCE_PERCENT 130 // rebalance if we have >130% of our ideal number of threads
#define MIN_REBALANCE_PERCENT 70 // rebalance if we have <70% of our ideal number of threads

static int global_admission_iters;

#define PRIORITY_SLOTS (HIGH_PRIORITY_WEIGHT + MID_PRIORITY_WEIGHT + LOW_PRIORITY_WEIGHT)

// Order in which priorities are tried for one scheduling slot, indexed by the
// slot's class: HIGH slots prefer high priority, MID slots normal, LOW slots
// low. Each order still falls back to every other priority so no slot idles
// while any work is runnable.
static enum ThreadPriority PRIORITY_ORDER[PRIORITY_LEVELS][PRIORITY_LEVELS] = {
  {HIGH_PRIORITY, NORMAL_PRIORITY, LOW_PRIORITY},
  {NORMAL_PRIORITY, HIGH_PRIORITY, LOW_PRIORITY},
  {LOW_PRIORITY, NORMAL_PRIORITY, HIGH_PRIORITY},
};

// Return the priority try-order for scheduling slot `slot` (any value; it is
// reduced modulo PRIORITY_SLOTS). The weights set how many of every
// PRIORITY_SLOTS consecutive slots prefer each priority.
static enum ThreadPriority* scheduler_priority_order(unsigned slot) {
  slot = slot % PRIORITY_SLOTS;
  if (slot < HIGH_PRIORITY_WEIGHT) return PRIORITY_ORDER[0];
  if (slot < HIGH_PRIORITY_WEIGHT + MID_PRIORITY_WEIGHT) return PRIORITY_ORDER[1];
  return PRIORITY_ORDER[2];
}

// Hand every TCB on a detached `next`-linked list to fn, clearing each link
// first so fn may enqueue the TCB elsewhere. fn takes void* (a TCB pointer)
// to match the kernel's other TCB callbacks such as block() continuations.
static void for_each_detached(struct TCB* list, void (*fn)(void*)) {
  while (list != NULL) {
    struct TCB* next = list->next;
    list->next = NULL;
    fn(list);
    list = next;
  }
}

// initialize scheduler structures; should only be called by threads_init
void scheduler_init(void){
  spin_queue_init(&reaper_queue);

  // init global ready queues
  for (int priority = LOW_PRIORITY; priority <= HIGH_PRIORITY; priority++) {
    for (int level = LEVEL_ZERO; level <= LEVEL_TWO; level++) {
      spin_queue_init(&global_ready_queue[priority][level]);
    }
  }

  // init per-core ready queues
  for (int i = 0; i < MAX_CORES; i++) {
    for (int j = 0; j < PRIORITY_LEVELS; j++) {
      for (int k = 0; k < MLFQ_LEVELS; k++) {
        queue_init(&per_core_data[i].ready_queue[j][k]);
      }
    }
    queue_init(&per_core_data[i].deferred_interrupt_wake_queue);
    sleep_queue_init(&per_core_data[i].sleep_queue);
    spin_queue_init(&per_core_data[i].pinned_queue);

    per_core_data[i].scheduler_iters = 0;
    per_core_data[i].mlfq_boost_pending = false;
    per_core_data[i].rebalance_pending = false;
  }

  global_admission_iters = 0;
}

// Validate one TCB detached from a scheduler queue during globally quiescent
// shutdown.
//
// Normal TCBs keep n_active nonzero until the reaper has freed them, so every
// residual scheduler entry after all idle cores reach the shutdown barrier
// must be a daemon() thread, whose storage is intentionally never freed.
static void scheduler_check_detached_daemon(void* arg){
  struct TCB* tcb = (struct TCB*)arg;
  if (!tcb->is_daemon){
    int args[2] = {(int)tcb, (int)tcb->pid};
    say("| scheduler shutdown rejected queued non-daemon tcb=0x%X pid=%d\n",
      args);
    panic("scheduler_destroy: normal TCB remained runnable after n_active reached zero.\n");
  }
}

// To be called only from kernel_shutdown after every core has disabled
// interrupts and crossed shutdown_barrier. No scheduler producer or consumer
// can run concurrently; core 0 may therefore drain the single-owner queues of
// other cores as well as the locked shared queues.
void scheduler_destroy(void){
  // n_active reaches zero only after reaper_queue ownership has been consumed.
  // Keep this queue strict: a residual terminal TCB indicates a lifecycle bug,
  // not an allowed daemon shutdown state.
  spin_queue_destroy(&reaper_queue);

  for (int priority = LOW_PRIORITY; priority <= HIGH_PRIORITY; priority++) {
    for (int level = LEVEL_ZERO; level <= LEVEL_TWO; level++) {
      for_each_detached(
        spin_queue_remove_all(&global_ready_queue[priority][level]),
        scheduler_check_detached_daemon);
      spin_queue_destroy(&global_ready_queue[priority][level]);
    }
  }

  for (int i = 0; i < MAX_CORES; i++) {
    for (int priority = LOW_PRIORITY; priority <= HIGH_PRIORITY; priority++) {
      for (int level = LEVEL_ZERO; level <= LEVEL_TWO; level++) {
        for_each_detached(
          queue_remove_all(&per_core_data[i].ready_queue[priority][level]),
          scheduler_check_detached_daemon);
      }
    }

    for_each_detached(
      queue_remove_all(&per_core_data[i].deferred_interrupt_wake_queue),
      scheduler_check_detached_daemon);
    for_each_detached(
      sleep_queue_remove_all(&per_core_data[i].sleep_queue),
      scheduler_check_detached_daemon);
    for_each_detached(
      spin_queue_remove_all(&per_core_data[i].pinned_queue),
      scheduler_check_detached_daemon);
    spin_queue_destroy(&per_core_data[i].pinned_queue);
  }
}

// Add one ANY_CORE thread to the shared ready buckets that mirror the per-core
// local ready queues
static void global_bucket_add(struct TCB* thread) {
  assert(thread != NULL, "scheduler: global bucket add got NULL thread.\n");
  assert(thread->core_affinity == ANY_CORE,
    "scheduler: pinned thread cannot enter global ready buckets.\n");
  spin_queue_add(&global_ready_queue[thread->priority][thread->mlfq_level], thread);
}

// Remove one thread from an exact shared ready bucket.
static struct TCB* global_bucket_remove(enum ThreadPriority priority,
                                        enum MLFQ_LEVEL level) {
  return spin_queue_remove(&global_ready_queue[priority][level]);
}

// add a thread to the global ready queues, or if it's pinned, to its core's pinned queue
void global_queue_add(void* tcb){
  struct TCB* thread = (struct TCB*)tcb;

  if (thread->core_affinity == ANY_CORE) {
    global_bucket_add(thread);
    return;
  }

  // If the thread is pinned to a specific core, add it to that core's pinned queue
  // The idle thread on that core will move it to the ready queue
  struct PerCore* target_core = &per_core_data[thread->core_affinity];
  spin_queue_add(&target_core->pinned_queue, thread);
}

// Remove a thread from the global ready queues according to the admission policy
struct TCB* global_queue_remove(void){
  // Try priorities in this admission slot's preferred order. Within each
  // priority, check MLFQ levels from LEVEL_ZERO to LEVEL_TWO.
  enum ThreadPriority* order =
    scheduler_priority_order(__atomic_fetch_add(&global_admission_iters, 1));

  for (int i = 0; i < PRIORITY_LEVELS; i++) {
    for (int level = LEVEL_ZERO; level <= LEVEL_TWO; level++) {
      struct TCB* tcb = global_bucket_remove(order[i], level);
      if (tcb != NULL) return tcb;
    }
  }

  return NULL;
}

// add a thread to the core-local ready queue
void local_queue_add(void* tcb){
  struct TCB* thread = (struct TCB*)tcb;
  int was = interrupts_disable();
  // leave interrupts disabled around queue_add to avoid re-entrancy issues
  queue_add(&get_per_core()->ready_queue[thread->priority][thread->mlfq_level], thread);
  interrupts_restore(was);
}

// Count the runnable threads already admitted to this core's local ready queues.
// schedule_next_thread() uses this to decide when the local queue set is too small
// and should pull more work from the global admission queue.
// Called in kernel mode by this core's non-migrating idle thread. Individual
// size reads remain sequentially consistent; their sum is a scheduling hint,
// not an atomic snapshot. Queue ownership and interrupt state are unchanged.
//
// The buckets are walked with pointers rather than indexed as
// [priority][level]: sizeof(struct Queue) is not a power of two, so indexing
// would cost a multiply per bucket where stepping a pointer is one add, and
// this runs on every scheduling pass. Rows and their buckets are walked separately so every
// pointer stays within its own C array.
static unsigned local_ready_queue_size(struct PerCore* core) {
  unsigned total = 0;
  struct Queue (*row)[MLFQ_LEVELS] = core->ready_queue;
  struct Queue (*rows_end)[MLFQ_LEVELS] = row + PRIORITY_LEVELS;
  for (; row != rows_end; ++row) {
    struct Queue* bucket = *row;
    struct Queue* end = bucket + MLFQ_LEVELS;
    for (; bucket != end; ++bucket) {
      total += __atomic_load_n(&bucket->size);
    }
  }
  return total;
}

// Read the current size of one local ready bucket on the given core
static unsigned local_bucket_size(struct PerCore* core,
                                  enum ThreadPriority priority,
                                  enum MLFQ_LEVEL level) {
  return __atomic_load_n(&core->ready_queue[priority][level].size);
}

// Count the threads waiting in one shared global bucket
static unsigned global_bucket_size(enum ThreadPriority priority,
                                   enum MLFQ_LEVEL level) {
  return spin_queue_size(&global_ready_queue[priority][level]);
}

// Count all ready threads currently present in one (priority, level) bucket
// across every core-local ready queue plus the shared global ready queues
static unsigned total_ready_bucket_size(enum ThreadPriority priority,
                                        enum MLFQ_LEVEL level) {
  unsigned total = global_bucket_size(priority, level);

  for (int core_id = 0; core_id < CONFIG.num_cores; core_id++) {
    total += local_bucket_size(&per_core_data[core_id], priority, level);
  }

  return total;
}

// Move one globally queued thread into this core's runnable MLFQ queues
static bool admit_one_global_thread(void) {
  struct TCB* thread = global_queue_remove();
  if (thread == NULL) return false;

  assert(thread->core_affinity == ANY_CORE,
    "scheduler: pinned thread reached global ready queue.\n");
  local_queue_add(thread);
  return true;
}

// Pull a bounded amount of work from the global admission queue into this core's
// local MLFQ queues
static void admit_global_work(struct PerCore* core) {
  unsigned local_size = local_ready_queue_size(core);
  unsigned budget = 0;
  bool periodic_check = ((core->scheduler_iters % GLOBAL_CHECK_INTERVAL) == 0);

  if (local_size < MIN_LOCAL_RUNNABLE_THREADS) {
    budget = MIN_LOCAL_RUNNABLE_THREADS - local_size;
  } else if (periodic_check) {
    budget = 1;
  }

  if (budget > MAX_GLOBAL_ADMISSIONS_PER_PASS) {
    budget = MAX_GLOBAL_ADMISSIONS_PER_PASS;
  }

  while (budget > 0) {
    if (!admit_one_global_thread()) break;
    budget--;
  }
}

// Charge one unit of the current MLFQ level's budget to a voluntary yield
void scheduler_charge_yield(struct TCB* tcb) {
  assert(tcb != NULL, "scheduler_charge_yield: tcb is NULL.\n");

  if (tcb->remaining_quantum > 0) {
    tcb->remaining_quantum--;
  }

  if (tcb->remaining_quantum <= 0) {
    if (tcb->mlfq_level < LEVEL_TWO) {
      tcb->mlfq_level++;
    }
    tcb->remaining_quantum = TIME_QUANTUM[tcb->mlfq_level];
  }
}

// Return one blocked thread to the runnable set while preserving its declared
// core affinity
void scheduler_wake_thread(struct TCB* tcb) {
  assert(tcb != NULL, "scheduler_wake_thread: tcb is NULL.\n");

  if (tcb->core_affinity == get_core_id()) {
    local_queue_add(tcb);
    return;
  }

  global_queue_add(tcb);
}

// void* adapter so scheduler_wake_thread() can be used as a list callback.
static void scheduler_wake_thread_any(void* tcb) {
  scheduler_wake_thread((struct TCB*)tcb);
}

// Interrupt-safe wakeup path for device ISRs: append the TCB in O(1), without a
// spin lock, to this core's deferred queue. schedule_next_thread() later hands
// it to scheduler_wake_thread() from the idle thread, outside interrupt context.
void scheduler_wake_thread_from_interrupt(struct TCB* tcb) {
  assert(tcb != NULL, "scheduler_wake_thread_from_interrupt: tcb is NULL.\n");

  queue_add(&get_per_core()->deferred_interrupt_wake_queue, tcb);
}

// Remove from the highest nonempty MLFQ level first, preserving FIFO per level.
// Kernel callers own this core's local queues and keep interrupts disabled
// through removal, preventing reentrant mutation. The returned TCB is detached
// from its queue; other levels and CPU state are unchanged. The levels are
// walked with a pointer for the same reason as local_ready_queue_size().
static struct TCB* mlfq_remove(struct Queue* mlfq) {
  struct Queue* end = mlfq + MLFQ_LEVELS;
  for (struct Queue* level = mlfq; level != end; ++level) {
    struct TCB* tcb = queue_remove(level);
    if (tcb != NULL) return tcb;
  }
  return NULL;
}

// Remove a thread from the core-local ready queues, preferring the priority
// selected by this core's current scheduling slot and falling back to the
// others so local work is never skipped.
struct TCB* local_queue_remove(void){
  int was = interrupts_disable();
  struct PerCore* per_core = get_per_core();
  enum ThreadPriority* order = scheduler_priority_order(per_core->scheduler_iters);

  struct TCB* tcb = NULL;
  for (int i = 0; i < PRIORITY_LEVELS && tcb == NULL; i++) {
    tcb = mlfq_remove(per_core->ready_queue[order[i]]);
  }

  interrupts_restore(was);
  return tcb;
}

// Remove a thread from the current core's local ready queues after first admitting
// any needed global work into those local queues. Caller must be the current core's idle thread
static struct TCB* local_or_global_queue_remove(void){
  struct PerCore* core = get_per_core();
  admit_global_work(core);
  return local_queue_remove();
}

// Boost all threads to the highest MLFQ level
// Only to be called by schedule_next_thread()
static void mlfq_boost(void){
  struct PerCore* core = get_per_core();
  for (int i = LOW_PRIORITY; i <= HIGH_PRIORITY; i++) {
    for (int k = LEVEL_ONE; k <= LEVEL_TWO; k++) {
      // empty higher-level queues and put contents in level 0

      // local queue boost
      struct TCB* tcb = queue_remove(&core->ready_queue[i][k]);
      while (tcb != NULL) {
        tcb->mlfq_level = LEVEL_ZERO;
        tcb->remaining_quantum = TIME_QUANTUM[tcb->mlfq_level];
        local_queue_add(tcb);
        tcb = queue_remove(&core->ready_queue[i][k]);
      }

      // shared-global bucket boost
      if (get_core_id() == 0){
        // only core 0 boosts shared-global buckets
        tcb = global_bucket_remove(i, k);
        while (tcb != NULL) {
          tcb->mlfq_level = LEVEL_ZERO;
          tcb->remaining_quantum = TIME_QUANTUM[tcb->mlfq_level];
          global_bucket_add(tcb);
          tcb = global_bucket_remove(i, k);
        }
      }
    }
  }
}

// Move up to to_move threads from one local bucket back to the matching
// shared-global bucket
static void move_local_bucket_to_global(struct PerCore* core,
                                        enum ThreadPriority priority,
                                        enum MLFQ_LEVEL level,
                                        unsigned to_move) {
  int was = interrupts_disable();
  unsigned scan_budget = local_bucket_size(core, priority, level);

  while (to_move > 0 && scan_budget > 0) {
    struct TCB* tcb = queue_remove(&core->ready_queue[priority][level]);
    if (tcb == NULL) break;

    if (tcb->core_affinity != ANY_CORE) {
      queue_add(&core->ready_queue[priority][level], tcb);
    } else {
      global_bucket_add(tcb);
      to_move--;
    }

    scan_budget--;
  }

  interrupts_restore(was);
}

// Move up to to_move threads from one exact shared-global bucket into the
// matching local ready bucket on this core
static void move_global_bucket_to_local(struct PerCore* core,
                                        enum ThreadPriority priority,
                                        enum MLFQ_LEVEL level,
                                        unsigned to_move) {
  while (to_move > 0) {
    struct TCB* tcb = global_bucket_remove(priority, level);
    if (tcb == NULL) break;

    int was = interrupts_disable();
    queue_add(&core->ready_queue[priority][level], tcb);
    interrupts_restore(was);
    to_move--;
  }
}

// Attempt to rebalance the number of threads between the local and global queues
// bucket-by-bucket, preserving both priority class and MLFQ level
// Only to be called by schedule_next_thread()
static void rebalance_queues(void){
  struct PerCore* core = get_per_core();

  for (int priority = LOW_PRIORITY; priority <= HIGH_PRIORITY; priority++) {
    for (int level = LEVEL_ZERO; level <= LEVEL_TWO; level++) {
      unsigned total_bucket = total_ready_bucket_size(priority, level);
      if (total_bucket == 0) continue;

      unsigned ideal = (total_bucket + CONFIG.num_cores - 1) / CONFIG.num_cores;
      unsigned local_bucket = local_bucket_size(core, priority, level);

      if (local_bucket * 100 > ideal * MAX_REBALANCE_PERCENT) {
        move_local_bucket_to_global(core, priority, level, local_bucket - ideal);
      } else if (local_bucket * 100 < ideal * MIN_REBALANCE_PERCENT) {
        move_global_bucket_to_local(core, priority, level, ideal - local_bucket);
      }
    }
  }
}

// Choose the next thread to run on this core, or return NULL to stay idle
// We are running in the idle thread, so we cannot do any operation that may block
// (this implies no heap allocations)
struct TCB* schedule_next_thread(void){
  struct PerCore* core = get_per_core();
  unsigned was = interrupts_disable();
  struct TCB* deferred = queue_remove_all(&core->deferred_interrupt_wake_queue);
  interrupts_restore(was);

  for_each_detached(deferred, scheduler_wake_thread_any);

  // check sleep queue for threads that need to be woken up
  struct TCB* wakeup = sleep_queue_remove(&core->sleep_queue);
  while (wakeup != NULL) {
    scheduler_wake_thread(wakeup);
    wakeup = sleep_queue_remove(&core->sleep_queue);
  }

  // empty pinned queue into local ready queue
  for_each_detached(spin_queue_remove_all(&core->pinned_queue),
    local_queue_add);

  if (core->rebalance_pending) {
    rebalance_queues();
    __atomic_store_n((int*)&core->rebalance_pending, false);
  }

  if (core->mlfq_boost_pending) {
    mlfq_boost();
    __atomic_store_n((int*)&core->mlfq_boost_pending, false);
  }

  struct TCB* next = local_or_global_queue_remove();

  core->scheduler_iters++;

  return next;
}

// Set the current thread's static priority. The running thread is in no
// ready queue, so the new priority takes effect when it is next enqueued.
void set_priority(enum ThreadPriority priority){
  int was = interrupts_disable();
  struct TCB* current = get_current_tcb();
  if (current != NULL) {
    current->priority = priority;
  }
  interrupts_restore(was);
}
