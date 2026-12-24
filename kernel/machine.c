#include "machine.h"
#include "pit.h"
#include "print.h"
#include "debug.h"

// Put this core to sleep if it is safe to do so, otherwise just return
void pause(void){
  unsigned imr = get_imr();

  // ASSUMPTION: if an interrupt happens here, it correctly restores imr
  // otherwise we could end up sleeping when it is not safe to do so

  // require global interrupt enable bit, and timer interrupt enabled,
  // and current_jiffies > 0 so we know the pit has been initialized
  if ((imr & 0x80000000) != 0 && (imr & 1) != 0 && current_jiffies != 0){ 
    mode_sleep();
  } // otherwise, just return
}

// Invalidate the TLB entry for the given virtual address in the address
// space of pid, which need not be the one this core is in.
//
// A TLB entry is found by cr1 together with the address (docs/ISA.md, "Tlb
// reads/writes/clear"), so cr1 is set to pid for the one tlbi and then set
// back, as in the assembly routine this replaces.
//
// This is a function, where its neighbours in machine.h are macros, so that
// both arguments are complete before cr1 changes: the caller evaluates them
// in its own address space and passes the values. In a macro an argument
// that reads memory above the first 128 MiB, which kernel mode reaches
// through the TLB (docs/ISA.md), would be read after the first write of cr1
// and so through the other process's mappings.
//
// Between the two writes of cr1 this function uses registers and, in a build
// without -opt, its own stack frame. Kernel stacks lie in physical memory
// (docs/kernel_mem_map.md), which kernel mode reaches without the TLB, so
// they do not depend on cr1.
//
// Preconditions: kernel mode, because crmv and tlbi are privileged.
// Interrupts are disabled on this core: a TLB miss between the two writes
// would be handled for pid, and a context switch would save pid in this
// thread's TCB as its own.
// Postconditions: cr1 holds what it held on entry. This core's TLB has no
// entry for vaddr's page under pid; the TLBs of the other cores are
// untouched.
// Nothing calls it at present.
void tlb_invalidate_other(unsigned pid, void* vaddr){
  unsigned saved_pid = set_pid(pid);
  tlb_invalidate(vaddr);
  set_pid(saved_pid);
}

// Wake up the core with the given core_num (0 - 3) by sending an IPI
//
// `ipi n` encodes its target core in the instruction (docs/ISA.md,
// "Inter-processor interrupts"), so there is one instruction for each core
// and core_num selects among them.
//
// Preconditions: kernel mode, because ipi is privileged. Safe in any
// interrupt state and with any number of cores running: the instruction
// writes no register of this core and only sets the IPI bit in the target
// core's ISR. Naming a core the machine does not have (cores 2 and 3 of a
// two-core run) has no effect (docs/ISA.md).
// Postcondition: the IPI is pending on the target core or already taken.
// Nothing here waits for the target to act on it.
// A core_num outside 0 - 3 is a caller bug: the number is printed and the
// kernel panics, where the assembly routine this replaces halted with 0xEEEE
// in r1. The number goes out over raw UART, as assert_failed() prints, so that
// the report does not depend on the console lock.
void wakeup_core(int core_num){
  switch (core_num){
    case 0:
      __builtin_ipi(0);
      return;
    case 1:
      __builtin_ipi(1);
      return;
    case 2:
      __builtin_ipi(2);
      return;
    case 3:
      __builtin_ipi(3);
      return;
    default:
      puts_uart("| machine: wakeup_core: cannot send an IPI to core ");
      print_signed_uart(core_num);
      puts_uart("; `ipi n` addresses cores 0 to 3\n");
      panic("wakeup_core: core number is outside 0 - 3.\n");
  }
}
