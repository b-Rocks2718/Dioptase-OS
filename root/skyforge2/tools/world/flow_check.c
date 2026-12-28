/* Integrate a single river in the game's host solver. No rendering, sand slides,
 * other springs or tide. Each run starts a new process with a pristine map. */
#include "../host/host.h"
#include "../../land_load.h"
#include "../../water.h"
#include "../../thing.h"

/* No relief windows are open during numerical tests. */
void land_changed(int a,int b,int c,int d){ (void)a; (void)b; (void)c; (void)d; }

/* Water-only redraws likewise have no renderer in the solver fixture. */
void water_changed(int a,int b,int c,int d){ land_changed(a,b,c,d); }

/* Feed only the selected spring. Its starting water level caps the supply as in game.c. */
static int supply(int id){
  for (int i = 0; i < g_land->nthing; ++i){
    struct LandThing* t = &g_things[i];
    if (t->kind != THING_SPRING || t->p[0] != id) continue;
    struct Spring* s = &g_spring[g_springs++];
    s->x = t->x >> CELL_SHIFT;
    s->y = t->y >> CELL_SHIFT;
    s->rate = t->p[1];
    s->from = id;
    int a = LAND_AT(s->x,s->y);
    s->level = g_ground[a] + g_water[a];
    return 0;
  }
  printf("flow_check: cannot find spring %d in test land\n", id);
  return 1;
}

/* Input is a list of held basin cells and cut elevations computed by flow_check.py.
 * The arrival threshold is harbour.c's, with a five minute simulation budget. */
int main(int argc, char** argv){
  if (argc != 4){ printf("usage: flow_check ROOT SPRING CUTS\n"); return 2; }
  host_root = argv[1];
  if (land_init() || land_open() || water_init()) return 1;
  land_unpack(0,LAND_BLOCKS);
  int spring = atoi(argv[2]);
  if (supply(spring)) return 1;
  int cut[3];
  void* f = fopen(argv[3],"rb");
  if (!f){ printf("flow_check: cannot open %s\n",argv[3]); return 1; }
  water_open();
  while (fread(cut,4,3,f) == 3){
    int x = cut[0], y = cut[1], a = LAND_AT(x,y);
    if (cut[2] < 0) g_from[a] = FROM_HELD;
    else {
      g_ground[a] = cut[2];
      water_wake(x,y,x,y);
    }
  }
  fclose(f);
  int t = 0;
  while (g_arrived[spring] <= 3000 && t < 300*WATER_RATE){
    /* Use all three beats per step so the solver can divide gate and transfer work freely. */
    for (int phase = 0; phase < 3; ++phase) water_beat();
    ++t;
  }
  printf("%s: %d units at %.1f s, %d awake\n",argv[3],g_arrived[spring],t/(double)WATER_RATE,g_wet_cells);
  return g_arrived[spring] <= 3000;
}
