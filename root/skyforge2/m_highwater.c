/* High Water. The first column has stopped to drink in the old stream bed, right under the lake. The lake does the shooting
 * once its rim gives way: a wall of water runs down the bed and takes along whoever stands there. The three in front get out
 * by the road to the north, and more come down that road afterwards. */
#include "mission.h"
#include "water.h"
#include "audio.h"
#include "spark.h"
#include "stamp.h"

#define COLUMN 8
#define RESERVES 6
#define QUICK 3                      /* so many of the column get out of the bed in time */
#define DRINKS (45*60)               /* beats until they have had enough and move on */
#define WAVE_STEP 20                 /* sixteenths of a metre a beat: 75 m/s */
#define RIM_X 1802
#define RIM_Y 4062
#define WAVE_FROM 1786
#define WAVE_TO 2420                 /* where it is no longer a wave: from there on the water finds its own way */
#define WAVE_WIDE 15                 /* cells to either side of the middle of the bed */

/* The bed from the rim to the pond: the middle, and how high the wave stands there, over the datum. */
#define BED_POINTS 7
static short bed_x[BED_POINTS] = {1786,1905,2020,2160,2300,2360,2424};
static short bed_y[BED_POINTS] = {4062,4036,3985,3992,4012,4006,3990};
static short bed_z[BED_POINTS] = {375,373,363,354,343,337,329};

static int silenced;                 /* spires, a bit each */
static int gone;                     /* of the column, whichever way */
static int stopped;                  /* of the reserves */
static int drowned;
static int spill;                    /* 1: the rim is broken */
static int wave;                     /* where the front is, sixteenths of a metre to the east; 0: it does not run */
static int patrols;
static int patrol;                   /* when the next one comes */
static int column[COLUMN];           /* the last one first, NONE */
static int spire[2];

/* A value of the bed at x metres, from one of its two tables, 16 times as large. */
static int along(short* table, int x){
  int k = 0;
  while (k < BED_POINTS-2 && x > bed_x[k+1]) ++k;
  return table[k]*16+(table[k+1]-table[k])*16*(x-bed_x[k])/(bed_x[k+1]-bed_x[k]);
}

/* Those of the column who are left: in the bed as long as the lake is whole, else on the road by which they got out. */
static void line_up(void){
  for (int i = 0; i < COLUMN; ++i){
    column[i] = NONE;
    if (i < gone) continue;
    int kind = i%3 == 2 ? KIND_TRUCK : KIND_TANK;
    int x = 2016+i*27, y = along(bed_y,x)/16+(i&1 ? 9 : -9), yaw = i&1 ? -76 : 82;
    if (spill){ x = 2560+(i-gone)*46; y = 4505; yaw = 0; }
    column[i] = unit_new(kind,SIDE_FOE,0,M(x),M(y),DEGREES(yaw));
    unit_fire(column[i],0);
  }
}

#define BANK_LONG 34                 /* metres to either side of the middle of the rim, */
#define BANK_WIDE 9                  /* and across it: the soft piece that is pale */

/* The place where the rim is weak shows from afar: a pale bank in the green. */
static void bank(void){
  for (int y = RIM_Y-BANK_LONG; y <= RIM_Y+BANK_LONG; y += 4) for (int x = RIM_X-BANK_WIDE; x <= RIM_X+BANK_WIDE; x += 4){
    int at = LAND_AT(x/4,y/4);
    if (g_water[at]) continue;
    g_cover[at] = COVER_STONE_WHITE;
    stamp_gone(at);
  }
  land_dirty((RIM_X-BANK_WIDE)/4,(RIM_Y-BANK_LONG)/4,(RIM_X+BANK_WIDE)/4,(RIM_Y+BANK_LONG)/4);
  land_changed((RIM_X-BANK_WIDE)/4,(RIM_Y-BANK_LONG)/4,(RIM_X+BANK_WIDE)/4,(RIM_Y+BANK_LONG)/4);
}

