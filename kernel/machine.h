#ifndef MACHINE_H
#define MACHINE_H

#include "constants.h"
#include "TCB.h"
#include "interrupts.h"

// Every operation in this header except pause(), tlb_invalidate_other() and
// wakeup_core() is a macro over one of the compiler's privileged builtins
// (README of Dioptase-C-Compiler, "Privileged builtins"): the instruction is
// generated where the operation is written, without a call. They are for
// kernel mode only, because the instructions are privileged.
//
// To the optimizer each is a barrier like a call: nothing known about shared
// memory is carried across one, and two reads of a register are two
// instructions. Each macro evaluates its arguments once. A macro does not
// check an argument's type as a prototype would, so the types the assembly
// routines had are given in the comments where the builtin does not enforce
// them.

// Control registers by number (docs/ISA.md, "Control Registers"), as
// __builtin_crmv_read and __builtin_crmv_write take them. interrupts.h names
// cr3, the interrupt mask.
#define CR_PSR 0   // kernel-mode nesting depth; 0 in user mode
#define CR_PID 1   // process ID that tags this core's TLB entries
#define CR_ISR 2   // pending interrupts; read-only, cleared with eoi
#define CR_EPC 4   // program counter saved by the last trap
#define CR_EFG 6   // flags saved by the last trap
#define CR_TLBA 7  // address of the last TLB miss
#define CR_CID 9   // number of this core; read-only

// Permanantly halt this core
// in the emulator, and core running this will end the emulation
#define shutdown() __builtin_mode_halt()

// Put this core to sleep until an interrupt wakes it up
// Ensure interrupts are enabled before sleeping, or the core may never wake up
#define mode_sleep() __builtin_mode_sleep()

// Put this core to sleep if it is safe to do so, otherwise just return
void pause(void);

// return the core's id (0 - 3)
// read from the cores cr9 register, which is read-only
#define get_core_id() __builtin_crmv_read(CR_CID)

// return the core's cr0 value, which determines whether we're in user mode or kernel mode
// 0 = user mode, nonzero = kernel mode
// cr0 is a counter that is incremented on traps/exceptions/interrupts, and decremented when they exit
#define get_cr0() __builtin_crmv_read(CR_PSR)

// get the core's current process id (cr1)
// The result is an unsigned*, as the function was declared: the kernel uses
// the address of a process's page directory as its pid.
#define get_pid() ((unsigned*)__builtin_crmv_read(CR_PID))

// set the core's current process id (cr1), return the old pid
// One instruction reads the old pid and the next writes val (an unsigned);
// where the result is not used only the write is generated.
#define set_pid(val) __builtin_crmv_write(CR_PID, val)

// Return the core's interrupt status register (cr2) value
#define get_isr() __builtin_crmv_read(CR_ISR)

// Return the current interrupt mask register (cr3) value
#define get_imr() __builtin_crmv_read(CR_IMR)

// Return the exception program counter (cr4) value
#define get_epc() __builtin_crmv_read(CR_EPC)

// Return the exception flags (cr6) value
#define get_efg() __builtin_crmv_read(CR_EFG)

// Read or replace architectural r31 while in kernel mode. Normal kernel
// instructions alias r31 to KSP; crmv deliberately bypasses that alias so
// signal delivery can preserve the suspended user stack pointer.
#define get_user_sp() __builtin_crmv_read_r31()
#define set_user_sp(value) __builtin_crmv_write_r31(value)

// Return the TLB miss address register (cr7) value
#define get_tlb_addr() __builtin_crmv_read(CR_TLBA)

// Read the TLB entry for the given virtual address under the current pid
// The result is the entry as tlb_write() takes it, not an address: the
// physical page in bits 26 to 12 and the permission flags below it
// (docs/ISA.md, "TLB Structure"). A caller that wants the address of the
// physical page masks the flags off.
// returns 0 if there is no TLB entry for the given virtual address
// vaddr is a void*.
#define tlb_read(vaddr) __builtin_tlbr((unsigned)(vaddr))

// Write a TLB entry for the given virtual address to physical address mapping, 
// with the given permissions
// vaddr, the virtual address, comes first. entry is the physical page with
// its permission bits (docs/ISA.md, "TLB Structure"). Both are unsigned. The
// builtin takes them the other way round, as `tlbw rA, rB` does.
#define tlb_write(vaddr, entry) __builtin_tlbw(entry, vaddr)

// Invalidate the TLB entry for the given virtual address
// vaddr is a void*.
#define tlb_invalidate(vaddr) __builtin_tlbi((unsigned)(vaddr))

// Invalidate the TLB entry for the given virtual address
// in the address space of pid, which need not be the current one: cr1 is
// switched to pid for the one tlbi and then back.
// A function in machine.c and not a macro: both arguments are evaluated
// before cr1 changes, so an argument that reads mapped memory still reads it
// in the caller's address space.
// Precondition: interrupts are disabled. Between the two writes of cr1 a TLB
// miss or a context switch would take pid for this thread's own.
// Nothing calls it at present.
void tlb_invalidate_other(unsigned pid, void* vaddr);

// invalidate all tlb entries on this core
#define tlb_flush() __builtin_tlbc()

// Wake up the core with the given core_num (0 - 3) by sending an IPI
void wakeup_core(int core_num);

#endif // MACHINE_H
