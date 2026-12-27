/* THE COAST: what only happens here (region.h). The train on the viaduct beside ours, a lighthouse that
 * waits for something, the dog of the village, somebody in the tunnel (kit.c), gulls while there is light. */
#include "region.h"
#include "kit.h"
#include "figures.h"
#include "figure_format.h"
#include "night.h"

#define COACHES 6
#define COACH_LONG CM(1300)
static int railway;                  /* its edge, NONE */
static int comes;                    /* the thing on our road from which on it sets out */
static int train;                    /* where its nose is, 16.16 m along the railway; below 0: not on its way */
static int hoots;                    /* beats left of its answer to our lamps */
static int ridge;                    /* the edge of the road up there */

/* The train sets out when we reach the viaduct and keeps beside us as long as its rails do. */
static void train_beat(void){
  if (railway < 0 || comes < 0) return;
  struct Thing* t = &g_region.things[comes];
  int length = edge_length(railway);
  if (train < 0){
    if (me.car.at.edge == t->edge && fx_abs(TO_UNITS(me.car.at.along) - t->along) < UNITS_PER_M * 4 && fx_cos(me.car.course) > 0) train = M(4);
    return;
  }
  /* A little slower than we are, so that its lamps, its people and its nose go by. */
  train += fx_clamp(me.car.v - SPEED(9), SPEED(38), SPEED(60));
  if (hoots) hoots -= 1;
  if (me.flash == 24 && !hoots){
    hoots = 90;
    audio_effect(SFX_HORN_HAUL, 200);
  }
  struct Spot s;
  struct Lie lie;
  s.edge = railway;
  s.along = fx_min(train - COACH_LONG * 2, length);
  s.across = s.over = s.yaw = 0;
  road_lie(&lie, &s);
  int far = fx_near_hypot(lie.x - me.car.lie.x, lie.y - me.car.lie.y) >> 16;
  if (g_beats % 4 == 0) audio_hum(HUM_TRAIN, far < 200 ? 255 - far * 255 / 200 : 0);
  if (train > length + COACH_LONG * (COACHES + 1)){
    train = -1;
    audio_hum(HUM_TRAIN, 0);
  }
}

/* ---- The lighthouse ---- */

/* It is painted on the horizon (tools/pictures/rings.py), so it lies in the same direction from everywhere;
 * its light is hung up there, too, so far away that whatever is nearer hides it. It is dark, and now and
 * then its lamp tries, twice, as if it called. It wants to be answered three times. */
#define HOUSE_YAW 22590              /* from the east against the sun, 65536 to the turn */
#define HOUSE_FAR 2300               /* metres */
#define HOUSE_HIGH 640
#define CALLS_EVERY 460              /* beats */
#define ANSWERS 3
static int answers;                  /* how often we have flashed at it in good time */
static int answered;                 /* beats since the last one */
static int burns;                    /* beats since it burns, 0 not */

static void house_beat(void){
  if (burns){
    burns += 1;
    /* A low note when one of its two beams goes over us. */
    if (g_beats % 4 == 0){
      int past = fx_abs(fx_turn((g_beats * 118 & (ANGLE_HALF - 1)), HOUSE_YAW));
      past = fx_min(past, ANGLE_HALF - past);
      audio_hum(HUM_CLOCKWORK, me.car.lie.sample->room == ROOM_TUNNEL ? 0 : fx_max(62 - past / 90, 0));
    }
  }
  answered += 1;
  if (burns || night_hour() == HOUR_DAY) return;
  if (answered > 700) answers = 0;
  if (me.flash != 25 || me.car.lie.sample->room == ROOM_TUNNEL) return;
  /* Did we look that way? */
  int a[3];
  int r[3];
  lie_axes(&me.car.lie, me.car.at.yaw, a, r);
  if (fx_abs(fx_turn(fx_atan2(a[1], a[0]), HOUSE_YAW)) > DEGREES(42) || answered < 20) return;
  answered = 0;
  answers += 1;
  audio_effect(SFX_FLASH_ANSWER, 120);
  if (answers < ANSWERS) return;
  burns = 1;
  meet(MET_LIGHTHOUSE);
  radio_tell("coast_light");
}

