#ifndef CLEAVE_PLAT_H
#define CLEAVE_PLAT_H

/* Everything the game needs from the machine it runs on. plat.c implements it
 * with Dioptase-OS system calls, tools/host/plat_host.c on the development
 * machine, where the same game code runs under test. */

/* Memory that forked processes keep sharing, zeroed, never freed. Start at a
 * page boundary with plat_shared_pages. NULL if there is not enough. */
void* plat_shared_alloc(unsigned bytes);
void* plat_shared_pages(unsigned bytes);

/* From *lo to before *hi all is shared memory, taken or not, which can be read. */
void plat_shared_range(char** lo, char** hi);

/* Touch all shared memory handed out so far. Pages that exist when a process
 * forks are mapped in the child from the start; otherwise every process would
 * fault every page in by itself, queueing for the kernel's page cache. */
void plat_shared_touch(void);

/* The shared memory is not worth saving. Call it once all of it has been
 * touched, for a program that is killed says no more, and before the end. */
void plat_shared_forget(void);

/* Ctrl-C. Without these it kills the main process and leaves the others, the
 * sound and the keyboard as they are. From plat_interrupt_hold on it waits, also
 * in processes forked after that; from plat_interrupt_take on it raises
 * plat_interrupted, for the game to end by itself. Pressed once more it does end
 * the process at once, should that not work. */
extern volatile int plat_interrupted;
void plat_interrupt_hold(void);
void plat_interrupt_take(void);

/* A file's contents, readable by this process and by those it forks later. The
 * memory stays taken until the program ends; asking for the same name again
 * costs nothing. NULL if the file is missing or empty. Much faster than
 * plat_read_file for anything big. */
void* plat_map_file(char* name, int* bytes);

/* Read a whole file into dst. Returns its size, or -1 if it cannot be opened
 * or is larger than max. */
int plat_read_file(char* name, void* dst, int max);

/* Replace a file's contents. Returns 0, or -1 on failure. */
int plat_write_file(char* name, void* src, int bytes);

/* Print one line of diagnostics; args as for the OS's printf. */
void plat_log(char* fmt, int* args);

#endif
