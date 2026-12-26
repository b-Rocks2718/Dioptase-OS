/* Regions that come and go; see stream.h. Main process only.
 *
 * A slot goes through these states:
 *   EMPTY     nothing in it
 *   READING   belongs to the reader (crew.c); nobody else may touch it
 *   WAITING   read; its machines are set up, and it waits to be painted
 *   PAINTING  the workers paint its walls when they have time
 *   READY     can be seen and entered
 * A slot is only emptied when it is READY and nothing of it can be in a picture
 * any more: its gates are taken away first, then the picture that is being drawn
 * is waited for. */
#include "../crt/sys.h"
#include "fx.h"
#include "level.h"
#include "surf.h"
#include "render.h"
#include "crew.h"
#include "clefts.h"
#include "world.h"
#include "things.h"
#include "regions.h"
#include "stream.h"

#define EMPTY 0
#define READING 1
#define WAITING 2
#define PAINTING 3
#define READY 4

#define SETTLE 150                   /* ticks that machines run before anybody sees them */

static int state[SLOTS];
static int here;                     /* slot of the player */
static int gate;                     /* number of the gate they came by, or -1 */
static int arrived;
static int broken = -1;

int stream_region(void){ return slots[here].region; }

int stream_gate(void){ return gate; }

int stream_broken(void){ return broken; }

int stream_arrived(void){
  int now = arrived;
  arrived = 0;
  return now;
}

/* Slot that holds a region, or that is about to, or -1. */
static int slot_of(int region){
  for (int k = 0; k < SLOTS; k++) if (state[k] != EMPTY && slots[k].region == region) return k;
  return -1;
}

static int asked_for;                /* region that the reader is at */

/* Have a region read into an empty slot. */
static void ask(int slot, int region){
  char path[48];
  region_path(path, region, ".lvl");
  state[slot] = READING;
  asked_for = region;
  crew_load(slot, region, path);
}

/* Give a slot that has been read its machines, and its lamps. */
static void set_up(int slot){
  int lit = slots[slot].h->lit;
  cleft_windows(slot);
  world_open(slot);
  things_forget(slot);
  world_settle(slot, SETTLE);
  if (lit && worlds[slot].signal[lit]) surf_lamps(slot, 1);
}

/* Join the gates of a slot to those of its neighbours that are complete. */
static void join(int slot){
  struct World* w = &worlds[slot];
  for (int i = 0; i < w->nthings; i++){
    struct Thing* t = &w->thing[i];
    if (t->type != ENT_GATE || t->end < 0 || cleft[t->end].mate >= 0) continue;
    int other = slot_of(t->def->p[1]);
    if (other < 0 || state[other] != READY) continue;
    struct World* o = &worlds[other];
    for (int k = 0; k < o->nthings; k++){
      struct Thing* u = &o->thing[k];
      if (u->type != ENT_GATE || u->end < 0 || u->def->p[0] != t->def->p[2] || u->def->p[1] != slots[slot].region) continue;
      if (u != t) cleft_join(t->end, u->end);
    }
  }
}

/* Empty a slot that is READY. */
static void empty(int slot){
  world_close(slot);
  things_forget(slot);
  crew_wait();
  level_drop(slot);
  state[slot] = EMPTY;
}

/* The regions behind the nearest gates of the one the player is in: the nearest
 * first, up to `most` different ones. Returns how many. */
static int neighbours(int* out, int most){
  int n = 0;
  int last = -1;                     /* distance of the one found before */
  struct World* w = &worlds[here];
  while (n < most){
    int best = 2147483647;
    int region = -1;
    for (int i = 0; i < w->nthings; i++){
      struct Thing* t = &w->thing[i];
      int d = 0;
      if (t->type != ENT_GATE) continue;
      for (int a = 0; a < 3; a++) d = fx_max(d, fx_abs(t->pos[a] - you[eyes].pos[a]));
      /* No two of them count as equally far. */
      d = (d & ~63) + (i & 63);
      if (d <= last || d >= best) continue;
      best = d;
      region = t->def->p[1];
    }
    if (region < 0) return n;
    last = best;
    int known = region == slots[here].region || region >= region_count || region == broken;
    for (int i = 0; i < n; i++) if (out[i] == region) known = 1;
    if (!known) out[n++] = region;
  }
  return n;
}

