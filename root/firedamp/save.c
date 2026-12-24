/* Saved games; see save.h. */
#include "plat.h"
#include "num.h"
#include "cell.h"
#include "game.h"
#include "save.h"

/* ---- Files in pairs ---- */

/* A sum over some words, in which their order counts: it tells a whole file from a
 * torn one. */
static int sum_of(int* w, int n){
  int sum = 0x5EED;
  for (int i = 0; i < n; i++) sum = (sum << 5) + sum + w[i];
  return sum;
}

/* Read one file of a pair. Returns how often the pair had been written by then, or 0 if
 * the file is not whole. */
static int read_one(char* name, int* data, int words){
  if (plat_read_file(name, data, words * 4) != words * 4 || data[words - 1] != sum_of(data, words - 1)) return 0;
  return data[words - 2];
}

int pair_read(struct Pair* p, int* data, int words){
  int first = read_one(p->name, data, words);
  int second = read_one(p->other, data, words);
  p->times = num_max(first, second);
  if (first > second) read_one(p->name, data, words);
  return p->times ? 0 : -1;
}

int pair_write(struct Pair* p, int* data, int words){
  p->times++;
  data[words - 2] = p->times;
  data[words - 1] = sum_of(data, words - 1);
  if (plat_write_file(p->times & 1 ? p->name : p->other, data, words * 4) == 0) return 0;
  /* The disk may have room for one of them only. */
  return plat_write_file(p->times & 1 ? p->other : p->name, data, words * 4);
}

/* ---- The game ---- */

#define SAVE_VERSION 1

/* What is written: the state, and what belongs to the pair. */
struct SaveFile {
  struct Saved saved;
  int times;
  int sum;
};
#define SAVE_WORDS ((int)sizeof(struct SaveFile) / 4)

static struct SaveFile* file;
static struct Pair files = {"/firedamp/save", "/firedamp/save-2", 0};

int save_init(void){
  file = (struct SaveFile*)plat_shared_pages(sizeof(struct SaveFile));
  if (!file) return -1;
  pair_read(&files, (int*)file, SAVE_WORDS);
  return 0;
}

void save_copy(struct Saved* to, struct Saved* from){
  int* t = (int*)to;
  int* f = (int*)from;
  for (int i = 0; i < (int)sizeof(struct Saved) / 4; i++) t[i] = f[i];
}

void save_settings(struct Saved* to, struct Saved* from){
  to->voice = from->voice;
  to->music = from->music;
  to->effects = from->effects;
  to->level = from->level;
  to->aim = from->aim;
  to->bright = from->bright;
}

void save_fresh(void){
  int voice = saved.version ? saved.voice : 7;
  int music = saved.version ? saved.music : 6;
  int effects = saved.version ? saved.effects : 7;
  int level = saved.version ? saved.level : 1;
  int aim = saved.version ? saved.aim : 1;
  int bright = saved.bright;
  int deepest = saved.deepest;
  int best = saved.best;
  int finished = saved.finished;
  int wagers = saved.wagers;
  int fights[8];
  int along[6];
  for (int i = 0; i < 8; i++) fights[i] = saved.fights[i];
  for (int i = 0; i < 6; i++) along[i] = saved.along[i];
  int* w = (int*)&saved;
  for (int i = 0; i < (int)sizeof(struct Saved) / 4; i++) w[i] = 0;
  saved.version = SAVE_VERSION;
  saved.stratum = 1;
  saved.rest = -1;
  saved.most = 100;
  saved.salts = 1 << HUE_CARBON;
  saved.voice = voice;
  saved.music = music;
  saved.effects = effects;
  saved.level = level;
  saved.aim = aim;
  saved.bright = bright;
  saved.deepest = deepest;
  saved.best = best;
  saved.finished = finished;
  saved.wagers = wagers;
  for (int i = 0; i < 8; i++) saved.fights[i] = fights[i];
  for (int i = 0; i < 6; i++) saved.along[i] = along[i];
}

int save_read(void){
  if (pair_read(&files, (int*)file, SAVE_WORDS) || file->saved.version != SAVE_VERSION) return -1;
  save_copy(&saved, &file->saved);
  return 0;
}

static int visiting;
void save_visit(int on){ visiting = on; }
int save_visits(void){ return visiting; }

void save_write_of(struct Saved* state){
  if (visiting) return;
  save_copy(&file->saved, state);
  if (pair_write(&files, (int*)file, SAVE_WORDS)) plat_log("firedamp: could not write the saved game to /firedamp/save\n", 0);
}

void save_write(void){ save_write_of(&saved); }

void save_equip(int stratum){
  save_fresh();
  saved.stratum = stratum;
  if (stratum > 1){
    saved.salts |= 1 << HUE_COPPER;
    saved.forms |= 1 << FORM_JET;
    saved.gifts |= GIFT_DASH;
  }
  if (stratum > 2){
    saved.salts |= 1 << HUE_STRONTIUM;
    saved.forms |= 1 << FORM_BOMB;
    saved.gifts |= GIFT_BURROW;
  }
  if (stratum > 3){
    saved.salts |= 1 << HUE_SODIUM | 1 << HUE_POTASSIUM;
    saved.forms |= 1 << FORM_NOVA;
  }
  if (stratum > 4){
    saved.salts |= 1 << HUE_CRYOLITE;
    saved.forms |= 1 << FORM_LANCE;
    saved.gifts |= GIFT_PUFF;
  }
  if (stratum > 5){
    saved.salts |= 1 << HUE_MAGNESIUM;
    saved.forms |= 1 << FORM_BRAZIER;
    saved.gifts |= GIFT_SAIL;
  }
  if (stratum > 6){
    saved.salts |= 1 << HUE_SULPHUR;
    saved.forms |= 1 << FORM_WISPS;
  }
  saved.heat = stratum - 1;
  saved.most = 90 + stratum * 10;
  saved.ring = stratum > 1 ? 2 + stratum / 3 : 0;
  for (int i = 0; i < (stratum - 1) * 3; i++) saved.tallies |= 1 << i;
  for (int i = 1; i < stratum; i++) saved.lamps[i] = LIT_LAMPS | LIT_BOSS | LIT_HEARTH | LIT_SEEN;
}

int save_price_heat(void){ return saved.heat < 8 ? 80 + saved.heat * 60 : 0; }

int save_price_flame(void){ return saved.most < 200 ? 60 + saved.spare[0] * 30 : 0; }

int save_price_ring(void){
  static short prices[6] = {0, 0, 150, 300, 500, 800};
  return saved.ring >= 2 && saved.ring < 6 ? prices[saved.ring] : 0;
}