static void house_draw(struct Frame* f){
  if (g_hour.haze_far < 210 || night_hour() == HOUR_DAY) return;
  struct Camera* eye = &f->scene.cam;
  int lamp[3];
  lamp[0] = eye->x + BYDIR(M(HOUSE_FAR), fx_cos(HOUSE_YAW));
  lamp[1] = eye->y + BYDIR(M(HOUSE_FAR), fx_sin(HOUSE_YAW));
  lamp[2] = eye->z + M(HOUSE_HIGH);
  if (!burns){
    /* It calls: two short ones; and as often as it has been answered, at once. */
    int k = g_beats % CALLS_EVERY;
    int on = (k < 9 || (k > 22 && k < 31)) || (answers && answered < answers * 20 && answered % 20 < 10);
    if (on) glow_add(f, lamp[0], lamp[1], lamp[2], 16000, answers ? 0x9DF : 0x69A, GLOW_ROUND, 0);
    return;
  }
  int turn = g_beats * 118 & ANGLE_MASK;
  int bright = fx_min(burns / 4, 16);
  for (int side = 0; side < 2; ++side){
    /* Two beams, one behind the other; they swing past us. */
    int a = turn + side * ANGLE_HALF;
    int end[3];
    end[0] = lamp[0] + BYDIR(M(1500), fx_cos(a));
    end[1] = lamp[1] + BYDIR(M(1500), fx_sin(a));
    end[2] = lamp[2];
    stroke_add(f, lamp, end, 9000, dimmed(0x245, bright));
    int to_us = fx_abs(fx_turn(a, HOUSE_YAW + ANGLE_HALF));
    if (to_us < DEGREES(9)) glow_add(f, lamp[0], lamp[1], lamp[2], 30000 - to_us * 8, dimmed(0xCFF, bright), GLOW_ROUND, 0);
  }
  glow_add(f, lamp[0], lamp[1], lamp[2], 15000, dimmed(0xADF, bright), GLOW_ROUND, 0);
}

/* ---- Afterwards ---- */

/* Beaten, she has driven down to the white wall and looks at what they show there. Asked with a flash she
 * answers with her lamps, and once she says something. */
static void guest_beat(void){
  static int answered_before;
  int now = thing_open("odette.cinema");
  if (now && !answered_before && me.flash) radio_tell("odette_film");
  answered_before = now;
}

/* ---- The dog of the village ---- */

#ifdef FIG_DOG
static struct Spot dog;
static int street;                   /* the edge it lives on */
static int home;                     /* where it sits */
static int runs;                     /* beats, 0: it sits */

static void dog_open(void){
  street = region_edge("Old_road.0");
  int i = region_thing("tape_coast");
  home = i < 0 ? 0 : FROM_UNITS(g_region.things[i].along) - M(70);
  if (i >= 0) street = g_region.things[i].edge;
  dog.edge = street;
  dog.along = home;
  dog.across = CM(330);
  dog.over = 0;
  dog.yaw = ANGLE_QUARTER * 3;
  runs = 0;
}

/* It hears us coming, runs along beside us as far as its street goes, and looks after us. */
static void dog_beat(void){
  if (street < 0 || !home) return;
  int side;
  int gap = road_gap(&me.car.at, &dog, &side);
  if (!runs){
    if (gap != ROAD_FAR && gap > 0 && gap < M(46) && night_hour() < HOUR_RAIN) runs = fx_cos(me.car.course) < 0 ? -1 : 1;
    return;
  }
  int way = runs < 0 ? -1 : 1;
  runs += way;
  int t = fx_abs(runs);
  if (t < 260){
    dog.along += way * fx_min(SPEED(13), fx_max(me.car.v * 3 / 4, SPEED(8)));
    dog.yaw = way < 0 ? ANGLE_HALF : 0;
    if (t % 44 == 8) audio_effect(SFX_BARK, 200);
  } else if (t == 300) audio_effect(SFX_BARK, 130);
  else if (t > 900){
    /* Home again when nobody looks. */
    dog.along = home;
    dog.yaw = ANGLE_QUARTER * 3;
    runs = 0;
  }
}

static void dog_draw(struct Frame* f){
  if (street < 0 || !home) return;
  int t = fx_abs(runs);
  int pose = !runs ? figure_pose(FIG_DOG, DOG_SIT) : t < 260 ? figure_wave(FIG_DOG, DOG_RUN, g_beats >> 2) : figure_wave(FIG_DOG, t < 340 ? DOG_BARK : DOG_SIT, g_beats >> 3);
  int side;
  int gap = road_gap(&me.car.at, &dog, &side);
  if (gap == ROAD_FAR || fx_abs(gap) > M(120)) return;
  road_draw(f, FIG_DOG, pose, &dog, 0);
}
#endif

