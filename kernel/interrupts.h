#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include "constants.h"

#define GLOBAL_INT_ENABLE 0x80000000
#define PIT_INT_ENABLE 0x1
#define PS2_INT_ENABLE 0x2
#define UART_RX_INT_ENABLE 0x4
#define SD_0_INT_ENABLE 0x8
#define VGA_VBLANK_INT_ENABLE 0x10
#define IPI_INT_ENABLE 0x20
#define SD_1_INT_ENABLE 0x40
#define AUDIO_INT_ENABLE 0x80
#define MOUSE_INT_ENABLE 0x100

// The interrupt mask register is control register 3 (docs/ISA.md, "Control
// Registers").
#define CR_IMR 3

// The two operations below are macros over the compiler's __builtin_crmv_write
// (README of Dioptase-C-Compiler, "Privileged builtins"), which reads the
// register with one `crmv` and writes it with the next, in place and without
// a call. Where the returned value is not used only the write is generated.
// Kernel mode only: crmv is a privileged instruction.
//
// An interrupt can arrive between the read and the write, as it could between
// the two instructions of the assembly routines these replace. The value read
// stays valid, because the kernel keeps the mask with the thread. No single
// instruction does that: taking the interrupt clears the top bit of IMR and
// `rfe` enables interrupts again (docs/ISA.md), the handlers leave the other
// bits as they found them, and if a handler switches threads,
// context_switch() saves the mask in the TCB and restores it on whichever
// core the thread resumes.
//
// To the optimizer each is a barrier like a call: nothing known about shared
// memory is carried from one side to the other, so a read that follows
// interrupts_disable() in the source also follows it in the generated code.

// disables interrupts and returns previous imr value
#define interrupts_disable() __builtin_crmv_write(CR_IMR, 0)

// restores imr to prev, returns value that was in imr
#define interrupts_restore(prev) __builtin_crmv_write(CR_IMR, prev)

#endif // INTERRUPTS_H
