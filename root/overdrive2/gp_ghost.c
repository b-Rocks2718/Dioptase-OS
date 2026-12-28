/* Against the clock (gp_page.h): our own best run drives along, and the run that was delivered with the game, both as pale
 * as light. A run is a row of places on the roads, ten a second; nobody can touch it. */
#include "gp_page.h"
#include "plat.h"

#define GHOST_EVERY 6                /* beats */
#define GHOST_SPOTS 2401             /* four minutes */
#define GHOST_MAGIC 0x3147474F       /* "OGG1" */
struct Ghost {
  int magic;
  int track;
  int beats;
  int who;                           /* whose car */
  struct Spot spots[GHOST_SPOTS];
};
static struct Ghost ours;            /* as it is written down */
static struct Ghost old[2];          /* our best one, and the one that came with the game */
static int runs[2];                  /* whether there is one */

/* gp_NAME.gho in the game's directory, or among its data. */
static void path_of(char* out, int which){
  char* p = which ? "/overdrive2/data/" : "/overdrive2/";
  while (*p) *out++ = *p++;
  p = g_tracks[g_lap.track].file;
  while (*p) *out++ = *p++;
  p = ".gho";
  while (*p) *out++ = *p++;
  *out = 0;
}

/* How long the file of a run is: four words, and a place for every sixth beat. */
static int bytes_of(int beats){ return 16 + (beats / GHOST_EVERY + 1) * (int)sizeof(struct Spot); }

/* Nothing of a file is believed before every place in it has been found to be on a road of this track. */
static int load(int which){
  char path[64];
  struct Ghost* g = &old[which];
  path_of(path, which);
  int bytes = plat_read_file(path, g, sizeof(struct Ghost));
  if (bytes < 16 || g->magic != GHOST_MAGIC || g->track != g_lap.track || g->beats <= 0 || g->beats / GHOST_EVERY >= GHOST_SPOTS || bytes != bytes_of(g->beats) || g->who < 0 || g->who >= DRIVERS) return 0;
  for (int i = 0; i <= g->beats / GHOST_EVERY; ++i){
    struct Spot* s = &g->spots[i];
    if (s->edge < 0 || s->edge >= g_region.head->nedge || s->along < 0 || s->along > edge_length(s->edge) || s->across < -M(300) || s->across > M(300) || s->over < -M(100) || s->over > M(100)) return 0;
  }
  return 1;
}

void ghosts_open(void){
  runs[0] = load(0);
  runs[1] = load(1);
}

void ghosts_beat(void){
  int i = g_prix.time / GHOST_EVERY;
  if (g_prix.time % GHOST_EVERY || i >= GHOST_SPOTS) return;
  struct Spot* s = &ours.spots[i];
  *s = me.car.at;
  s->along = fx_clamp(s->along, 0, edge_length(s->edge));
  s->over = fx_clamp(s->over, -M(90), M(90));
}

void ghosts_done(int beats, int best){
  if (!best || beats / GHOST_EVERY >= GHOST_SPOTS) return;
  char path[64];
  ours.magic = GHOST_MAGIC;
  ours.track = g_lap.track;
  ours.beats = beats;
  ours.who = g_racers[0].who;
  path_of(path, 0);
  if (plat_write_file(path, &ours, bytes_of(beats))){
    int args[1];
    args[0] = (int)path;
    plat_log("overdrive2: cannot keep the best run in %s; is the disk full?\n", args);
  }
}

/* Where it is between two of its places. The second may lie on the next road, which may run the other way. */
static void ghost(struct Frame* f, struct Ghost* g, int tint){
  int i = g_prix.time / GHOST_EVERY;
  int k = g_prix.time % GHOST_EVERY;
  if (i >= g->beats / GHOST_EVERY) return;
  struct Spot* a = &g->spots[i];
  struct Spot* b = &g->spots[i + 1];
  struct Spot s = *a;
  int side;
  int far = road_gap(a, b, &side);
  if (far != ROAD_FAR){
    int way = fx_cos(a->yaw) < 0 ? -1 : 1;
    int yaw = b->yaw;
    if (a->edge != b->edge && fx_cos(fx_turn(a->yaw, yaw)) < 0) yaw += ANGLE_HALF;
    s.along += way * far / GHOST_EVERY * k;
    s.across += way * side / GHOST_EVERY * k;
    s.over += (b->over - a->over) / GHOST_EVERY * k;
    s.yaw += fx_turn(a->yaw, yaw) * k / GHOST_EVERY;
    road_cross(&s);
  } else if (k * 2 >= GHOST_EVERY) s = *b;
  static struct Car c;
  c.at = s;
  road_lie(&c.lie, &s);
  int off = fx_near_hypot(c.lie.x - me.car.lie.x, c.lie.y - me.car.lie.y);
  if (off > M(230) || !in_sight(f, c.lie.x, c.lie.y, off)) return;
  struct FigureDraw* d = car_draw(f, &c, g_drivers[g->who].fig, 0, -1);
  if (!d) return;
  d->look = LOOK_GHOST;
  d->tint = (short)tint;
  d->much = 205;
}

/* Ours almost white, the one that came with the game pale blue. */
void ghosts_draw(struct Frame* f){
  if (!g_prix.alone || g_prix.phase != GP_RACE) return;
  if (runs[0]) ghost(f, &old[0], 0xFFD);
  if (runs[1]) ghost(f, &old[1], 0x8DF);
}
