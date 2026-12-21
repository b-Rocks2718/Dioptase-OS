  .text
  .align 4

  # PDE/PTE flag bit and index geometry shared with vmem.h and docs/vmem.md
  # ("PDE / PTE Format", "Address Space Structure"). vmem.c asserts that the C
  # definitions match these.
  .define TLB_FAST_VALID 0x20        # VMEM_VALID
  .define TLB_FAST_PD_SHIFT 10       # VPN -> page directory index
  .define TLB_FAST_FRAME_SHIFT 12    # log2(FRAME_SIZE): entry -> frame address
  .define TLB_FAST_PT_INDEX_LSL 22   # with the LSR below: (VPN & 0x3FF) * 4
  .define TLB_FAST_PT_INDEX_LSR 20

  # TLB miss exception entry (IVT 0x82, docs/ISA.md "Exceptions").
  #
  # CPU state on entry: kernel mode with PSR already incremented, IMR[31]
  # clear (interrupts disabled), EPC = the faulting instruction, EFG = its
  # flags, TLBA = the faulting VPN (the PID half of TLBA shifts out: a PID is
  # a page-aligned page-directory address, docs/vmem.md), TLBF = 0 for a true
  # miss or the missing permission bits. r31 aliases KSP, which is this
  # thread's kernel stack: the user-entry value, or the interrupted kernel
  # frame for a nested miss. Runs on whichever core took the miss; no other
  # core runs this address space (docs/vmem.md, "Concurrency / Invariants").
  #
  # Fast path: most misses are for a page that is already resident, evicted
  # only because the TLB has 16 entries. The page tables then already hold the
  # answer, so walk them here and refill the TLB without entering C:
  #   1. TLBF != 0 is a permission fault, not a miss: slow path.
  #   2. PID == 0 means the thread has no page directory (idle and daemon
  #      threads); address 0 is the IVT, so it must not be walked: slow path.
  #   3. pd[VPN >> 10] invalid (no page table yet): slow path.
  #   4. pt[VPN & 0x3FF] invalid (page not resident): slow path.
  #   5. Otherwise `tlbw` the PTE exactly as tlb_miss_handler() would, and
  #      `rfe` to retry the faulting instruction.
  # A valid PTE always lies inside a live VME with the PTE's permissions:
  # munmap(), vme_change_perms(), and address-space teardown update the page
  # tables before they return, and only this thread changes them. So step 5 is
  # the same translation the C handler installs after finding that VME.
  #
  # The fast path keeps interrupts disabled, touches only r1 and r2 (saved on
  # the kernel stack and restored), and may clobber FLG, which `rfe` reloads
  # from EFG. It is not a final kernel-to-user transition in the sense of
  # docs/signals.md: a pending signal stays pending until the next one (at the
  # latest the next PIT interrupt), which the asynchronous-signal contract
  # already allows.
  #
  # Interrupt mask: `rfe` enables interrupts (docs/ISA.md, "Return from
  # trap"), here as at the end of the slow path, whatever IMR[31] was when the
  # miss was taken. Neither path can hand a disabled mask back. Code that runs
  # with interrupts disabled must therefore touch only memory that cannot
  # miss: the kernel's own code, data, stacks, and page tables, which are
  # below the translation cutoff (docs/kernel_mem_map.md).
  .global tlb_miss_handler_
tlb_miss_handler_:
  push  r1
  push  r2
  mov   r1, tlbf
  cmp   r1, r0
  bnz   tlb_miss_slow
  mov   r2, pid
  cmp   r2, r0
  bz    tlb_miss_slow
  mov   r1, tlba
  lsr   r1, r1, TLB_FAST_PD_SHIFT
  lsl   r1, r1, 2
  add   r2, r2, r1
  lwa   r2, [r2]                 # PDE
  and   r1, r2, TLB_FAST_VALID
  bz    tlb_miss_slow
  lsr   r2, r2, TLB_FAST_FRAME_SHIFT
  lsl   r2, r2, TLB_FAST_FRAME_SHIFT   # page table frame
  mov   r1, tlba
  lsl   r1, r1, TLB_FAST_PT_INDEX_LSL
  lsr   r1, r1, TLB_FAST_PT_INDEX_LSR
  add   r2, r2, r1
  lwa   r2, [r2]                 # PTE
  and   r1, r2, TLB_FAST_VALID
  bz    tlb_miss_slow
  mov   r1, tlba
  lsl   r1, r1, TLB_FAST_FRAME_SHIFT   # faulting page's virtual address
  tlbw  r2, r1
  pop   r2
  pop   r1
  rfe

