/* The people of the colony. They are too far down for a face: dots that move, by evening with a light. Their villages are heard
 * when one is near, and cheer whoever comes over them for the first time. */
#include "folk.h"
#include "sea_run.h"
#include "land_load.h"
#include "spark.h"

#define VILLAGES 8
static short village_thing[VILLAGES];
static int glad[VILLAGES];           /* beats left in which they run together and wave */
static char greeted[VILLAGES];       /* 1: they have done that */

/* One hears a village; whoever comes over it for the first time is cheered. */
static void village_beat(int v){
  int i = village_thing[v];
  if (i == NONE) return;
  struct LandThing* t = &g_things[i];
  int far = thing_far(i);
  int reach = t->p[1] + 500;
  audio_village(v, far < reach ? 255 - far * 255 / reach : 0);
  if (glad[v]) --glad[v];
  if (far > t->p[1] + 260) return;
  /* Only the lamps and the tune remain in the Taken Land. */
  if (greeted[v] || v == VILLAGE_OLD_LAND) return;
  greeted[v] = 1;
  glad[v] = 600;
  audio_effect(SFX_CHEER, 150);
}

/* People: each has a place that follows from its number, and goes to and fro; when they are glad they run together. */
#define PEOPLE 26
static void people_draw(struct Frame* f, int v){
  if (v == VILLAGE_OLD_LAND) return;
  int i = village_thing[v];
  if (i == NONE) return;
  struct LandThing* t = &g_things[i];
  int far;
  if (!in_sight(f, t->x, t->y, thing_z(i), M(t->p[1] + 60), &far) || far > M(900)) return;
  for (int k = 0; k < PEOPLE; ++k){
    unsigned h = (unsigned)(k * 7919 + v * 104729) * 2654435761u;
    int yaw = (int)(h & 65535), r = M(12) + (int)(h >> 16 & 1023) * (t->p[1] * 64 - 12 * 64);
    int pace = g_beats * (40 + (int)(h >> 26)) + (int)(h >> 8 & 65535);
    if (glad[v]) r = r >> 1;
    int x = t->x + BYDIR(r, fx_cos(yaw)) + BYDIR(M(9), fx_cos(pace)), y = t->y + BYDIR(r, fx_sin(yaw)) + BYDIR(M(9), fx_sin(pace * 2));
    int z = land_surface(x, y) + M(1);
    if (glad[v]) z += fx_abs(fx_sin(g_beats * 2400 + k * 9000)) * 5;
    static short coats[6] = {0x34C, 0xB63, 0x4AE, 0xEEE, 0x583, 0x74A};
    glow_add(f, x, y, z, 300, coats[k % 6], GLOW_GRAIN);
    if (g_time > 4 * 256 && k % 3 == 0) glow_add(f, x, y, z + M(1), 380, 0x37B, GLOW_ROUND);
  }
}

void folk_open(void){
  for (int v = 0; v < VILLAGES; ++v){
    village_thing[v] = (short)thing_find(THING_VILLAGE, v);
    glad[v] = 0;
    greeted[v] = 0;
  }
}

/* One village after the other, each in every eighth beat. */
void folk_beat(void){ village_beat(g_ticks & 7); }

/* Nobody is on the ground while the towns are on their ships. */
void folk_draw(struct Frame* f){
  if (!g_embarked) for (int v = 0; v < VILLAGES; ++v) people_draw(f, v);
}
