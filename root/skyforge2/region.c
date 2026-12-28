/* The regions: which one we are in, its music, its name when one first comes there; and the table of what only happens in
 * each of them (region.h). */
#include "region.h"
#include "land_load.h"
#include "hud.h"
#include "giant.h"
#include "scene.h"
#include "course.h"

#define REGION_NEAR 700              /* metres beyond its edge within which its own beats run */
#define REGION_SEEN 2200

/* What a region of the land does of its own; any of the three may be missing. */
struct Region {
  void (*open)(void);
  void (*beat)(void);
  void (*draw)(struct Frame* f);
};
static struct Region table[REGIONS];
static short pieces[REGIONS] = {MUSIC_DOWNS, MUSIC_HARBOUR, MUSIC_FLATS, MUSIC_ROCKS, MUSIC_LAST_SEA, MUSIC_FUNNELS, MUSIC_STRIPES, MUSIC_OLD_LAND, 0, MUSIC_FLATS};

/* The compiler takes no functions in tables, so they are written in at the start. */
static void introduce(int r, void (*open)(void), void (*beat)(void), void (*draw)(struct Frame* f)){
  table[r].open = open;
  table[r].beat = beat;
  table[r].draw = draw;
}

static short place[REGIONS];         /* its large place in g_places, NONE */
static int here;
static int stays;                    /* beats that we have been in it */
static int named;                    /* bits: whose names have been shown */

int region_here(void){ return here; }

/* Metres from us to the edge of a region, negative inside. The Last Sea spans the whole width of the map. */
static int edge_far(int r){
  if (r == REGION_SEA) return (me.bird.y >> 16) - 1200;
  if (r == REGION_LAST_SEA) return fx_abs((me.bird.y >> 16) - 5540) - 410;
  struct LandPlace* p = &g_places[place[r]];
  return fx_hypot((p->x << 16) - me.bird.x, (p->y << 16) - me.bird.y) / 65536 - p->reach;
}

void regions_open(void){
  introduce(REGION_FLATS, flats_open, flats_beat, flats_draw);
  introduce(REGION_LAST_SEA, lastsea_open, lastsea_beat, lastsea_draw);
  introduce(REGION_FUNNELS, funnels_open, funnels_beat, funnels_draw);
  introduce(REGION_STRIPES, stripes_open, stripes_beat, stripes_draw);
  introduce(REGION_OLD_LAND, oldland_open, oldland_beat, oldland_draw);
  /* The harbour starts the tide even while our plane is elsewhere. */
  introduce(REGION_SEA, NULL, sea_beat, sea_draw);
  for (int r = 0; r < REGIONS; ++r){
    place[r] = NONE;
    for (int i = 0; g_land && i < g_land->nplace; ++i) if (g_places[i].region == r && g_places[i].size == 2) place[r] = (short)i;
    if (table[r].open) table[r].open();
  }
  here = REGION_DOWNS;
  stays = 0;
  named = 0;
}

/* Music and name of the region we are in; the beats of all that are near. */
void regions_beat(void){
  /* The nearest one counts; one has to be clearly in another before that is so. */
  if (g_ticks % 30 == 0){
    int best = here, least = place[here] == NONE ? 100000 : edge_far(here) - 90;
    for (int r = 0; r < REGIONS; ++r) if (place[r] != NONE && r != here){
      int far = edge_far(r);
      if (far < least){
        least = far;
        best = r;
      }
    }
    if (best != here){
      here = best;
      stays = 0;
    }
  }
  if (++stays == 90 && !giant_fights() && g_mode == MODE_FREE) audio_music(me.bird.z > M(1500) ? MUSIC_HIGH_SKY : pieces[here]);
  /* Its name, once in a flight, when we are really there. */
  if (stays > 150 && place[here] != NONE && !(named >> here & 1) && edge_far(here) < 0 && !scene_runs() && !giant_fights() && !me.title && g_mode == MODE_FREE){
    named |= 1 << here;
    hud_place(place[here]);
  }
  for (int r = 0; r < REGIONS; ++r) if (table[r].beat && place[r] != NONE && edge_far(r) < REGION_NEAR) table[r].beat();
}

void regions_draw(struct Frame* f){
  for (int r = 0; r < REGIONS; ++r) if (table[r].draw && place[r] != NONE && edge_far(r) < REGION_SEEN) table[r].draw(f);
}
