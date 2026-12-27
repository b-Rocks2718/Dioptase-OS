/* THE OLD RING: what only happens here (region.h). The two ways that leave the Straight are closed until the
 * last round is over, the round itself after it; while the old lamps burn the stands are full; and when the
 * round is over everybody whom we have met this night stands along the Straight. */
#include "region.h"
#include "night.h"
#include "things.h"
#include "figures.h"

static int cheer;                    /* how loud the stands are, 0..255 */

/* ---- Everybody ---- */

/* One of those who stand along the Straight, lamps on, and sound their horns as we come by. */
struct Guest {
  short who;                         /* RIVAL_*: is there when it has been beaten; 0: by `met` */
  short met;                         /* MET_*, -1: when there are photographs, 0: always */
  short fig;
  short at;                          /* metres along Straight.2 */
  short across;                      /* centimetres to the right of its middle */
  short turned;                      /* degrees from looking along the road */
  short horn;                        /* SFX_*, 0 none */
};
#define GUESTS 11
static struct Guest guests[GUESTS] = {
  {RIVAL_ODETTE, 0, FIG_ODETTE, 62, 640, 205, SFX_HORN_CABRIO},
  {0, 0, FIG_LANTERN, 72, 690, 90, 0},
  {RIVAL_BRAM, 0, FIG_BRAM, 92, -640, 155, SFX_HORN_PATROL},
  {0, MET_BUS, FIG_COUPLE, 104, -700, 270, 0},
  {RIVAL_HAUL, 0, FIG_HAUL, 124, 620, 200, SFX_HORN_HAUL},
  {0, 0, FIG_PEOPLE, 138, 690, 90, 0},
  {RIVAL_TWINS, 0, FIG_PIM, 152, -620, 160, SFX_HORN_MOTO},
  {RIVAL_TWINS, 0, FIG_PO, 156, -650, 150, SFX_HORN_MOTO},
  {0, -1, FIG_PHOTOGRAPHER, 176, 690, 90, 0},
  {RIVAL_VEIT, 0, FIG_VEIT, 190, 640, 205, SFX_HORN_RALLY},
  {RIVAL_SAL, 0, FIG_SAL, 214, -640, 155, SFX_HORN_BOAT},
};
static int straight;                 /* the edge */
static int before;                   /* where we were on it a beat ago, metres */
static int closes;                   /* everything is lit, and the next round is still to be closed */

static int all_there(void){ return st.rivals >> RIVAL_SEVEN & 1; }

static int comes(struct Guest* g){
  if (g->who) return st.rivals >> g->who & 1;
  return !g->met || (g->met < 0 ? st.photos != 0 : met(g->met));
}

/* Their horns, one after the other; and nobody drives into them. */
static void guests_beat(void){
  struct Car* c = &me.car;
  int at = c->at.edge == straight ? c->at.along >> 16 : -1;
  if (at >= 0 && before >= 0) for (int i = 0; i < GUESTS; ++i){
    struct Guest* g = &guests[i];
    if (g->horn && comes(g) && (before < g->at - 6) != (at < g->at - 6)) audio_effect(g->horn, 210);
  }
  before = at;
  if (at < 50 || at > 226) return;
  int most = CM(440);
  if (c->at.across > most) c->at.across = fx_toward(c->at.across, most, CM(9));
  if (c->at.across < -most) c->at.across = fx_toward(c->at.across, -most, CM(9));
}

static void guests_draw(struct Frame* f){
  int side;
  for (int i = 0; i < GUESTS; ++i){
    struct Guest* g = &guests[i];
    if (!comes(g)) continue;
    struct Spot s;
    s.edge = straight;
    s.along = M((int)g->at);
    s.across = CM((int)g->across);
    s.over = 0;
    s.yaw = DEGREES((int)g->turned) & ANGLE_MASK;
    int gap = road_gap(&me.car.at, &s, &side);
    if (gap == ROAD_FAR || gap < -M(12) || gap > M(190)) continue;
    int near = gap < M(70);
    int pose = g->fig == FIG_LANTERN ? figure_wave(FIG_LANTERN, LANTERN_WAVE, g_beats >> 4) : g->fig == FIG_PEOPLE ? figure_wave(FIG_PEOPLE, near ? PEOPLE_CHEER : PEOPLE_WARM, g_beats >> 4)
               : g->fig == FIG_COUPLE ? figure_pose(FIG_COUPLE, near ? COUPLE_LOOK : COUPLE_SIT) : g->fig == FIG_PHOTOGRAPHER ? figure_wave(FIG_PHOTOGRAPHER, PHOTOGRAPHER_WAVE, g_beats >> 4) : 0;
    /* The first two lamps of every car are those in front. */
    unsigned lamps = !g->who ? 0xFFFFFFFF : near && (g_beats / 9 + i) & 1 ? 0 : 3;
    road_draw(f, g->fig, pose, &s, lamps);
  }
}

