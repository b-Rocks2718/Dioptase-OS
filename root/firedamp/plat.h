#ifndef FIREDAMP_PLAT_H
#define FIREDAMP_PLAT_H

#ifndef NULL
#define NULL 0
#endif

/* Everything the game needs from the machine it runs on. plat.c implements it
 * with Dioptase-OS system calls, tools/host/plat_host.c on the development
 * machine, where the same game code runs under test. */

/* Memory that forked processes keep sharing, zeroed, never freed, starting at a
 * page boundary. NULL if there is not enough. */
void* plat_shared_pages(unsigned bytes);

/* Touch all shared memory handed out so far. Pages that exist when a process
 * forks are mapped in the child from the start; otherwise every process would
 * fault every page in by itself, queueing for the kernel's page cache, and that
 * takes many times as long. */
void plat_shared_touch(void);

/* The shared memory is not worth saving. Call it once all of it has been
 * touched, and before the end. */
void plat_shared_forget(void);

/* An address as a number, for tables that the loops in assembly use; 0 on the
 * development machine, where such tables hold offsets. */
int plat_address(void* p);

/* A file's contents, readable by this process and by those it forks later. A page
 * of it is read from the disk when somebody first looks at it, and stays in memory
 * until the program ends; asking for the same name again costs nothing. NULL if
 * the file is missing or empty. */
void* plat_map_file(char* name, int* bytes);

/* Read a whole file into dst. Returns its size, or -1 if it cannot be opened
 * or is larger than max. */
int plat_read_file(char* name, void* dst, int max);

/* Replace a file's contents. Returns 0, or -1 on failure. */
int plat_write_file(char* name, void* src, int bytes);

/* Ctrl-C raises this flag instead of ending the program, so that everything can
 * be put back first. If that comes to nothing, another one after a while ends it at
 * once. Between plat_interrupt_hold and plat_interrupt_take it has to wait. */
extern volatile int plat_interrupted;
void plat_interrupt_hold(void);
void plat_interrupt_take(void);

/* The layer of tiles over the picture, and the sprites over that, as
 * docs/mem_map.md describes them: 256 patterns of 8 x 8 pixels, 80 x 60 cells,
 * and 16 sprites of 32 x 32 pixels. Between plat_screen_open and
 * plat_screen_close they belong to the game. */
extern volatile unsigned short* plat_tiles;
extern volatile unsigned short* plat_cells;
extern volatile unsigned short* plat_sprites;
void plat_screen_open(void);
void plat_screen_close(void);

/* Put a sprite's upper left corner somewhere on the 640 x 480 pixels; PLAT_AWAY
 * takes it off the screen. */
#define PLAT_AWAY 700
void plat_sprite(int i, int x, int y);

/* Refreshes of the screen since the machine was started, 60 to the second. */
int plat_frames(void);

/* Print one line of diagnostics; args as for the OS's printf. */
void plat_log(char* fmt, int* args);

#endif
