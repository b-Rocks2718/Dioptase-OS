/* The films on the walls. A wall's faces are a group of their own that is hidden while nothing runs: what
 * stands behind them is white. The film begins when we come near, runs through, and begins again after a
 * moment as long as we stay; it has been seen when more than half of it has passed before us. */
#include "film.h"
#include "film_format.h"
#include "plat.h"
#include "things.h"
#include "thing.h"
#include "radio.h"
#include "rival.h"

#define PAUSE 90                     /* beats of dark between two times */
static struct FilmHeader* open_film;
static int number;                   /* which, 0: none */
static int wall;                     /* the thing whose faces show it, NONE: whatever shows films */
static int beats;                    /* since it began; below 0: it waits to begin */
static int kept;                     /* beats for which somebody still wants it */
static int shown;                    /* the picture that lies in g_film */

static void faces(int visible){
  if (wall < 0) return;
  int chunk = g_region.things[wall].chunk;
  if (chunk < 0) return;
  if (visible) g_hidden[chunk >> 3] &= (unsigned char)~(1 << (chunk & 7));
  else g_hidden[chunk >> 3] |= (unsigned char)(1 << (chunk & 7));
}

/* Take the file of a film: 0, or -1 if there is none. */
static int take(int film){
  char path[40];
  char* s = "/overdrive2/data/film0.flm";
  int n = 0;
  int bytes = 0;
  while (*s) path[n++] = *s++;
  path[n] = 0;
  path[n - 5] = (char)('0' + film);
  open_film = (struct FilmHeader*)plat_map_file(path, &bytes);
  if (open_film && (open_film->magic != FILM_MAGIC || open_film->bytes != bytes)) open_film = 0;
  number = open_film ? film : 0;
  beats = 0;
  shown = -1;
  return open_film ? 0 : -1;
}

void film_open(void){
  number = 0;
  wall = NONE;
  for (int i = 0; i < g_region.head->nthing; ++i) if (g_region.things[i].kind == THING_FILM){
    wall = i;
    faces(0);
  }
  wall = NONE;
}

void film_start(int thing){
  int film = g_region.things[thing].p[0];
  if (number == film || take(film)) return;
  wall = thing;
  kept = 60 * 20;
}

void film_near(int i){
  struct Thing* t = &g_region.things[i];
  int far = fx_near_hypot(FROM_UNITS(t->x) - me.car.lie.x, FROM_UNITS(t->y) - me.car.lie.y);
  if (far > M((int)t->p[1])) return;
  if (number != t->p[0]){
    if (number || take(t->p[0])) return;
    wall = i;
  }
  kept = 30;
}

void film_beat(void){
  if (!number) return;
  int length = open_film->frames * open_film->ticks;
  if (beats == 0) faces(1);
  beats += 1;
  if (beats == length * 5 / 8){
    char which[2];
    st.films |= 1 << number;
    which[0] = (char)('0' + number);
    which[1] = 0;
    if (!rival_duel()) radio_tell_about("film_", which);
  }
  if (beats >= length){
    faces(0);
    beats = -PAUSE;
  }
  if (!kept || !--kept){
    faces(0);
    number = 0;
  }
}

int film_runs(void){ return beats > 0 ? number : 0; }
int film_how_far(void){ return number && beats > 0 ? beats * 256 / (open_film->frames * open_film->ticks) : 0; }

void film_draw(void){
  if (!number || beats <= 0) return;
  int k = fx_min(beats / open_film->ticks, open_film->frames - 1);
  if (k == shown) return;
  shown = k;
  unsigned char* from = (unsigned char*)open_film + open_film->at_frames + k * open_film->frame_bytes;
  unsigned short* to = g_film;
  unsigned short* tones = open_film->palette;
  for (int i = 0; i < FILM_W * FILM_H / 2; ++i){
    unsigned two = *from++;
    *to++ = tones[two & 15];
    *to++ = tones[two >> 4];
  }
}
