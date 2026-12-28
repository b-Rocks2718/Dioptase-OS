/* The things of the land (thing.h): which of them are near, columns of air, and the figures that only stand there. Villages
 * are folk.c, giants giant.c. */
#include "game.h"
#include "land_load.h"
#include "spark.h"
#include "ribbon.h"
#include "figures.h"
#include "sea_run.h"

short g_near[NEAR_MOST];
int g_nears;
static short next_near[NEAR_MOST];
static int next_nears;
static int walk;                     /* the thing that is looked at next */

int thing_far(int i){
  struct LandThing* t = &g_things[i];
  return fx_near_hypot((t->x - me.bird.x) >> 16, (t->y - me.bird.y) >> 16);
}

int thing_find(int kind, int number){
  for (int i = 0; g_land && i < g_land->nthing; ++i) if (g_things[i].kind == kind && g_things[i].p[0] == number) return i;
  return NONE;
}

int thing_z(int i){
  struct LandThing* t = &g_things[i];
  return t->flags & THING_ABSOLUTE ? t->z : land_surface(t->x, t->y) + t->z;
}

/* Look at some of the list; after each round the near ones are known anew. */
static void walk_on(int many){
  int n = g_land ? g_land->nthing : 0;
  while (many-- > 0){
    if (walk >= n){
      for (int i = 0; i < next_nears; ++i) g_near[i] = next_near[i];
      g_nears = next_nears;
      next_nears = 0;
      walk = 0;
      return;
    }
    if (g_things[walk].kind != THING_CAMP && thing_far(walk) < 1700 && next_nears < NEAR_MOST) next_near[next_nears++] = (short)walk;
    ++walk;
  }
}

/* Columns of air are known all over the land at once: there are not many. */
static void columns(void){
  g_columns_up = 0;
  for (int i = 0; g_land && i < g_land->nthing; ++i){
    struct LandThing* t = &g_things[i];
    if (t->kind != THING_COLUMN || !(t->p[3] >> st.stage & 1) || g_columns_up >= COLUMNS_MAX - 8) continue;
    struct Column* c = &g_column[g_columns_up++];
    c->x = t->x;
    c->y = t->y;
    c->reach = t->p[1];
    c->bottom = 0;
    c->top = t->p[2];
    c->up = t->p[0] * 65536 / 10;
  }
}

/* Once the land has been read: everything is looked through at once. */
void things_open(void){
  walk = 0;
  next_nears = 0;
  g_nears = 0;
  columns();
  walk_on(100000);
}

/* A few things a beat, so that none costs much. */
void things_beat(void){
  walk_on(8);
  if (g_ticks % 60 == 0) columns();
}

/* A flag: its pole and its cloth, which waves, in the colour of its village. */
static void flag_draw(struct Frame* f, int i){
#ifdef FIG_FLAG
  struct LandThing* t = &g_things[i];
  int far, z = thing_z(i);
  if (!in_sight(f, t->x, t->y, z + M(12), M(16), &far) || far > M(1500)) return;
  struct FigureDraw* d = figure_add(f, FIG_FLAG, (g_beats / 7 + i) % 6, t->x, t->y, z);
  figure_turn(d, g_wind.yaw, 0, 0);
  d->paint = (short)ribbon_colour(t->p[1] < 0 ? 3 : t->p[1]);
#else
  (void)f; (void)i;
#endif
}

void things_draw(struct Frame* f){
  for (int k = 0; k < g_nears; ++k){
    int i = g_near[k];
    struct LandThing* t = &g_things[i];
    if (t->kind == THING_FLAG) flag_draw(f, i);
    else if (t->kind == THING_LAMP){
      if (g_embarked || g_time < 4 * 256 - 100) continue;
      int z = thing_z(i), far;
      if (in_sight(f, t->x, t->y, z, M(4), &far)) glow_add(f, t->x, t->y, z, t->p[1] * 256 / 100, t->p[0], GLOW_ROUND);
    } else if (t->kind == THING_FIGURE){
      int far, z = thing_z(i);
      if (t->p[0] == FIG_CRANE){
        int dx = (t->x-f->cam.x) >> 16, dy = (t->y-f->cam.y) >> 16, dz = (z-f->cam.z) >> 16;
        if (dx*dx+dy*dy+dz*dz > 700*700) continue;
      }
      if (st.stage < t->p[3] || (t->p[4] && st.stage > t->p[4]) || !in_sight(f, t->x, t->y, z, M(40), &far)) continue;
      struct FigureDraw* d = figure_add(f, t->p[0], t->p[2], t->x, t->y, z);
      figure_turn(d, t->yaw, 0, 0);
      d->scale = (short)(t->p[1] * 256 / 100);
    }
  }
}