/* One has come in: everything of our own as it is at the beginning. */
void ring_open(void){
  int over = st.rivals >> RIVAL_SEVEN & 1;
  thing_tell("fork_left", over);
  thing_tell("fork_left_2", over);
  thing_tell("fork_right", over);
  thing_tell("ring_end", st.stage >= 9 || !over);
  cheer = closes = 0;
  straight = region_edge("Straight.2");
  before = -1;
}

/* Once a beat, after everybody has moved. */
void ring_beat(void){
  struct Rival* r = &g_rival;
  if (r->who == RIVAL_SEVEN && r->phase == PHASE_BEATEN && r->beats == 2){
    thing_tell("fork_left", 1);
    thing_tell("fork_left_2", 1);
    thing_tell("fork_right", 1);
    closes = 1;
    night_force(HOUR_DAWN, 60 * 24);
  }
  if (closes){
    /* Whoever has lit the last lamp just behind the fork goes round once more: not before their noses. */
    char* name = region_name(g_region.edges[me.car.at.edge].name);
    int at = me.car.at.along >> 16;
    if (!(name[0] == 'S' && name[9] >= '3') && !(name[0] == 'G' && at < 150)){
      thing_tell("ring_end", 0);
      closes = 0;
    }
  }
  if (r->who == RIVAL_SEVEN && r->phase == PHASE_BEATEN && r->warn == WARN_RIGHT) radio_tell("ring_fork");
  /* The round is six lamps long; with each of them it gets lighter. */
  if (rival_duel() && r->who == RIVAL_SEVEN && r->hurt == 39 && r->lamps == 3) night_force(HOUR_DAWN, 60 * 90);
  /* Too early: the road is found, but nobody is there yet. */
  if (st.stage < 9 && !st.year && (st.rivals & 126) != 126 && me.car.at.edge == straight && me.car.at.along > M(120)) radio_tell("ring_empty");
  cheer = fx_toward(cheer, me.old * 12, 3);
  if (g_beats % 4 == 0) audio_hum(HUM_CROWD, cheer);
  if (g_beats % 16 == 0 && night_hour() == HOUR_DAY){
    int open = me.car.lie.sample->room != ROOM_TUNNEL && me.car.lie.sample->room != ROOM_HALL ? 1 : 0;
    audio_hum(HUM_BIRDS, open * (me.car.v < SPEED(45) ? 120 : 65));
    audio_hum(HUM_CICADAS, open * 95);
    audio_hum(HUM_TRACTOR, open * 80);
  }
  if (st.stage < 9 && (all_there() || (r->who == RIVAL_SEVEN && r->phase == PHASE_BEATEN))) guests_beat();
}

/* Figures, glows and strokes of our own for a picture. */
void ring_draw(struct Frame* f){
  /* The bridge that is gone shows for a moment to whoever comes near it, and as long as the other one is on it;
   * it carries us only in the light of our own lamps. */
  char* here = region_name(g_region.edges[me.car.at.edge].name);
  int near = here[0] == 'W' && me.car.at.along > M(1720) && g_beats % 80 < 16;
  if (g_rival.who == RIVAL_SEVEN && g_rival.phase == PHASE_DUEL && region_name(g_region.edges[g_rival.car.at.edge].name)[0] == 'B') near = 1;
  if (near && st.parts & PART_OLD_LAMPS) f->scene.old = (unsigned char)fx_max(f->scene.old, 9);
  if (st.stage < 9 && (all_there() || (g_rival.who == RIVAL_SEVEN && g_rival.phase == PHASE_BEATEN))) guests_draw(f);
}
