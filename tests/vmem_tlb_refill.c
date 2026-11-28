/*
 * TLB refill for resident pages (the assembly fast path at the top of
 * tlb_miss_handler_ in kernel/vmem.s).
 *
 * The TLB holds 16 entries (docs/ISA.md, "TLB Structure"), so a thread that
 * cycles through more pages than that keeps missing on pages whose PTEs are
 * already valid. The fast path refills those misses from the page tables
 * without entering the C handler. It must install exactly the translation the
 * C handler would, and it must never fire for a page that is not resident.
 *
 * Validates:
 * 1. Refill: PAGES anonymous pages are each written once (first-touch faults,
 *    C path), then read back for ROUNDS rounds. From the second round on,
 *    nearly every read misses on a resident page. Every read must return the
 *    value written to that page, and the TLB entry it leaves behind must be
 *    the page's PTE. The C handler counts its entries
 *    (tlb_c_handler_entries): the first touches must each have reached it,
 *    and the reads must not have reached it once. Without that, every check
 *    here would also pass with no fast path at all.
 * 2. No stale refill: the mapping is unmapped and a new one of the same size
 *    is mapped. First fit returns the same address range, whose old PTEs
 *    pointed at frames that are now free. Every page must read as zero, which
 *    only a fresh first-touch fault produces; a refill from a leftover PTE
 *    would expose the old frame's value instead.
 * 3. Permissions: a read-only mapping's refilled entries stay read-only.
 *
 * The test is single-threaded: only this thread touches its address space,
 * as docs/vmem.md ("Concurrency / Invariants") requires.
 */

#include "../kernel/vmem.h"
#include "../kernel/print.h"
#include "../kernel/debug.h"
#include "../kernel/machine.h"
#include "../kernel/physmem.h"

// More than twice the TLB's 16 entries, so each round evicts every page.
#define PAGES 40
#define ROUNDS 6

// Report a failed check with what was seen and stop the kernel.
static void fail(char* check, unsigned page, unsigned got, unsigned expected) {
  int args[4] = {(int)check, (int)page, (int)got, (int)expected};
  say("***tlb refill FAIL %s page %d: got 0x%X expected 0x%X\n", args);
  panic("vmem_tlb_refill: TLB refill check failed\n");
}

// The value stored in page `page` of the refill mapping.
static unsigned page_value(unsigned page) {
  return 0xD10F0000 + page;
}

// Check 1: resident pages keep their contents and translations across
// repeated eviction and refill.
static unsigned* refill_test(void) {
  unsigned* base = mmap(PAGES * FRAME_SIZE, NULL, 0, MMAP_READ | MMAP_WRITE);
  assert(base != NULL, "vmem_tlb_refill: could not map the refill range\n");

  unsigned first_entry[PAGES];
  int before_touches = __atomic_load_n(&tlb_c_handler_entries);
  for (unsigned page = 0; page < PAGES; ++page) {
    unsigned* p = base + page * (FRAME_SIZE / sizeof(unsigned));
    *p = page_value(page);
    first_entry[page] = tlb_read(p);
    if (first_entry[page] == 0) fail("first touch left no entry", page, 0, 1);
  }
  // A page that is not resident is the C handler's to bring in: if these
  // touches did not all reach it, the count below proves nothing.
  int after_touches = __atomic_load_n(&tlb_c_handler_entries);
  if (after_touches - before_touches < PAGES) {
    fail("first touches that reached the C handler", 0, after_touches - before_touches, PAGES);
  }

  for (unsigned round = 0; round < ROUNDS; ++round) {
    for (unsigned page = 0; page < PAGES; ++page) {
      unsigned* p = base + page * (FRAME_SIZE / sizeof(unsigned));
      unsigned got = *p;
      if (got != page_value(page)) fail("contents", page, got, page_value(page));
      unsigned entry = tlb_read(p);
      if (entry != first_entry[page]) fail("entry", page, entry, first_entry[page]);
    }
  }
  // Every page was resident, and this thread is the only one with an address
  // space: every miss in those rounds was the fast path's to refill.
  int after_rounds = __atomic_load_n(&tlb_c_handler_entries);
  if (after_rounds != after_touches) {
    fail("resident misses that reached the C handler", 0, after_rounds - after_touches, 0);
  }
  return base;
}

// Check 2: after munmap, the same addresses fault in fresh zero pages.
static void stale_test(unsigned* old_base) {
  munmap(old_base);
  unsigned* base = mmap(PAGES * FRAME_SIZE, NULL, 0, MMAP_READ | MMAP_WRITE);
  assert(base != NULL, "vmem_tlb_refill: could not remap the refill range\n");
  if (base != old_base) fail("first fit moved the mapping", 0, (unsigned)base, (unsigned)old_base);

  for (unsigned round = 0; round < 2; ++round) {
    for (unsigned page = 0; page < PAGES; ++page) {
      unsigned got = base[page * (FRAME_SIZE / sizeof(unsigned))];
      if (got != 0) fail("remapped page not zero", page, got, 0);
    }
  }
  munmap(base);
}

// Check 3: refilled entries of a read-only mapping carry no write permission.
static void permission_test(void) {
  unsigned* base = mmap(PAGES * FRAME_SIZE, NULL, 0, MMAP_READ);
  assert(base != NULL, "vmem_tlb_refill: could not map the read-only range\n");

  for (unsigned round = 0; round < 3; ++round) {
    for (unsigned page = 0; page < PAGES; ++page) {
      unsigned* p = base + page * (FRAME_SIZE / sizeof(unsigned));
      unsigned got = *p;
      if (got != 0) fail("read-only page not zero", page, got, 0);
      unsigned entry = tlb_read(p);
      // TLB flag bit 1 is W and bit 0 is R (docs/ISA.md, "TLB Structure").
      if ((entry & 0x3) != 0x1) fail("read-only entry flags", page, entry & 0x3, 0x1);
    }
  }
  munmap(base);
}

// Run the three checks in order on the boot thread.
int kernel_main(void) {
  say("***tlb refill test start\n", NULL);

  unsigned* base = refill_test();
  say("***tlb refill resident pages ok\n", NULL);

  stale_test(base);
  say("***tlb refill no stale translation ok\n", NULL);

  permission_test();
  say("***tlb refill permissions ok\n", NULL);

  say("***tlb refill test complete\n", NULL);
  return 0;
}