/* Take the next step with whatever is on its way. Returns whether anything is. */
static int go_on(void){
  int busy = 0;
  for (int k = 0; k < SLOTS; k++){
    if (state[k] == READING){
      int now = crew_loading();
      busy = 1;
      if (now == 1) continue;
      if (now < 0){
        broken = asked_for;
        state[k] = EMPTY;
        continue;
      }
      set_up(k);
      state[k] = WAITING;
    }
    if (state[k] == WAITING){
      busy = 1;
      if (crew_painting() >= 0) continue;
      crew_paint_later(k);
      state[k] = PAINTING;
    }
    if (state[k] == PAINTING){
      if (crew_painting() == k){
        busy = 1;
        continue;
      }
      state[k] = READY;
      for (int i = 0; i < SLOTS; i++) if (state[i] == READY) join(i);
    }
  }
  return busy;
}

void stream_lamps(void){
  for (int k = 0; k < SLOTS; k++){
    if (state[k] != READY || !slots[k].h->lit || crew_painting() >= 0) continue;
    int on = worlds[k].signal[slots[k].h->lit] != 0;
    if (on == slots[k].lamps) continue;
    crew_wait();
    surf_relight(k, on);
    crew_paint_later(k);
  }
}

void stream_tick(void){
  int want[2];
  int now = SLOT_OF(you[0].pos[0]);
  if (now != here && now >= 0 && now < SLOTS && state[now] == READY){
    /* The gate they came by is the one that is nearest. */
    int best = 2147483647;
    struct World* w = &worlds[now];
    here = now;
    arrived = 1;
    gate = -1;
    for (int i = 0; i < w->nthings; i++){
      struct Thing* t = &w->thing[i];
      int d = 0;
      if (t->type != ENT_GATE) continue;
      for (int a = 0; a < 3; a++) d = fx_max(d, fx_abs(t->pos[a] - you[0].pos[a]));
      if (d >= best) continue;
      best = d;
      gate = t->def->p[0];
    }
  }
  if (go_on()) return;
  stream_lamps();
  if (nyou > 1) return;
  int n = neighbours(want, 2);
  for (int i = 0; i < n; i++){
    if (slot_of(want[i]) >= 0) continue;
    for (int k = 0; k < SLOTS; k++){
      int needed = k == here;
      for (int j = 0; j < n; j++) if (state[k] != EMPTY && slots[k].region == want[j]) needed = 1;
      if (needed || crew_painting() == k) continue;
      if (state[k] != EMPTY) empty(k);
      ask(k, want[i]);
      return;
    }
  }
}

int stream_begin(int region, int at, void (*meanwhile)(void)){
  int since = get_vga_frame_counter();
  broken = -1;
  arrived = 0;
  /* Nothing may be on its way any more, and no lamps be switched: the painters
   * read what is thrown away here. */
  while (go_on() || crew_painting() >= 0) sleep(1);
  for (int k = 0; k < SLOTS; k++) if (state[k] != EMPTY) empty(k);
  here = 0;
  gate = at;
  ask(0, region);
  while (crew_loading() == 1){
    int now = get_vga_frame_counter();
    if (now != since) meanwhile();
    since = now;
    sleep(1);
  }
  if (crew_loading() < 0){
    broken = region;
    state[0] = EMPTY;
    return -1;
  }
  set_up(0);
  crew_paint(0);
  state[0] = READY;
  world_enter_by(0, at);
  things_reset();
  return 0;
}

void stream_again(void){
  int number = player_own_number(&you[0]);
  /* Its passages go and come back; gates have to be joined anew. */
  world_close(here);
  crew_wait();
  cleft_windows(here);
  world_open(here);
  world_settle(here, SETTLE);
  things_forget(here);
  world_enter_by(here, gate);
  you[0].number = number;
  for (int i = 0; i < SLOTS; i++) if (state[i] == READY) join(i);
}
