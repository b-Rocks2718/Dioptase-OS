/* Odette, on the hairpins above the port: elegant, fair, brakes late. She lets nobody by.
 *
 *   We follow her:     she keeps the middle of the road and moves over before us; when that has gone on
 *                      for a while her brake lights come on, a moment later she brakes for good.
 *   We are beside her: the blinker on our side, then she throws herself over there. Whoever has braked by
 *                      then sees her hit the rail.
 *   We are before her: the high beam, then she comes up in overdrive. Whoever moves over sees her shoot
 *                      past and lose the road.
 *
 * So everything that costs her a lamp is something she does herself; what we need is to read her lamps
 * and to be where she wants us, and then not to be there. Later she does two of these in a row. */
#include "rival.h"

#define FOLLOWS 0
#define BLINKS_AT_US 1
#define SWINGS 2
#define WARNS_BRAKE 3
#define BRAKES 4
#define WARNS_RAM 5
#define RAMS 6
#define LOSES_THE_ROAD 7
#define SHAKEN 8

static short tells[3] = {72, 60, 50};        /* beats that a blinker burns before she comes over */
static short rests[3] = {120, 90, 60};       /* between two tricks */
static short flees[3] = {300, 260, 200};     /* beats for which she runs away after a loss */

static void to(struct Rival* r, int act){
  r->act = act;
  r->act_beats = 0;
}

/* Where she is when she wants nothing: before us, in the middle, moving over slowly as we do. */
static void bars_the_way(struct Rival* r, int metres){
  int ours = r->car.at.across + (fx_cos(r->car.course) < 0 ? -r->aside : r->aside);
  r->speed = rival_keep(metres);
  r->across = fx_toward(r->across, fx_clamp(ours, -r->car.lie.left_side / 3, r->car.lie.right_side / 3), SPEED(3));
}

void odette_beat(struct Rival* r){
  int stage = rival_stage();
  int side = r->aside > 0 ? 1 : -1;  /* where we are, as she sees it */
  r->act_beats += 1;
  switch (r->act){
  case FOLLOWS:
    r->warn = WARN_NONE;
    /* She lets nobody by, but she is curious, too: after a while there is less and less room before us. */
    bars_the_way(r, r->gap > 0 ? -16 : fx_max(15 - fx_max(r->act_beats - 100, 0) / 12, 2));
    if (r->rest) break;
    if (rival_beside() && rival_steady()){
      r->memory[0] = side;
      to(r, BLINKS_AT_US);
    } else if (rival_behind_us(45)) to(r, WARNS_RAM);
    else if (rival_before_us(30) && fx_abs(r->aside) < M(2) && r->act_beats > 170) to(r, WARNS_BRAKE);
    break;

  case BLINKS_AT_US:
    /* The side stays the one she has shown, whatever we do. She moves away from it a little: the run-up. */
    r->speed = fx_clamp(me.car.v, SPEED(24), SPEED(80));
    if (r->act_beats > 12) r->speed = r->memory[1];
    else r->memory[1] = r->speed;
    r->across = r->car.at.across - (fx_cos(r->car.course) < 0 ? -r->memory[0] : r->memory[0]) * CM(30);
    if (rival_warn(r->memory[0] > 0 ? WARN_RIGHT : WARN_LEFT, tells[stage])){
      rival_swing(r->memory[0]);
      to(r, SWINGS);
    }
    break;

  case SWINGS:
    r->warn = WARN_NONE;
    r->across = r->car.at.across;
    if (r->act_beats < 34) break;
    /* From the second stage on the other side comes right after it, if we are there. */
    if (stage && r->memory[2] == 0 && rival_beside()){
      r->memory[2] = 1;
      r->memory[0] = side;
      to(r, BLINKS_AT_US);
    } else {
      r->memory[2] = 0;
      r->rest = rests[stage];
      to(r, FOLLOWS);
    }
    break;

  case WARNS_BRAKE:
    /* On one side of the road, so that there is another one. */
    r->speed = rival_keep(14);
    if (r->act_beats == 1) r->memory[4] = r->car.at.across > 0 ? CM(210) : -CM(210);
    r->across = r->memory[4];
    if (rival_warn(WARN_BRAKE, 46)) to(r, BRAKES);
    break;

  case BRAKES:
    r->warn = WARN_BRAKE;
    r->speed = SPEED(16);
    if (r->act_beats > 46 || r->car.v < SPEED(19)){
      r->rest = 8;                   /* whoever has swerved is beside her now: she knows */
      to(r, FOLLOWS);
    }
    break;

  case WARNS_RAM:
    /* The beam shows the lane in which she will come; she does not leave it any more. */
    r->speed = rival_keep(-17);
    if (r->act_beats == 1) r->memory[3] = r->car.at.across + (fx_cos(r->car.course) < 0 ? -r->aside : r->aside);
    r->across = r->memory[3];
    if (rival_warn(WARN_RAM, tells[stage])){
      to(r, RAMS);
      audio_effect(SFX_OVERDRIVE_ON, 230);
    }
    break;

  case RAMS:
    r->speed = SPEED(96);
    r->car.v = fx_max(r->car.v, fx_min(me.car.v + SPEED(20), SPEED(96)));
    r->across = r->memory[3];
    /* Whoever stays in the lane of the beam gets her bumper, and she keeps the road. */
    if (r->gap != ROAD_FAR && r->gap < M(6) && r->gap > -M(3) && fx_abs(r->aside) < CM(170)){
      audio_effect(SFX_HIT, 230);
      me_hurt();
      me.car.v += SPEED(4);
      r->car.v = fx_max(me.car.v - SPEED(10), SPEED(20));
      r->rest = rests[stage];
      to(r, FOLLOWS);
      break;
    }
    if (r->gap != ROAD_FAR && r->gap < -M(5)) to(r, LOSES_THE_ROAD);
    else if (r->act_beats > 110 || r->hurt) to(r, FOLLOWS);
    break;

  case LOSES_THE_ROAD:
    /* Too fast for what comes: she goes out to the side where the road is not. */
    r->warn = WARN_NONE;
    r->speed = SPEED(80);
    if (r->act_beats == 26) rival_swing((r->car.lie.bend > 0) != (fx_cos(r->car.course) < 0) ? -1 : 1);
    if (r->act_beats > 70){
      r->rest = rests[stage];
      to(r, FOLLOWS);
    }
    break;

  default:
    /* She has lost a lamp: she has to find the road again, and then she is off, and has to be caught. */
    r->warn = WARN_NONE;
    r->speed = r->act_beats < 50 ? me.car.v : rival_keep(75);
    r->across = r->across * 15 / 16;
    if (r->act_beats > flees[stage]) to(r, FOLLOWS);
  }
}

void odette_hit(struct Rival* r){
  to(r, SHAKEN);
  r->rest = 60;
}

/* Nothing but her car. */
void odette_draw(struct Rival* r, struct Frame* f){
  (void)r;
  (void)f;
}
