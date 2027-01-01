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
/* The shared memory is not worth saving: once it has been touched, for a program
 * that is killed says no more, and before the end. */
void plat_shared_forget(void);

/* Ctrl-C. Without these it kills the main process and leaves the others, the
 * sound and the keyboard as they are. From plat_interrupt_hold on it waits, also
 * in processes forked after that; from plat_interrupt_take on it raises
 * plat_interrupted, for the game to end by itself. Pressed once more it does end
 * the process at once. */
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
/* A file to read and write in at any place: a number for it, or -1 if it is not there and is
 * not to be made. The others return 0, or -1; plat_file_size the bytes in it. */
int plat_file_open(char* name, int make);
int plat_file_read(int file, int at, void* dst, int bytes);
int plat_file_write(int file, int at, void* src, int bytes);
int plat_file_size(int file);
int plat_file_cut(int file, int bytes);
void plat_file_close(int file);
/* No such file any more. */
void plat_remove(char* name);
/* Replace a file's contents. 0, or -1. */
int plat_write_file(char* name, void* src, int bytes);
/* A piece of a file, `at` bytes into it: how many bytes could be read. And the same to write,
 * where the file must reach at least that far: 0, or -1. */
int plat_read_part(char* name, int at, void* dst, int bytes);
int plat_write_part(char* name, int at, void* src, int bytes);

/* The system has written something over the picture, about a full disk or such: it goes. */
void plat_text_wipe(void);

/* The time in jiffies, for measuring only: always 0 on the development machine, so that
 * nothing can depend on it. */
int plat_clock(void);

/* One line of diagnostics; args as for the system's printf, NULL for none. */
void plat_log(char* fmt, int* args);

/* Set or copy whole words. */
void fill_words(unsigned* dst, unsigned value, unsigned words);
void copy_words(unsigned* dst, unsigned* src, unsigned words);

#endif
