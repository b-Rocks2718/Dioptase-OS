/*
 * tlb_invalidate_other() (kernel/machine.c) drops the TLB entry of an address
 * in another address space and leaves the caller's address space alone.
 *
 * Validates:
 * 1. Both arguments are evaluated before cr1 changes: an address argument
 *    that reads cr1 sees the caller's pid. A macro like its neighbours in
 *    machine.h would set cr1 first: the same argument would see the other
 *    pid, and one that read mapped memory would read it through the wrong
 *    mappings.
 * 2. The entry under the other pid is gone, and the entry for the same
 *    address under the caller's pid is still there.
 * 3. cr1 holds the caller's pid again afterwards.
 *
 * How: one virtual address gets a TLB entry under each of two made-up pids.
 * Nothing is read or written through either entry: tlb_write(), tlb_read()
 * and tlb_invalidate() only look entries up, and this code and its stack are
 * in physical memory, which kernel mode reaches without the TLB.
 *
 * CPU state: kernel mode. Interrupts are disabled from before cr1 first
 * changes until it holds the thread's real pid again and both entries are
 * removed. In that stretch the thread is not preempted and does not block,
 * so every step uses the cr1 and the TLB of one core, no TLB miss handler and
 * no context switch runs with a made-up pid in cr1, and no made-up entry
 * outlives the check. The results are judged, and printed, only after
 * interrupts are back on.
 */

#include "../kernel/machine.h"
#include "../kernel/interrupts.h"
#include "../kernel/print.h"
#include "../kernel/debug.h"

// A user-space address that nothing maps in this test.
#define TEST_VADDR 0x80000000

// Two pids no address space has: a pid is the address of a page directory,
// and these lie in the interrupt vector table.
#define PID_HERE 0x100
#define PID_OTHER 0x200

// The pid cr1 held while the address argument was evaluated.
static unsigned pid_seen_by_argument;

// Report a failed check with what was seen and stop the kernel.
static void fail(char* check, unsigned got, unsigned expected) {
  int args[3] = {(int)check, (int)got, (int)expected};
  say("***tlb_invalidate_other FAIL %s: got 0x%X expected 0x%X\n", args);
  panic("tlb_invalidate_other: check failed\n");
}

// The address argument of the call under test: it notes the pid it is
// evaluated under and passes the address on.
static void* address_noting_pid(void* vaddr) {
  pid_seen_by_argument = (unsigned)get_pid();
  return vaddr;
}

void kernel_main(void) {
  say("***tlb_invalidate_other test start\n", NULL);

  void* vaddr = (void*)TEST_VADDR;

  unsigned was = interrupts_disable();
  unsigned real_pid = set_pid(PID_OTHER);
  // physical pages 0x101 and 0x102, readable and writable
  tlb_write(TEST_VADDR, 0x102003);
  unsigned other_before = tlb_read(vaddr);
  set_pid(PID_HERE);
  tlb_write(TEST_VADDR, 0x101003);
  unsigned here_before = tlb_read(vaddr);

  tlb_invalidate_other(PID_OTHER, address_noting_pid(vaddr));

  unsigned pid_after = (unsigned)get_pid();
  unsigned here_after = tlb_read(vaddr);
  set_pid(PID_OTHER);
  unsigned other_after = tlb_read(vaddr);

  // Leave the TLB and cr1 as they were found.
  tlb_invalidate(vaddr);
  set_pid(PID_HERE);
  tlb_invalidate(vaddr);
  set_pid(real_pid);
  interrupts_restore(was);

  // Without these two the checks after them would prove nothing.
  if (other_before != 0x102003) fail("entry written under the other pid", other_before, 0x102003);
  if (here_before != 0x101003) fail("entry written under this pid", here_before, 0x101003);

  if (pid_seen_by_argument != PID_HERE) {
    fail("pid while the address argument was evaluated", pid_seen_by_argument, PID_HERE);
  }
  if (other_after != 0) fail("entry under the other pid afterwards", other_after, 0);
  if (here_after != 0x101003) fail("entry under this pid afterwards", here_after, 0x101003);
  if (pid_after != PID_HERE) fail("pid afterwards", pid_after, PID_HERE);

  say("***tlb_invalidate_other test complete\n", NULL);
}
