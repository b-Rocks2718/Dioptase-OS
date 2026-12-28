/* Parts of a track that are drawn only from some places of the lap (tools/kit/trackside.py, zone): the arches under a
 * viaduct are nothing to whoever drives on it, a hall is empty air until one is before its door. What can be seen from
 * where is worked out when a track is built, but only for all of a piece and with the caution of somebody who does not
 * know the way one looks; whoever built it knows better.
 *
 * A zone is a group of faces with a thing of the kind `gate`, called zone_NAME. p2: 1 it is there only between the places,
 * 0 it is not there between them; p4 to p5 and p6 to p7 are the places, metres along the lap from its first leg. On a short
 * cut one is somewhere else: there everything is, but for what stands in its way, which is gone from p0 to p3. */
#include "gp.h"
#include "gp_moves.h"
#include "things.h"

#define ZONES 48
static short zones[ZONES];           /* the numbers of their things */
static int many;

/* Whether a name begins with zone_. */
static int named(char* name){
  char* zone = "zone_";
  while (*zone) if (*zone++ != *name++) return 0;
  return 1;
}

void zones_open(void){
  many = 0;
  for (int i = 0; i < g_region.head->nthing && many < ZONES; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind == THING_GATE && t->name >= 0 && t->chunk >= 0 && named(region_name(t->name))) zones[many++] = (short)i;
  }
}

void zones_beat(void){
  int branch;
  int at = lap_of(&me.car.at, &branch);
  if (at < 0) return;
  int metres = lap_wrap(at + g_lap.line) >> 16;
  for (int i = 0; i < many; ++i){
    struct Thing* t = &g_region.things[zones[i]];
    int within = (metres >= t->p[4] && metres < t->p[5]) || (metres >= t->p[6] && metres < t->p[7]);
    int there = within == (t->p[2] != 0);
    if (branch) there = metres < t->p[0] || metres >= t->p[3];
    chunk_show(t->chunk, there);
  }
}

void chunk_show(int chunk, int there){
  if (chunk < 0) return;
  if (there) g_hidden[chunk >> 3] &= (unsigned char)~(1 << (chunk & 7));
  else g_hidden[chunk >> 3] |= (unsigned char)(1 << (chunk & 7));
}
