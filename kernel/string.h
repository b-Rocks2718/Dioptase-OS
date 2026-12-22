#ifndef STRING_H
#define STRING_H

#include "constants.h"

// length of a NUL-terminated string, not counting the NUL
unsigned strlen(char* str);

// compare two NUL-terminated strings for equality
bool streq(char* str1, char* str2);

// compare the first n bytes of two strings for equality
// returns true if the first n bytes are the same
// or if both strings end before n and are the same up to that point
bool strneq(char* str1, char* str2, unsigned n);

// Copies up to `n` bytes from `src`. If `src` ends earlier, this helper writes
// exactly one trailing NUL and leaves the rest of `dest` unchanged.
char* strncpy(char* dest, char* src, unsigned n);

// Copies `n` raw bytes from `src` into `dest`. Source and destination must not
// overlap because this helper performs a simple forward copy. Fast (by words)
// when both are 4-byte aligned, so it suits memory, not device registers.
void* memcpy(void* dest, void* src, unsigned n);

// Copies `n` raw bytes from `src` into `dest` two bytes at a time. Source and
// destination must both be 2-byte aligned, `n` must be even, and the regions
// must not overlap
void* memcpy2(void* dest, void* src, unsigned n);

// Copies `n` raw bytes from `src` into `dest` four bytes at a time. Source and
// destination must both be 4-byte aligned, `n` must be a multiple of 4, and
// the regions must not overlap
void* memcpy4(void* dest, void* src, unsigned n);

// Fills `n` bytes at `dest` with the low byte of `c`, by words where it can;
// like memcpy, meant for memory and not for device registers.
void* memset(void* dest, int c, unsigned n);

#endif // STRING_H
