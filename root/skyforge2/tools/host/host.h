#ifndef HOST_H
#define HOST_H

/* The development machine's side of the test programs. The game stores
 * pointers in ints, so they are built as 32 bit code; this machine only has
 * the 32 bit C library itself and no headers for it, hence these prototypes. */
int printf(const char* fmt, ...);
int fprintf(void* stream, const char* fmt, ...);
int sprintf(char* out, const char* fmt, ...);
int sscanf(const char* s, const char* fmt, ...);
void* fopen(const char* path, const char* mode);
int fclose(void* stream);
int fseek(void* stream, int offset, int whence);
int ftell(void* stream);
unsigned fread(void* p, unsigned size, unsigned n, void* stream);
unsigned fwrite(const void* p, unsigned size, unsigned n, void* stream);
void* malloc(unsigned bytes);
void* calloc(unsigned n, unsigned size);
void free(void* p);
void* memcpy(void* d, const void* s, unsigned n);
void* memset(void* d, int c, unsigned n);
int memcmp(const void* a, const void* b, unsigned n);
int strcmp(const char* a, const char* b);
int strncmp(const char* a, const char* b, unsigned n);
unsigned strlen(const char* s);
char* strchr(const char* s, int c);
int atoi(const char* s);
void exit(int status);

/* For programs that work in several processes. */
int nice(int more);
int fork(void);
int waitpid(int pid, int* status, int options);
int kill(int pid, int sig);
void _exit(int status);
int usleep(unsigned microseconds);
int signal(int number, void (*handler)(int));
int sigaction(int number, const void* act, void* before);
void* mmap(void* at, unsigned bytes, int access, int flags, int file, int offset);
int clock_gettime(int which, void* seconds_and_nanoseconds);
int fflush(void* stream);
void qsort(void* base, unsigned n, unsigned size, int (*order)(const void*, const void*));

/* Folder that stands in for /skyforge2 on the guest. */
extern char* host_root;
extern char* host_saves;
/* How many bytes can still be written, -1: no end. */
extern int host_room;
int remove(char* path);

/* Write a picture of 12 bit display colours as a PNG, each pixel zoom wide. */
void host_png(const char* path, unsigned short* pixels, int w, int h, int zoom);

#endif
