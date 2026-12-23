# Kernel Design

## Initialization

Boot starts in `kernel/init.s`, core 0 initializes global subsystems, secondary
cores are woken with a boot IPI, and every core enters the idle-thread scheduler
loop after the start barrier.

See `kernel_init.md` for more details.

## Machine Access

`kernel/machine.h` and `kernel/interrupts.h` give C code the privileged
instructions: the control registers (`get_core_id`, `get_cr0`, `get_pid`,
`set_pid`, `get_isr`, `get_imr`, `get_epc`, `get_efg`, `get_tlb_addr`,
`interrupts_disable`, `interrupts_restore`), r31 as the interrupted code left
it (`get_user_sp`, `set_user_sp`), the TLB (`tlb_read`, `tlb_write`,
`tlb_invalidate`, `tlb_flush`), and `mode_sleep` and `shutdown`. Each is a
macro over a builtin of the compiler (README of Dioptase-C-Compiler,
"Privileged builtins"), so the instruction is generated where the operation
is written and there is no call.

Two more are functions in `kernel/machine.c`. `wakeup_core` is one because
`ipi n` encodes its core in the instruction and the core is only known at
run time. `tlb_invalidate_other`, which drops a TLB entry of another address
space, is one because it changes cr1 for one instruction and its arguments
have to be evaluated before that (`tests/tlb_invalidate_other.c`).

The compiler treats each of these as a barrier, like the call it replaced.
Nothing it knows about shared memory is carried across one, none is moved,
and two reads of a register stay two instructions. The only one it removes
is a read whose value is not used. Code can therefore be written around
`interrupts_disable()` the way it is written around a lock.

## Threading

Structure:
- Allocates a fixed size stack per thread
- Per-core and global ready queues with load-balancing
- Kernel can set threads as `HIGH_PRIORITY`, `NORMAL_PRIORITY`, and `LOW_PRIORITY`. Within each priority, MLFQ is used to schedule threads
- Preemptive, timer isr context switches to idle threads, idle thread cannot be preempted and finds next ready thread to switch to

See `threading.md` and `scheduling.md` for more details.

Supported Sync Primatives:
- enable/disable interrupts
- enable/disable preemption
- core pinning
- spinlock (disables interrupts on acquire, restores on release)
- preemption spinlock (disables preemption on acquire, restores on release)
- blocking lock
- semaphore
- promise
- bounded buffer
- blocking ringbuf
- blocking queue
- rwlock
- barrier
- gate (implements wait(), signal(), and reset(); signal unblocks waiters, and calls to wait() after signal will not block)
- event (like gate, except it does not remain open after call to signal(). Therefore does not need a reset() method)

See `sync.md` for more details.

## Heap
Global heap shared by all cores. Small allocations use slab caches with
per-core free lists, and larger allocations use whole order-based `physmem`
blocks.

See `heap.md` for more details.

## File System
ext2 rev 0

Supported:
- Read files, directories, and symlinks
- create new files, directories, and symlinks
- write to files
- rename files/directories/symlinks
- delete files and symlinks, and delete empty directories

Not yet supported:
- rwx permissions
- uid/gid

See `filesystem.md` for more details.

## Virtual Memory
Uses a 2-level table, similar to x86

TLB is software managed, so any miss invoked the tlb handler

VMEM currently supports:
- private anonymous
- private file-backed
- shared file-backed

Shared anonymous is not yet supported

See `vmem.md` for more details

## Syscalls

User programs enter the kernel with the single `trap` instruction.

- `r1`: trap code
- `r2-r8`: trap-specific arguments
- IVT entry `0x004`: shared trap vector

Current trap code assignments are documented in `syscalls.md`.

## Signals

User threads have pending and masked signal bitmaps, registered user handlers,
and a dedicated signal stack. Explicit final kernel-to-user return paths deliver
asynchronous signals only after the current syscall, fault, or PIT continuation
has unwound; the scheduler itself never consumes pending signals. User-mode
memory and instruction exceptions deliver synchronous fault signals.

See `signals.md` for the signal-number assignments, masking rules, handler ABI,
default actions, and fault-resumption behavior.

## Terminal Foreground Control

Dioptase-OS currently has one foreground child slot for
the interactive terminal.

- The shell sets the foreground child to the external command it is about to
  wait for.
- The terminal sends Ctrl-C to that foreground child with
  `signal_foreground(SIGNAL_TERMINATE)`.
- Normal keyboard bytes still flow through the terminal input pipe inherited as
  `STDIN`.
- A foreground child's descriptor records whether that live child used a direct
  VGA configuration or mapping trap. The descriptor state lock protects this
  claim together with the child TCB lifetime.
- After `wait_child()`, the shell clears the foreground slot.
  `set_foreground_child(-1)` atomically returns the old descriptor's display
  claim while the foreground and descriptor locks exclude concurrent claims.
- If the returned claim is set, the shell queues the terminal-private display
  recovery sequence before it prints the next prompt. The terminal, rather than
  the shell, resets VGA and renderer state in pipe order.

## Asserts and release builds

Kernel and user CRT share two assertion helpers:

| Form | Use when |
|---|---|
| `assert(condition, msg)` | Soft check. Kernel programming or API-contract bug. Without `OS_RELEASE` it panics when false; with `OS_RELEASE=yes` it expands to nothing, so neither the condition nor the message is evaluated. Skipping in release may crash later or hang, but must not silently leave durable or globally shared state corrupted. The condition must never contain a required side effect. |
| `assert_always(condition, msg)` | Hard check. Always panics on failure, including release builds. Use when continuing would silently corrupt kernel/FS/device/sync state, break a boot-critical dependency, or violate an interrupt/hardware contract with no safe recovery. |
| Neither (error return) | User- or capacity-triggerable condition. Prefer ordinary failure returns; do not promote these to `assert_always`. |

Existing direct `panic()` sites are already always-on and stay as-is.

Soft by default examples: NULL `this`/argument checks on internal helpers, “caller must hold X lock”, trusted-caller parameter ranges, scheduler affinity preconditions.

Always-on examples: allocator double-free / poison UAF, FS metadata writeback mid-update, detected on-disk directory corruption, boot-critical physmem leak exhaustion, PIT/bootstrap IMR and current-TCB contracts, pipe endpoint table corruption, sync wrong-owner / double-release / acquire-while-holding.

`VERSION` in the Makefile selects the host toolchain flavor (`bcc` / `basm` /
emulator). OS assert policy is independent and controlled by `OS_RELEASE`.
The kernel asserts are function-like macros in `kernel/debug.h`, so a release
build drops soft-assert conditions and message strings from the image
entirely. A failing assert prints its source file and line over raw UART,
then panics with `msg` unchanged so `.panic` baselines keep matching.

Recommended shipping build:

```sh
make run OS_RELEASE=yes HEAP_DEBUG=no
```

`HEAP_DEBUG` stays independent; turn it off explicitly for a release image.
Toggling `OS_RELEASE` or `HEAP_DEBUG` updates `build/kernel-test-config.stamp`
so kernel and test assembly rebuild with the matching `-D` flags. Root and
guest program Makefiles accept `OS_BCC_DEFINES` from the top-level so CRT
`assert` matches the kernel.