tlb_miss_slow:
  # Not resident, not permitted, or no address space: restore the two scratch
  # registers and take the general path below with the original register state.
  pop   r2
  pop   r1

  # Save caller-saved registers.
  push  r1
  push  r2
  push  r3
  push  r4
  push  r5
  push  r6
  push  r7
  push  r8
  push  r9
  push  r10
  push  r11
  push  r12
  push  r13
  push  r14
  push  r15
  push  r16
  push  r17
  push  r18
  push  r19

  # Save epc/efg using r1 as scratch (r1 already saved).
  mov  r1, epc
  push r1
  mov  r1, efg
  push r1

  # Save bp and ra.
  push bp
  push ra

  # re-enable interrupts
  movi r1, 0x80000000
  mov  r2, imr
  or   r2, r1, r2
  mov  imr, r2

  mov  r1, tlba
  mov  r2, tlbf
  add  r3, sp, 12  # pass in pointer to the epc on the stack

  push r0 # allocate stack space for the return_to_user boolean
  mov  r4, sp # pass the address of the return_to_user boolean to miss handler

  call tlb_miss_handler

  pop  r2
  cmp  r2, r0
  bz   return_to_kernel

  # A user page-fault continuation may have blocked on filesystem I/O while
  # holding outer VM/page-cache state. It is safe to process an asynchronous
  # signal only after tlb_miss_handler has completed that continuation. Kernel
  # uaccess and ordinary nested kernel misses also return through this path, so
  # gate the hook on the ISA's exact user-origin depth.
  mov  r1, cr0
  cmp  r1, 1
  bnz  tlb_signal_return_done
  call process_pending_signals_before_user_return
tlb_signal_return_done:

  # disable interrupts
  movi r1, 0x7FFFFFFF
  mov  r2, imr
  and  r2, r1, r2
  mov  imr, r2

  pop  ra
  pop  bp

  pop  r1
  mov  efg, r1
  pop  r1
  mov  epc, r1

  pop  r19
  pop  r18
  pop  r17
  pop  r16
  pop  r15
  pop  r14
  pop  r13
  pop  r12
  pop  r11
  pop  r10
  pop  r9
  pop  r8
  pop  r7
  pop  r6
  pop  r5
  pop  r4
  pop  r3
  pop  r2
  pop  r1

  rfe  # return to user

return_to_kernel:
  add sp, sp, 92 # 4 + 19 = 23 regs, 23 * 4 = 92

  pop r28
  pop r27
  pop r26
  pop r25
  pop r24
  pop r23
  pop r22
  pop r21
  pop r20

  pop ra
  pop bp

  ret

  # Send an IPI to every core, including the caller. IPIs carry no payload;
  # callers publish any request data in shared memory before calling this.
  # An IPI to a core that already has one pending merges into it, so the
  # receiving handler must eoi before reading the request (docs/ISA.md).
  # Inputs: none
  # Outputs: none
  # Kernel mode only (ipi is privileged).
  .global send_ipi
send_ipi:
  ipi all
  ret

  .global ipi_handler_
ipi_handler_:
  # Save caller-saved registers.
  push  r1
  push  r2
  push  r3
  push  r4
  push  r5
  push  r6
  push  r7
  push  r8
  push  r9
  push  r10
  push  r11
  push  r12
  push  r13
  push  r14
  push  r15
  push  r16
  push  r17
  push  r18
  push  r19

  # Save epc/efg using r1 as scratch (r1 already saved).
  mov  r1, epc
  push r1
  mov  r1, efg
  push r1

  # Save bp and ra.
  push bp
  push ra

  call ipi_handler

  pop  ra
  pop  bp

  pop  r1
  mov  efg, r1
  pop  r1
  mov  epc, r1

  pop  r19
  pop  r18
  pop  r17
  pop  r16
  pop  r15
  pop  r14
  pop  r13
  pop  r12
  pop  r11
  pop  r10
  pop  r9
  pop  r8
  pop  r7
  pop  r6
  pop  r5
  pop  r4
  pop  r3
  pop  r2
  pop  r1

  rfe

  .global mark_ipi_handled
# Acknowledge the inter-processor interrupt in the MMIO control register.
mark_ipi_handled:
  eoi 5
  ret
