/* The save file; see save.h. */
#include "../crt/sys.h"
#include "fx.h"
#include "plat.h"
#include "regions.h"
#include "save.h"

#define SAVE_NAME "/cleave2/save.dat"
#define SAVE_MAGIC 0x32564C43        /* "CLV2" */

struct Save save;
int save_rebooted;

/* v if it lies in lo..hi, or else something harmless: the file may come from
 * anywhere. */
static int within(int v, int lo, int hi, int otherwise){
  return v >= lo && v <= hi ? v : otherwise;
}

void save_begin(void){
  struct Save* s = &save;
  s->region = -1;
  s->gate = -1;
  s->tools = 0;
  s->number = FIRST_NUMBER;
  for (int i = 0; i < MAX_REGIONS; i++) s->memory[i] = 0;
  for (int i = 0; i < 4; i++){
    s->been[i] = 0;
    s->solved[i] = 0;
  }
  for (int i = 0; i < 2; i++) s->read[i] = 0;
  for (int i = 0; i < 256; i++) s->heard[i] = 0;
  for (int i = 0; i < 8; i++) s->seat[i] = 0;
  s->ticks = 0;
  s->clefts = 0;
  s->deaths = 0;
}

void save_load(void){
  struct Save* s = &save;
  int n = plat_read_file(SAVE_NAME, s, sizeof(struct Save));
  if (n != sizeof(struct Save) || s->magic != SAVE_MAGIC || s->bytes != sizeof(struct Save) || s->regions < 1 || s->regions > region_count){
    int* p = (int*)s;
    for (int i = sizeof(struct Save) / 4; i > 0; i--) *p++ = 0;
    s->magic = SAVE_MAGIC;
    s->bytes = sizeof(struct Save);
    s->regions = region_count;
    s->mouse = 5;
    s->edge = 1;
    s->voice = 6;
    s->music = 6;
    s->effects = 6;
    s->subtitles = 1;
    save_begin();
    return;
  }
  s->regions = region_count;                     /* regions keep their numbers, new ones come behind them */
  s->region = within(s->region, 0, region_count - 1, -1);
  s->mouse = within(s->mouse, 1, 9, 5);
  s->voice = within(s->voice, 0, 8, 6);
  s->music = within(s->music, 0, 8, 6);
  s->effects = within(s->effects, 0, 8, 6);
  save_rebooted = (int)get_current_jiffies() < s->clock;
}

void save_store(void){
  save.clock = get_current_jiffies();
  plat_write_file(SAVE_NAME, &save, sizeof(struct Save));
}

int save_bit(int* set, int region){ return (set[region >> 5] >> (region & 31)) & 1; }

void save_mark(int* set, int region){ set[region >> 5] |= 1 << (region & 31); }