/* What has been reached stays reached: whoever falls meets only those who were left, and the land as it was. */
void highwater_open(void){
  mission.middle[0] = 2000;
  mission.middle[1] = 4090;
  mission.far = 1950;
  if (!mission.beats){
    silenced = gone = stopped = drowned = spill = 0;
    bank();
  }
  wave = patrols = patrol = 0;
  if (mission.phase < 2) line_up();
}

/* The column runs. Whoever stands far enough down the bed takes the road out of it, through the pass and into the open valley behind it, the others only the way that they know. */
static void scatter(void){
  int way[10];
  for (int i = 0; i < COLUMN; ++i){
    int t = unit_target(column[i]);
    if (t == NONE) continue;
    int out = i >= COLUMN-QUICK, n = 0;
    if (g_target[t].x < M(2280)){ way[n++] = M(2300); way[n++] = M(4012); }
    if (g_target[t].x < M(2340)){ way[n++] = M(2356); way[n++] = M(4008); }
    if (out){
      way[n++] = M(2390); way[n++] = M(4100);
      way[n++] = M(2390); way[n++] = M(4470);
      way[n++] = M(2560+(i-COLUMN+QUICK)*46); way[n++] = M(4505);
    } else { way[n++] = M(2560); way[n++] = M(3900); }
    unit_route(column[i],way,n/2,out ? 27+(COLUMN-i) : 13,0);
  }
}

/* A crater in the soft middle of the rim is enough: the lake tears out the rest of it. The land gets its trench at once, so
 * that the water has somewhere to go. */
static void breach(void){
  int cut = 0;
  for (int j = -7; j <= 7; ++j) if (g_ground[LAND_AT(RIM_X/4,RIM_Y/4+j)] < HEIGHT(375)) cut = 1;
  if (!cut) return;
  spill = 1;
  for (int x = 438; x <= 476; ++x){
    int middle = along(bed_y,fx_max(x*4,WAVE_FROM))/64;
    for (int j = -9; j <= 9; ++j){
      int at = LAND_AT(x,middle+j);
      int floor = HEIGHT(366)-fx_max(0,x-450)*9+fx_max(0,fx_abs(j)-4)*40;
      if (floor < g_ground[at]) g_ground[at] = (unsigned short)floor;
    }
  }
  land_dirty(438,998,476,1026);
  land_changed(438,998,476,1026);
  water_wake(438,998,476,1026);
  wave = WAVE_FROM*16;
  scatter();
  audio_effect(SFX_WALL_BREAK,255);
  for (int j = -1; j <= 1; ++j){
    fx_burst(BLAST_LARGE,M(RIM_X+8),M(RIM_Y+j*24),M(382),0,0,0);
    spark_burst(M(RIM_X+14),M(RIM_Y+j*20),M(378),PER_BEAT(3000),14,100,460,0xFFE,SPARK_SPRAY);
  }
  mission_watch(1900,4040,372,350);
}

/* One more row of cells lies under the wave. It stands as high in all of them, as far as the banks let it. */
static void pour(int cx){
  int middle = along(bed_y,cx*4+2)/64, crest = along(bed_z,cx*4+2)*(HEIGHT(1)/16);
  int low = middle, high = middle;
  for (int side = -1; side <= 1; side += 2) for (int j = side > 0; j <= WAVE_WIDE; ++j){
    int y = middle+side*j, at = LAND_AT(cx,y), deep = crest-g_ground[at];
    if (deep <= 0) break;
    if (g_water[at] < deep) g_water[at] = (unsigned short)deep;
    g_from[at] = FROM_WATER(1);
    g_flow[at] = (unsigned)(deep*7) << 16;
    g_damp[at] = 255;
    low = fx_min(low,y);
    high = fx_max(high,y);
  }
  land_dirty(cx,low,cx,high);
  water_changed(cx,low,cx,high);
  water_wake(cx,low,cx,high);
}