/* One has come in: everything of our own as it is at the beginning. */
void coast_open(void){
  railway = region_edge("Railway");
  comes = region_thing("train_comes");
  train = -1;
  hoots = 0;
  answers = 0;
  answered = 10000;
  ridge = region_edge("Ridge_road");
  /* Whoever can neither fly nor float has no business on the causeway. */
  thing_tell("cause_boards", (st.parts & (PART_SKIRT | PART_WING)) != 0);
  thing_tell("odette.cinema", st.rivals >> RIVAL_ODETTE & 1 && night_hour() != HOUR_DAY);
  burns = met(MET_LIGHTHOUSE) ? 100 : 0;
  /* The tunnel was closed for strangers, and it is late now. */
  if (st.parts & PART_MAGNETS) thing_tell("city_boards", 1);
  kit_open();
#ifdef FIG_DOG
  dog_open();
#endif
  if (st.stage >= 9) radio_tell("day_1");
  else if (st.year){
    radio_skip("yard");
    radio_tell("yard_again");
  }
}

/* ---- The ridge at night ---- */

/* Up there are no lamps, only fireflies: they hang over the gravel and drift aside before the car. */
static void flies_beat(void){
  static unsigned dice = 99;
  struct Car* c = &me.car;
  if (c->at.edge != ridge || g_beats % 5 || night_hour() < HOUR_BLUE || night_hour() >= HOUR_RAIN) return;
  int at = c->at.along >> 16;
  /* Not everywhere: in three hollows, more towards the middle of each. */
  int hollow = fx_min(fx_abs(at - 900), fx_min(fx_abs(at - 3250), fx_abs(at - 4500)));
  if (hollow > 330 || fx_random(&dice, 330) < hollow) return;
  struct Spot s = c->at;
  int back = fx_cos(c->course) < 0;
  s.along += (back ? -1 : 1) * M(22 + fx_random(&dice, 60));
  s.across = M(fx_random(&dice, 30) - 15);
  s.over = CM(40 + fx_random(&dice, 260));
  if (road_cross(&s) < 0) return;
  struct Lie lie;
  road_lie(&lie, &s);
  spark_new(lie.x, lie.y, lie.z, fx_random(&dice, 1200) - 600, fx_random(&dice, 1200) - 600, -200, 150, 11, 0x3FB, SPARK_FLOAT);
}

/* Once a beat, after everybody has moved. */
void coast_beat(void){
  flies_beat();
  train_beat();
  house_beat();
  guest_beat();
  kit_beat();
#ifdef FIG_DOG
  dog_beat();
#endif
  if (g_beats % 16 == 0 && night_hour() == HOUR_DAY){
    int open = me.car.lie.sample->room == ROOM_TUNNEL ? 0 : 1;
    audio_hum(HUM_BIRDS, open * (me.car.v < SPEED(45) ? 130 : 80));
    audio_hum(HUM_CICADAS, open * 90);
  }
  if (g_beats % 16 == 0) audio_hum(HUM_GULLS, me.car.lie.sample->room == ROOM_TUNNEL ? 0 : night_hour() <= HOUR_AFTERGLOW || night_hour() >= HOUR_GREY ? 70 : 24);
}

/* Figures, glows and strokes of our own for a picture. */
void coast_draw(struct Frame* f){
  house_draw(f);
  kit_draw(f);
#ifdef FIG_DOG
  dog_draw(f);
#endif
  if (train < 0) return;
  int length = edge_length(railway);
  for (int i = 0; i <= COACHES; ++i){
    struct Spot s;
    s.edge = railway;
    s.along = train - COACH_LONG * i;
    s.across = 0;
    s.over = CM(35);
    s.yaw = 0;
    if (s.along < M(6) || s.along > length - M(6)) continue;
    struct FigureDraw* d = road_draw(f, i ? FIG_COACH : FIG_LOCO, 0, &s, hoots && (hoots >> 3 & 1) ? 1 : 0xFFFFFFFF);
    if (d) d->shine = 90;
  }
}
