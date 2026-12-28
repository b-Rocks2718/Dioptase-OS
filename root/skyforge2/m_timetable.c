/* The Centipede runs west over the high bridge, doubles back through the
 * basin, then turns towards the mole. A cut in the rail or a missing
 * bridge can cost it several segments before the next flight catches up. */
#include "mission.h"

static int saved;
static int flights;
static int head;

/* A segment keeps its place in the line when a neighbour is lost. */
static int segment(int j){ return unit_target(camp_unit(CAMP_RAIL,KIND_TRAIN,j)); }

/* The original straight, with the direction of travel reversed on the
 * high crossing. On a retry leave gaps for the segments already destroyed
 * before this checkpoint. No section of the road is ever repaired. */
void timetable_open(void){
  mission.middle[0] = 2790;
  mission.middle[1] = 2050;
  mission.far = 3120;
  if (!mission.beats) saved = 255;
  int phase = mission.phase;
  for (int j = 0; j < 8; ++j){
    if (!(saved & (1<<j))) continue;
    int u = camp_call(CAMP_RAIL,SIDE_FOE,KIND_TRAIN,j);
    int t = unit_target(u);
    if (t == NONE) continue;
    /* Only the leading battery covers the low pass. The reserve guns
     * near the tail come on when the escort clears the basin. */
    if (phase != 2 && j > 1) unit_fire(u,0);
    if (!phase) unit_rejoin(u,M(2140+45*j),M(2410));
    else unit_rejoin(u,M((phase == 1 ? 1800 : 3590)-45*j),M(1640));
    int hp = !j ? 108 : j == 2 || j == 5 ? 25 : 30;
    g_target[t].hull = g_target[t].hull_most = hp;
  }
  head = segment(0);
  int a = flyer_new(KIND_WING,SIDE_US,phase == 2 ? 3280 : 1540,1790,390,0);
  flyer_name(a,NAME_WREN);
  flyer_order(a,ORDER_FREE,NONE,0);
  for (int j = 0; j < 2; ++j) camp_call(CAMP_RAIL,SIDE_FOE,KIND_BRIDGE,j);
  if (phase != 2) camp_call(CAMP_RAIL,SIDE_FOE,KIND_FLAK,0);
}

/* Save only at the crossing. Losses during a failed attempt can be
 * replayed, but a previous goal never has to be completed twice. */
static void onward(void){
  saved = 0;
  for (int j = 0; j < 8; ++j) if (segment(j) != NONE) saved |= 1<<j;
  mission_next();
}

/* Intercept across the line of travel. The first pair of Needles comes
 * over the ridge from the west. Subsequent waves lead the chase east. */
static void escort(int kind, int n, int x, int y, int yaw){
  flyer_squad(kind,SIDE_FOE,n,x,y,mission_over(x,y,173),DEGREES(yaw),ORDER_FREE,NONE,NULL);
  goal_mark(kind,mission.phase < 2);
  ++flights;
}

/* Keep a visible trail to the first surviving segment, even on a long
 * chase across the salt flat. Each fuel cell destroys both neighbours. */
static int track(void){
  int count = 0;
  int fuel = segment(2) != NONE || segment(5) != NONE;
  for (int j = 0; j < 8; ++j){
    int t = segment(j);
    if (t == NONE) continue;
    struct Target* q = &g_target[t];
    if (!count && !(mission.since&7)) mission_mark(2,q->x>>16,q->y>>16,q->z>>16,"HEAD");
    if (mission.phase == 2 || (mission.phase == 1 && fuel && (j == 2 || j == 5)))
      q->bits |= TARGET_GOAL | (mission.phase == 1 ? TARGET_FOCUS : 0);
    ++count;
  }
  if (!count) mission_mark(2,0,0,0,NULL);
  return count;
}

/* The escort is a real threat even after a perfect demolition. An early
 * derailment skips the chase as soon as the bridge is clear of fighters. */
