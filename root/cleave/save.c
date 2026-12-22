/* The save file; see save.h. */
#include "plat.h"
#include "save.h"

#define SAVE_NAME "/cleave/save.dat"
#define SAVE_MAGIC 0x45564C43        /* "CLVE" */

struct Save save;

static int within(int v, int lo, int hi, int otherwise){
  return v >= lo && v <= hi ? v : otherwise;
}

void save_load(void){
  struct Save* s = &save;
  int n = plat_read_file(SAVE_NAME, s, sizeof(struct Save));
  if (n != sizeof(struct Save) || s->magic != SAVE_MAGIC || s->bytes != sizeof(struct Save)){
    int* p = (int*)s;
    for (int i = sizeof(struct Save) / 4; i > 0; i--) *p++ = 0;
    s->magic = SAVE_MAGIC;
    s->bytes = sizeof(struct Save);
    s->mouse = 5;
    s->edge = 1;
    s->voice = 6;
    s->music = 6;
    s->effects = 6;
    s->subtitles = 1;
    return;
  }
  s->reached = within(s->reached, 0, CHAMBERS - 1, 0);
  s->next = within(s->next, 0, s->reached, 0);
  s->mouse = within(s->mouse, 1, 9, 5);
  s->voice = within(s->voice, 0, 8, 6);
  s->music = within(s->music, 0, 8, 6);
  s->effects = within(s->effects, 0, 8, 6);
}

void save_store(void){
  plat_write_file(SAVE_NAME, &save, sizeof(struct Save));
}
