#ifndef GEODE_PLAT_H
#define GEODE_PLAT_H

/*
 * The small platform layer under GEODE's portable modules. On Dioptase it is
 * implemented by plat.c with Dioptase-OS syscalls; the host test harness
 * provides its own version in host/host_plat.c.
 */

#ifndef NULL
#define NULL 0
#endif

/* Allocate `bytes` of zero-filled memory aligned to 4096 bytes. The memory is
 * never freed. Returns NULL on failure. */
void* plat_alloc(unsigned bytes);

/* Allocate `bytes` of zero-filled, word-aligned memory that stays shared
 * with every process forked afterwards (ordinary memory is copied by fork).
 * The total is limited to PLAT_SHARED_BYTES. Returns NULL on failure. */
void* plat_shared_alloc(unsigned bytes);
#define PLAT_SHARED_BYTES 524288
/* The same, starting at a multiple of 4096 bytes: for tables whose layout
 * is planned around pages. */
void* plat_shared_pages(unsigned bytes);

/* Set `bytes` bytes at `dst` to `value`. */
void plat_fill(void* dst, int value, unsigned bytes);

#endif