void timetable_beat(void){
  for (int i = 0; i < g_events; ++i){
    struct Event* e = &g_event[i];
    if (e->what == EVENT_DOWN && e->a == head && e->kind == KIND_TRAIN){
      mission.bonus = e->how == HOW_WALL ? 1 : -1;
      head = NONE;
      /* The moment for which one has bombed the bridge: it is seen, wherever one is by now. */
      if (mission.bonus > 0){
        mission_watch(e->x >> 16,e->y >> 16,e->z >> 16,150);
        say_now(HUD_MAGPIE,"THERE GOES THE HEAD.\nAND THE REST COMES AFTER IT.");
      }
    }
    /* A bridge that is down needs no mark any more, and whoever has flown on is told. */
    if (e->what == EVENT_DOWN && e->kind == KIND_BRIDGE){
      if (hud.mark[0].text && fx_abs((e->y >> 16)-hud.mark[0].y) < 200) mission_mark(0,0,0,0,NULL);
      say_now(HUD_MAGPIE,"BRIDGE DOWN. NOW LET IT COME.");
      mission_deed(e->x >> 16,e->y >> 16,e->z >> 16);
    }
  }
  if (AT(0)) flights = 0;
  int n = track();
  /* Without a train there is no hurry any more, but its escort still wants to be fought. */
  if (!n && mission.phase < 2) mission_clock(0,NULL);
  if (!n && !flyers_left(SIDE_FOE) && (mission.phase || goal_full(0))){
    say_now(HUD_MAGPIE,"EIGHT PIECES. NONE MOVING.");
    mission_won();
    return;
  }
  if (!mission.phase){
    if (AT(0)){
      mission_start(2250,1760,105,137);
      mission_clock((g_skill < 100 ? 150 : 115)*60,"ESCAPES");
      goal_set(0,"ESCORT",13);
      mission_mark(0,1340,2410,235,"BRIDGE");
      escort(KIND_SPARROW,5,1770,2210,-48);
      say(HUD_HERON,"BREAK THE ESCORT. THE CENTIPEDE\nIS HEADING FOR THE MOLE.");
    }
    static int told;                 /* once is enough, and the second time one is just about to bomb it */
    if (AT(5) && hud.mark[0].text && !told) say(HUD_MAGPIE,"TAKE OUT A BRIDGE. LET THE HEAD\nFALL INTO THE GAP.");
    if (AT(5)) told = 1;
    if (flyers_left(SIDE_FOE) <= 1){
      if (flights == 1) escort(KIND_DART,3,690,2360,0);
      else if (flights == 2) escort(KIND_SPARROW,5,1090,1550,75);
    }
    goal_count(0,(flights == 1 ? 5 : flights == 2 ? 8 : 13)-flyers_left(SIDE_FOE));
    if (goal_full(0) && n) onward();
  } else if (mission.phase == 1){
    if (AT(0)){
      mission_start(760,1740,105,-8);
      mission_clock((g_skill < 100 ? 170 : 145)*60,"ESCAPES");
      goal_set(0,"FUEL CELLS",2);
      goal_set(1,"CLEAR BASIN",7);
      mission_mark(0,1340,1640,222,"BRIDGE");
      escort(KIND_SPARROW,5,1970,1770,180);
      say(HUD_HERON,"THE TWO BRIGHT SEGMENTS CARRY FUEL.\nSHOOT THOSE FIRST.");
    }
    if (flights == 1 && flyers_left(SIDE_FOE) <= 1) escort(KIND_DART,2,3230,1540,170);
    goal_count(0,(segment(2) == NONE)+(segment(5) == NONE));
    goal_count(1,(flights == 1 ? 5 : 7)-flyers_left(SIDE_FOE));
    if (goal_full(0) && goal_full(1)) onward();
  } else {
    if (AT(0)){
      unit_fire(camp_unit(CAMP_RAIL,KIND_TRAIN,4),1);
      unit_fire(camp_unit(CAMP_RAIL,KIND_TRAIN,7),1);
      mission_start(3060,1670,110,0);
      mission_clock((g_skill < 100 ? 150 : 115)*60,"MOLE");
      goal_set(0,"SEGMENTS",8);
      mission_mark(0,5020,2400,268,"MOLE");
      escort(KIND_SPARROW,4,4260,1860,182);
      say(HUD_HERON,"LAST BEND. STOP THE HEAD BEFORE\nIT TURNS NORTH.");
    }
    if (flights == 1 && n && flyers_left(SIDE_FOE) <= 1) escort(KIND_DART,g_skill < 160 ? 2 : 3,4780,2310,215);
    goal_count(0,8-n);
    if (!n && flyers_left(SIDE_FOE) && !hud.goal[1].text) goal_set(1,"CLEAR THE MOLE",flyers_left(SIDE_FOE));
    /* They count only when nothing else is left. */
    if (!n){
      goal_mark(KIND_SPARROW,1);
      goal_mark(KIND_DART,1);
      goal_count(1,hud.goal[1].need-flyers_left(SIDE_FOE));
    }
  }
  if (n && !mission_time() && mission.since >= 0){
    if (mission.phase == 2) mission_failed("THE MOLE FELL");
    else mission_failed("CENTIPEDE ESCAPED");
  }
}

/* Ground units draw the covered gallery, trestles and the moving segments. */
void timetable_draw(struct Frame* f){ (void)f; }