/* The wall of water runs down the bed with foam on its brow. Whoever it reaches goes along with it and counts at once. */
static void flood(void){
  if (!wave) return;
  int from = wave/64;
  wave += WAVE_STEP;
  for (int cx = from+1; cx <= wave/64; ++cx) pour(cx);
  int x = wave/16, y = along(bed_y,x)/16, z = along(bed_z,x)*(M(1)/16);
  int off = spark_about(34);
  if (mission.since%3 == 0) spark_new(M(x),M(y+off),z-M(1),PER_BEAT(1900),spark_about(PER_BEAT(500)),PER_BEAT(500+spark_random(700)),42,750+spark_random(700),0xFFE,SPARK_PUFF);
  if (!(mission.since&3)) spark_burst(M(x+3),M(y-off),z-M(3),PER_BEAT(1500),5,60,420,0xFFF,SPARK_SPRAY);
  if (me.leads == LEADS_WATCH){
    me.watch_at[0] = M(fx_max(x+30,1880));
    me.watch_at[1] = M(y);
    me.watch_at[2] = z;
  }
  for (int i = 0; i < COLUMN; ++i){
    int t = unit_target(column[i]);
    if (t == NONE) continue;
    struct Target* b = &g_target[t];
    if (b->x > M(x+5) || b->x < M(x-60) || fx_abs(b->y-M(y)) > M(46)) continue;
    int at = land_at(b->x >> CELL_SHIFT,b->y >> CELL_SHIFT);
    if (!g_water[at]) continue;
    if (!drowned) say(HUD_MAGPIE,"OH, LOOK AT IT GO.");
    ++drowned;
    unit_sweep(column[i],PER_BEAT(3300),PER_BEAT(spark_about(300)));
    column[i] = NONE;
  }
  if (x >= WAVE_TO) wave = 0;
}

/* The reserve comes down from the north one vehicle at a time. */
static void reserve(void){
  int way[4] = {M(2390),M(4100),M(2356),M(4008)};
  for (int j = stopped; j < RESERVES; ++j){
    int u = unit_new(j%3 == 2 ? KIND_TRUCK : KIND_TANK,SIDE_FOE,0,M(2390),M(4240+(j-stopped)*42),DEGREES(-90));
    unit_route(u,way,2,14,0);
  }
  goal_mark(KIND_TANK,1);
  goal_mark(KIND_TRUCK,1);
}

/* When the wave has passed two patrols come to look what has happened, one from either end of the valley, and Magpie meets
 * them. A gun stands beside the pond. None of them is what we have come for. */
static void valley(void){
  if (wave || patrols == 2 || mission.since < patrol || flyers_left(SIDE_FOE)) return;
  if (!patrols){
    unit_new(KIND_FLAK,SIDE_FOE,0,M(2510),M(3870),DEGREES(150));
    int a = flyer_new(KIND_WING,SIDE_US,1640,4010,485,0);
    flyer_name(a,NAME_MAGPIE);
    flyer_order(a,ORDER_FREE,NONE,0);
  }
  flyer_squad(KIND_SPARROW,SIDE_FOE,patrols ? 2 : 3,patrols ? 1660 : 2820,
              patrols ? 3940 : 4160,500,DEGREES(patrols ? 8 : 185),ORDER_FREE,NONE,NULL);
  ++patrols;
  patrol = mission.since+15*60;
}

/* Everything that belongs to the column and to the water, in the first two phases. */
static void lake(void){
  if (!spill && !(mission.since&7)) breach();
  int before = drowned;
  flood();
  dare_count(drowned,5);
  if (drowned >= 5 && before < 5 && mission.bonus != 1){
    mission.bonus = 1;
    mission_shout("FIVE IN ONE FLOOD");
    say(HUD_MAGPIE,"FIVE AT ONCE. THERE GOES MY RECORD.");
  }
  gone = COLUMN-units_left(KIND_TANK,SIDE_FOE)-units_left(KIND_TRUCK,SIDE_FOE);
}

