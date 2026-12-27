/* Somebody who plays: drives, reads the lamps of a rival as late as a person does, and now and then
 * overlooks them. The same bot against every rival, so that fights can be compared: how often each kind of
 * player wins, how long it takes, what it costs.
 *
 * It sees only what a player sees: where the other car is, and which warning burns. */
#include "host.h"
#include "../../game.h"
#include "../../rival.h"
#include "bot.h"

struct Bot g_bot;
#define PAST 90
static int seen_warn[PAST];          /* what its lamps said, beat by beat */
static int seen_at;
static int believed;                 /* the warning it acts on now */
static int believed_for;
static int last_true;
static int ignores;
static int side;                     /* where it tries to pass: -1 left, 1 right */
static unsigned dice = 12345;

/* careful: a quarter of a second, never overlooks anything; middling; careless: half a second, and does not
 * see every third warning. */
int bot_skill(char* name, int seed){
  dice = 12345 + seed * 7919;
  side = 1;
  memset(seen_warn, 0, sizeof seen_warn);
  if (!strcmp(name, "careful")) g_bot = (struct Bot){15, 0, 100, 1};
  else if (!strcmp(name, "middling")) g_bot = (struct Bot){22, 12, 92, 1};
  else if (!strcmp(name, "careless")) g_bot = (struct Bot){30, 34, 84, 1};
  else if (!strcmp(name, "blind")) g_bot = (struct Bot){30, 100, 92, 1};
  else return -1;
  return 0;
}

static int chance(int percent){ return fx_random(&dice, 100) < percent; }

/* What a player does against Sergeant Bram: dodge his rear high-beam rams and Stage 2 head-on
 * passes, brake when he blinks beside us, and thread the open lane of his radio roadblocks. */
static void bram_bot(struct Car* c, struct Rival* r, int back, int room_l, int room_r,
                     int ahead, int right, int there, int* across, int* most, int* brake){
  int headon = fx_cos(fx_turn(c->course, r->car.course)) < 0;
  int tight_l = (back ? c->lie.right_side : c->lie.left_side) - CM(125);
  int tight_r = (back ? c->lie.left_side : c->lie.right_side) - CM(125);
  if (believed == WARN_NONE){
    if (ahead > M(1) && ahead < M(32) && !headon){
      if (ahead > M(12)) side = there > (room_r - room_l) / 2 ? -1 : 1;
      *across = there + side * CM(340);
    } else if (ahead > -M(4) && ahead <= M(1) && !headon){
      *across = there + (right > 0 ? -CM(320) : CM(320));
      *most = fx_min(*most, r->car.v + SPEED(1));
    } else *across = 0;
  } else if (believed == WARN_RAM){
    if (headon){
      int b_here = back ? -r->across : r->across;
      *across = b_here >= 0 ? -tight_l : tight_r;
    } else if (ahead < 0){
      int b_here = back ? -r->memory[1] : r->memory[1];
      *across = b_here >= 0 ? -tight_l : tight_r;
    }
  } else if (believed == WARN_LEFT || believed == WARN_RIGHT){
    int ours = r->aside > 0 ? WARN_RIGHT : WARN_LEFT;
    if (believed == ours && ahead > -M(7) && ahead < M(8)) *brake = 1;
  } else if (believed == WARN_DROP && r->memory[6]){
    *across = r->memory[6] > 0 ? tight_r : -tight_l;
  }
}

/* Sal fixes her lane when the lamps change. Stay one shunt from a
 * green light and hit as the boat rises. Pass the other signals wide. */
static void sal_bot(struct Input* in, int ahead, int right, int there, int* across){
  *across = 0;
  if (believed == WARN_LEFT || believed == WARN_RIGHT){
    *across = there + (believed == WARN_LEFT ? CM(360) : -CM(360));
    if (believed_for >= 68 && fx_abs(ahead) < M(4) && fx_abs(right) < M(5))
      in->pressed |= right < 0 ? IN_SHUNT_L : IN_SHUNT_R;
  } else if (believed && believed != WARN_REVERSE){
    *across = there > 0 ? -M(7) : M(7);
  }
}

/* Veit on the snow pass: trail his tracks closely, dodge his dropped parcels
 * (WARN_DROP) and blinding snow cloud (WARN_BRAKE), and when his engine pops at the
 * outer edge of a bend (WARN_GEAR), charge his inside and shunt him into the
 * snowbank. A blind driver misses every signal and stays in his wake. */
static void veit_bot(struct Input* in, struct Car* c, struct Rival* r,
                     int room_l, int room_r, int ahead, int right, int there,
                     int* across, int* most){
  if (believed == WARN_DROP || believed == WARN_BRAKE){
    *across = there > 0 ? -room_l : room_r;
    if (believed == WARN_DROP && ahead > 0 && ahead < M(18) && fx_abs(right) < CM(190)){
      *most = fx_min(*most, r->car.v - SPEED(4));
    }
  } else if (believed == WARN_LEFT || believed == WARN_RIGHT || believed == WARN_GEAR){
    /* Outer gear-change slowdown in a bend: charge up beside him and shunt! */
    if (r->car.v < SPEED(30) && ahead > -M(6) && ahead < M(42)){
      *across = there + (there > 0 ? -CM(220) : CM(220));
      if (ahead > M(10) && c->bar > FIX_ONE / 5) in->held |= IN_RUSH;
      if (fx_abs(ahead) < M(5) && fx_abs(right) < CM(340)){
        in->pressed |= right >= 0 ? IN_SHUNT_R : IN_SHUNT_L;
      }
    } else {
      /* Mule shortcut blinker: stay on his tail through the turn-off. */
      *across = there;
    }
  } else {
    /* Trail closely behind Veit's snow tracks; boost when he pulls away. */
    *across = there;
    if (ahead > M(20) && c->bar > FIX_ONE / 4) in->held |= IN_RUSH;
    if (ahead > M(2) && ahead < M(14) && fx_abs(right) < CM(160)){
      *most = fx_min(*most, r->car.v + SPEED(2));
    }
  }
}

