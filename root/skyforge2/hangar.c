/* The planes in the hangar. All of them carry the same weapons; what differs is how they fly and how much they stand. Their
 * figures have the movements of FIG_BIRD in the same order. */
#include "hangar.h"
#include "figures.h"

struct Plane g_planes[PLANES] = {
  {"MARTLET", "DOES EVERYTHING WELL.", FIG_BIRD, 256, 256, 256, ""},
  {"SHRIKE", "TURNS INSIDE ITS OWN SHADOW.", FIG_WING_B, 248, 296, 226, "WIN MISSION 4"},
  {"LANCER", "THE FASTEST THING WE HAVE.", FIG_WING_A, 288, 236, 236, "WIN MISSION 8"},
  {"BASTION", "FLIES LIKE A HOUSE. STANDS LIKE ONE.", FIG_RACE_MATCH, 236, 228, 400, "WIN MISSION 16"},
  {"SOVEREIGN", "THERE WAS ONLY EVER ONE.", FIG_RACE_FEATHER, 276, 280, 290, "WIN MISSION 23"},
  {"COMET", "BUILT FOR THE LEAGUE. MIND THE PAINT.", FIG_RACE_PAPER, 292, 250, 210, "WIN THE FIRST CUP"},
  {"VOLT", "ALL WING, NO PATIENCE.", FIG_RACE_BEE, 264, 306, 196, "WIN THE SECOND CUP"},
  {"PRISM", "THEY SAY IT IS NOT ALLOWED.", FIG_RACE_SEED, 300, 270, 200, "WIN THE THIRD OR FOURTH CUP"},
};

short g_paints[PAINTS] = {-1, 0x23D, 0xC72, 0x2CF, 0x4A4, 0x828, 0x223, 0x9DF};

/* Whether it stands in the hangar. */
int plane_open(int i){ return i == 0 || st.planes >> i & 1; }

void hangar_take(void){
  struct Plane* p = &g_planes[plane_open(st.plane & 7) ? st.plane & 7 : 0];
  me.bird.quick = p->quick;
  me.bird.nimble = p->nimble;
  me.armour = p->armour;
  me.fig = p->fig;
}