/* The spires first, then the lake, then the road. */
void highwater_beat(void){
  if (mission.phase < 2) lake();
  if (!mission.phase){
    if (AT(0)){
      mission_start(580,4020,120,0);
      for (int i = 0; i < 2; ++i) spire[i] = silenced&(1 << i) ? NONE : unit_new(KIND_FLAK,SIDE_FOE,0,M(i ? 1870 : 1590),M(i ? 4190 : 3940),DEGREES(180));
      goal_mark(KIND_FLAK,1);
      goal_set(0,"SILENCE SPIRES",2);
      say(HUD_HERON,"THEY STOPPED TO DRINK. TWO SPIRES\nWATCH OVER THEM.");
    }
    for (int i = 0; i < 2; ++i) if (unit_target(spire[i]) == NONE) silenced |= 1 << i;
    goal_count(0,(silenced&1)+(silenced >> 1));
    if (goal_full(0)) mission_next();
  } else if (mission.phase == 1){
    if (AT(0)){
      mission_start(1100,4062,70,0);
      goal_set(0,"BOMB THE RIM",1);
      goal_set(1,"STOP COLUMN",COLUMN);
      goal_mark(KIND_TANK,1);
      goal_mark(KIND_TRUCK,1);
      if (!spill){
        mission_mark(0,RIM_X,RIM_Y,381,"BOMB");
        say(HUD_HERON,"THE LAKE, MARTIN. USE THE LAKE.");
      }
    }
    if (AT(9) && !spill) say(HUD_MAGPIE,arms.special[arms.which] == ARM_BOMBS ? "PUT THE RING ON THE PALE BANK.\nDROP WHEN IT TURNS GREEN." : "SWITCH TO BOMBS. PUT THE RING\nON THE PALE BANK.");
    if (mission.since == DRINKS && !spill){
      say(HUD_HERON,"THEY ARE MOVING ON. NOW, MARTIN.");
      int way[4] = {M(2356),M(4008),M(2560),M(3900)};
      for (int i = 0; i < COLUMN; ++i) unit_route(column[i],way,2,4,0);
    }
    if (spill && !goal_full(0)){
      mission_mark(0,0,0,0,NULL);
      goal_count(0,1);
      mission_points(500,"SPILLWAY");
    }
    goal_count(1,gone);
    if (spill && !wave){
      if (!patrols && gone < COLUMN) say(HUD_HERON,"SOME GOT OUT. THE ROAD NORTH.");
      valley();
    }
    if (goal_full(0) && goal_full(1)) mission_next();
  } else {
    if (AT(0)){
      mission_start(2400,4820,75,-90);
      reserve();
      goal_set(0,"STOP RESERVES",RESERVES);
      mission_mark(0,2390,4125,mission_over(2390,4125,4),"PASS");
      say(HUD_HERON,"MORE FROM THE NORTH.\nCRATER THE PASS.");
    }
    stopped = RESERVES-units_left(KIND_TANK,SIDE_FOE)-units_left(KIND_TRUCK,SIDE_FOE);
    goal_count(0,stopped);
    if (goal_full(0)){
      say_now(HUD_MAGPIE,"THE VALLEY IS CLEAR.");
      mission_won();
    }
  }
}

/* The water and the trench are the land's; the foam is made of sparks. */
/* A light at either end of the bank. */
void highwater_draw(struct Frame* f){
  if (mission.phase != 1 || spill) return;
  for (int side = -1; side <= 1; side += 2){
    int x = M(RIM_X), y = M(RIM_Y+side*(BANK_LONG+4));
    glow_add(f,x,y,land_surface(x,y)+M(5),1300+(fx_sin(g_beats*900) >> 6),0xEFF,GLOW_ROUND);
  }
}