/* What it holds in this beat. */
void bot_beat(struct Input* in){
  struct Car* c = &me.car;
  struct Rival* r = &g_rival;
  struct Drive d;
  int back = fx_cos(c->course) < 0;
  int limit_l = c->lie.left_side - M(2);
  int limit_r = c->lie.right_side - M(2);
  int across = 0;                    /* to our right, as we look */
  int gas = 1;
  int most = drive_most(c, PULL(44)) * g_bot.pace / 100;
  int duel = rival_duel() && r->gap != ROAD_FAR;
  memset(in, 0, sizeof *in);
  if (duel && r->who == RIVAL_SEVEN){
    seven_bot(in);
    return;
  }
  /* What was seen a while ago. */
  int now = duel ? r->warn : WARN_NONE;
  if (now != last_true){
    last_true = now;
    ignores = now && chance(g_bot.overlooks);
  }
  /* The lamp along the side of the trailer shows up after the blinker.
   * Someone who missed the first can catch the second, just as late. */
  if (duel && r->who == RIVAL_HAUL && ignores){
    extern int haul_flare(struct Rival* r);
    if (haul_flare(r)) ignores = chance(g_bot.overlooks);
  }
  seen_warn[seen_at] = ignores ? WARN_NONE : now;
  seen_at = (seen_at + 1) % PAST;
  int sees = seen_warn[(seen_at + PAST - g_bot.late) % PAST];
  if (sees != believed){
    believed = sees;
    believed_for = 0;
  }
  believed_for += 1;
  if (duel && r->who == RIVAL_HAUL){
    /* The drawbar driver in haul.c sees the same delayed lamps. */
    extern void haul_bot(struct Input* in, int believed, int believed_for);
    haul_bot(in, believed, believed_for);
    return;
  }
  int here = back ? -c->at.across : c->at.across;
  int room_r = back ? limit_l : limit_r;
  int room_l = back ? limit_r : limit_l;
  across = here;
  if (duel && r->who == RIVAL_SAL){
    sal_bot(in, -r->gap, -r->aside, here - r->aside, &across);
  } else if (duel && r->who == RIVAL_VEIT){
    veit_bot(in, c, r, room_l, room_r, -r->gap, -r->aside, here - r->aside, &across, &most);
  } else if (duel){
    int ahead = -r->gap;             /* it is so far before us */
    int right = -r->aside;           /* and so far to our right */
    int there = here + right;
    int brake = 0;
    if (r->who == RIVAL_BRAM){
      bram_bot(c, r, back, room_l, room_r, ahead, right, there, &across, &most, &brake);
    } else if (believed == WARN_NONE){
      if (ahead > M(1)){
        /* Come up beside it, where there is more room. */
        if (ahead > M(14)) side = there > (room_r - room_l) / 2 ? -1 : 1;
        across = there + side * CM(330);
        if (c->bar > FIX_ONE / 3 && ahead > M(24)) in->held |= IN_RUSH;
      } else if (ahead > -M(4)){
        /* Beside it: stay there and wait for what it does. */
        across = there + (right > 0 ? -CM(300) : CM(300));
        most = fx_min(most, r->car.v + SPEED(1));
      } else across = here / 2;
    } else if (believed == WARN_LEFT || believed == WARN_RIGHT){
      /* Will it come to our side? Then be behind it. */
      int ours = r->aside > 0 ? WARN_RIGHT : WARN_LEFT;
      if (believed == ours && ahead > -M(7) && ahead < M(8)) brake = 1;
    } else if (believed == WARN_BRAKE || believed == WARN_DROP || believed == WARN_REVERSE){
      if (ahead > 0){
        across = there + (there > 0 ? -CM(340) : CM(340));
        if (ahead < M(18) && fx_abs(right) < CM(200)) most = fx_min(most, r->car.v - SPEED(3));
      }
    } else if (believed == WARN_RAM && ahead < 0){
      /* Out of the lane in the light, to the side where there is more room, and staying there. */
      static int flees;
      if (believed_for == 1) flees = here > (room_r - room_l) / 2 ? -1 : 1;
      across = flees * CM(420);
    }
    if (brake){
      in->held |= IN_BRAKE;
      gas = 0;
    }
  }
  if (duel && r->who == RIVAL_BRAM && (believed == WARN_RAM || believed == WARN_DROP)){
    across = fx_clamp(across, -(back ? c->lie.right_side : c->lie.left_side) + CM(120),
                      (back ? c->lie.left_side : c->lie.right_side) - CM(120));
  } else across = fx_clamp(across, -room_l, room_r);
  if (back) across = -across;
  if (duel) across = rival_way(c, across);
  drive_follow(c, &d, across, most);
  if (c->v > most + SPEED(3)){
    in->held |= IN_BRAKE;
    gas = 0;
  }
  if (gas && c->v < most) in->held |= IN_GAS;
  in->turn = d.steer ? d.steer : 1;
}
