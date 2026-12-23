#ifndef ATOMIC_H
#define ATOMIC_H

#include "stdbool.h"

// spin lock that disables interrupts while held
struct SpinLock {
  bool the_lock;
};

// initializes a spin lock to the unlocked state
void spin_lock_init(struct SpinLock* lock);

void spin_lock_acquire(struct SpinLock* lock);

bool spin_lock_try_acquire(struct SpinLock* lock);

void spin_lock_release(struct SpinLock* lock);

// simple barrier synchronization for a known number of threads
// threads spin until all threads have reached the barrier
void spin_barrier_sync(int* barrier);

// The atomic operations on one word are builtins of the compiler (README of
// Dioptase-C-Compiler, "Atomic builtins"), each lowered to its instruction
// where it is used. They are deliberately not declared here: a declaration
// would make the compiler call a function of that name instead.
//
//   __atomic_exchange_n(ptr, val)  set *ptr to val, return the old value of *ptr
//   __atomic_fetch_add(ptr, val)   add val to *ptr, return the old value of *ptr
//   __atomic_load_n(ptr)           load the value stored in *ptr
//   __atomic_store_n(ptr, val)     store val into *ptr
//
// *ptr is a 32-bit object: an int, an unsigned, an enum or a pointer
// (integers only for __atomic_fetch_add). val is converted to its type, and
// the result has that type. Every operation is sequentially consistent;
// unlike GCC's builtins of these names they take no memory-order argument.

#endif // ATOMIC_H
