#ifndef PLAT_H
#define PLAT_H

/* What the game needs from the machine it runs on: plat.c on Dioptase-OS,
 * tools/host/plat_host.c on the development machine, where the same game runs
 * under test. */

/* Memory that forked processes go on sharing, zeroed, never given back; from a
 * page boundary with plat_shared_pages. NULL if there is not enough. */
void* plat_shared_alloc(unsigned bytes);
void* plat_shared_pages(unsigned bytes);
/* Memory of this process alone, from a page boundary, zeroed; a fork copies it. */
void* plat_alloc(unsigned bytes);

/* Touch all shared memory handed out so far. Pages that exist when a process
 * forks are mapped in the child from the start; otherwise each would fault every
 * page in by itself, queueing for the kernel's page cache. */
void plat_shared_touch(void);
/* Discard scratch writeback and close its descriptor after touching
 * the shared pages, before forking. The mapping itself stays valid. */
void plat_shared_forget(void);

/* Ctrl-C. Without these it kills the main process and leaves the others, the
 * sound and the keyboard as they are. From plat_interrupt_hold on it waits, also
 * in processes forked after that; from plat_interrupt_take on it raises
 * plat_interrupted, for the game to end by itself. Further presses leave the same
 * flag set until all children have been joined. */
extern volatile int plat_interrupted;
void plat_interrupt_hold(void);
void plat_interrupt_take(void);

/* A file's contents, to read only, for this process and those it forks later;
 * asking for the same name again costs nothing. NULL if it is missing or empty. */
void* plat_map_file(char* name, int* bytes);
/* Read a whole file: its size, or -1 if it is not there or larger than max. */
int plat_read_file(char* name, void* dst, int max);
/* Whether there is a file of this name. */
int plat_exists(char* name);
/* Replace a file's contents. 0, or -1. */
int plat_write_file(char* name, void* src, int bytes);
/* Write or read a part of a file, `at` bytes from its beginning; writing makes it if it is not there and lets it grow.
 * 0, or -1. */
int plat_write_at(char* name, int at, void* src, int bytes);
int plat_read_at(char* name, int at, void* dst, int bytes);

#ifndef HOST_BUILD
/* Update a save slot from its last verified image. Both images contain
 * the same positive number of words, ending in their checksums. */
int plat_update_file(char* name, unsigned* old, unsigned* next, int words);
#endif

/* The time in jiffies, for measuring only: always 0 on the development machine, so that
 * nothing can depend on it. */
int plat_clock(void);

/* One line of diagnostics; args as for the system's printf, NULL for none. */
void plat_log(char* fmt, int* args);

/* Set or copy whole words. */
void fill_words(unsigned* dst, unsigned value, unsigned words);
void copy_words(unsigned* dst, unsigned* src, unsigned words);

#endif
