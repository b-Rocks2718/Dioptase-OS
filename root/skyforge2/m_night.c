/* Mission 21, NIGHT ROADS: a supply column by moonlight, watched by lights and spires; then the blooms that were waiting
 * for its cargo and set out for the Citadel; then the one who flies only at night. Whoever is never held by a light for four
 * seconds on end has the bonus. */
#include "mission.h"

#define VEHICLES 12
#define BOMBERS 2
#define HELD_MOST 240                /* beats in one beam */
#define CITADEL_X 4500
#define CITADEL_Y 4700

static int held;                     /* beats that we have been in a light */
static int warned;
static int gone;                     /* vehicles of the column that have been destroyed */
static int bomber[BOMBERS];

/* Nocturne is never where she was. Whenever she has lost a third she goes out like a lamp, and out of the dark come two of
 * her, then three: all sing, all shoot, only one bleeds. */
#define NOCTURNE_HULL 216
#define SELVES 3
#define DARK_BEATS 200
#define SHADE_HULL 12                /* of one who is not she herself; they flicker (air.c) */
#define FALL_BEATS 110               /* so long one sees her go */
static int falls;                    /* beats since she has been brought down */
static int self[SELVES];             /* the first one is she herself */
static int song;                     /* which third of the duel, from 0 */
static int dark;                     /* beats until she comes back */
static int nocturne;                 /* what is left of her while she is away */
static int last[3];                  /* where she was seen last, metres */

void night_open(void){
  mission.middle[0] = 6100;
  mission.middle[1] = 7100;
  mission.far = 2900;
  held = 0;
  for (int i = 0; i < SELVES; ++i) self[i] = NONE;
  if (mission.phase == 0){
    camp_open(CAMP_SUPPLY, SIDE_FOE);
    if (!mission.beats) gone = warned = 0;
    /* What an earlier plane of ours has destroyed is not there again. */
    int dead = gone;
    for (int i = 1; i < TARGETS; ++i) if (g_target[i].hull && (g_target[i].kind == KIND_TRUCK || g_target[i].kind == KIND_TANK)){
      if (dead > 0){
        --dead;
        target_gone(i);
      } else g_target[i].bits |= TARGET_GOAL | TARGET_FOCUS;
    }
    /* Only the crawler at the head shoots, except where it is meant to be hard. */
    for (int k = 1; k < 3 && g_skill < 160; ++k){
      int u = camp_unit(CAMP_SUPPLY, KIND_TANK, k);
      if (u != NONE) unit_fire(u, 0);
    }
  }
  int wing = flyer_new(KIND_WING, SIDE_US, 6260, 6340, mission_over(6260, 6340, 110), DEGREES(30));
  if (wing != NONE){
    flyer_name(wing, NAME_WREN);
    flyer_order(wing, ORDER_KEEP, NONE, 2);
  }
}

/* The bonus is lost by staying in a beam. Wren says once what it means to be lit; from then on the display does. */
static void lights(void){
  int seen = 0;
  for (int k = 0; k < 10; ++k){
    int u = camp_unit(CAMP_SUPPLY, KIND_LIGHT, k);
    if (u != NONE && unit_alert(u)) seen = 1;
  }
  held = seen ? held + 1 : 0;
  hud.alarm = held > 20 ? "IN THE LIGHT" : NULL;
  if (held == 40 && !warned && !radio_busy()){
    say(HUD_WREN, "THEY HAVE YOU IN THE LIGHT! BREAK!");
    warned = 1;
  }
  if (held > HELD_MOST && !mission.bonus){
    mission.bonus = -1;
    say(HUD_HERON, "SO MUCH FOR NOT BEING SEEN.");
  }
}

/* A needle that stays with the first of the bombers that still flies. */
static void guard(int x, int y){
  int prey = NONE;
  for (int i = 0; i < BOMBERS && prey == NONE; ++i) prey = bomber[i] == NONE ? NONE : flyer_target(bomber[i]);
  if (prey != NONE) flyer_squad(KIND_DART, SIDE_FOE, 1, x, y, mission_over(x, y, 320), DEGREES(250), ORDER_GUARD, prey, NULL);
}

/* The ones that carry the bombs, low over the hills. */
static void blooms(void){
  for (int i = 0; i < BOMBERS; ++i){
    int x = 5050 + i * 70, y = 8000 - i * 60;
    bomber[i] = flyer_new(KIND_KETTLE, SIDE_FOE, x, y, mission_over(x, y, 220), DEGREES(262));
    int way[3];
    way[0] = M(CITADEL_X + i * 60);
    way[1] = M(CITADEL_Y);
    way[2] = M(480);
    if (bomber[i] == NONE) continue;
    flyer_order(bomber[i], ORDER_ROUTE, air_route(way, 1), 1);
    g_target[flyer_target(bomber[i])].bits |= TARGET_GOAL;
  }
  guard(5250, 8000);
  if (g_skill > 160) guard(5330, 7900);
}

/* How many of the bombers still fly. */
static int bloom_left(void){
  int n = 0;
  for (int i = 0; i < BOMBERS; ++i) if (bomber[i] != NONE && flyer_target(bomber[i]) != NONE) ++n;
  return n;
}

/* One of her, 560 metres before us and to the sides of that, coming in; place i of n. `hull` decides whether it is she. */
static int appear(int i, int n, int hull){
  int yaw = me.bird.yaw + (n > 1 ? (2 * i - n + 1) * DEGREES(34) : 0);
  int x = (me.bird.x + BYDIR(M(560), fx_cos(yaw))) >> 16, y = (me.bird.y + BYDIR(M(560), fx_sin(yaw))) >> 16;
  int who = flyer_new(KIND_ACE, SIDE_FOE, x, y, fx_max(mission_over(x, y, 130), (me.bird.z >> 16) + 40), yaw + ANGLE_HALF);
  if (who == NONE) return NONE;
  flyer_name(who, NAME_PEWTER);
  flyer_order(who, ORDER_ATTACK, TARGET_ME, 0);
  struct Target* t = &g_target[flyer_target(who)];
  t->hull = hull;
  t->hull_most = NOCTURNE_HULL;
  t->bits |= TARGET_GOAL;
  if (i) t->worth = 300;
  if (hull < SHADE_HULL + 1) t->bits |= TARGET_SHADE;
  fx_burst(BLAST_SMALL | BLAST_THORN, t->x, t->y, t->z, 0, 0, 0);
  return who;
}

/* Out of the dark she comes back, with one more of her every time. */
static void nocturne_returns(void){
  static int seat[3] = {0, 1, 2};
  int n = song + 1, k = fx_random(&g_seed, n);
  /* She takes any of the places. */
  for (int i = 0; i < n; ++i) seat[i] = i;
  seat[0] = k;
  seat[k] = 0;
  for (int i = 0; i < n; ++i) self[i] = appear(seat[i], n, i ? SHADE_HULL : nocturne);
}

/* Her hull is kept in `nocturne` while she is away. The false ones fall at the first hit that counts, and she says so.
 * */
static void nocturne_beat(void){
  if (dark){
    if (!--dark) nocturne_returns();
    return;
  }
  int slot = flyer_target(self[0]);
  if (slot == NONE){
    for (int i = 1; i < SELVES; ++i) if (self[i] != NONE) flyer_withdraw(self[i]);
    nocturne = 0;
    return;
  }
  struct Target* t = &g_target[slot];
  nocturne = t->hull;
  last[0] = t->x >> 16;
  last[1] = t->y >> 16;
  last[2] = t->z >> 16;
  for (int i = 1; i < SELVES; ++i) if (self[i] != NONE && flyer_target(self[i]) == NONE){
    self[i] = NONE;
    if (!radio_busy()) say(HUD_NOCTURNE, "NOT THAT ONE.");
  }
  if (song >= 2 || nocturne > NOCTURNE_HULL * (2 - song) / 3) return;
  /* Out goes the light. */
  fx_burst(BLAST_LARGE | BLAST_THORN, t->x, t->y, t->z, 0, 0, 0);
  audio_effect(SFX_WARN_QUEEN, 220);
  for (int i = 0; i < SELVES; ++i){
    if (self[i] != NONE) flyer_withdraw(self[i]);
    self[i] = NONE;
  }
  ++song;
  dark = DARK_BEATS;
  /* While she is away there is time to have the hull mended. */
  mission_supply((me.bird.x >> 16) + (560 * fx_cos(me.bird.yaw) >> 14), (me.bird.y >> 16) + (560 * fx_sin(me.bird.yaw) >> 14), 190);
  mission_shout(song == 1 ? "WHERE IS SHE" : "WHICH ONE");
  if (song == 1) say_now(HUD_NOCTURNE, "NOW WE SING IN TWO VOICES.");
  else say_now(HUD_NOCTURNE, "AND NOW IN THREE.");
}

/* The column, the Blooms on their way to the Citadel, then Nocturne, alone with us. */
void night_beat(void){
  if (mission.phase == 0){
    if (AT(0)){
      mission_start(6300, 6350, 95, 30);
      goal_set(0, "COLUMN", VEHICLES);
      mission_supply(6050, 6900, 150);
      say(HUD_HERON, "THEY MOVE AT NIGHT, LAMPS BURNING.\nHOW THOUGHTFUL.");
    }
    if (AT(9)) say(HUD_WREN, "KEEP OUT OF THE BEAMS.\nTHE SPIRES SHOOT AT WHAT IS LIT.");
    if (AT(45) || (AT(80) && g_skill > 100))
      flyer_squad(KIND_DART, SIDE_FOE, g_skill < 160 ? 1 : 2, 5200, 7200, mission_over(5200, 7200, 260), DEGREES(0), ORDER_FREE, NONE, NULL);
    gone += fell(KIND_TRUCK) + fell(KIND_TANK);
    goal_count(0, gone);
    lights();
    if (goal_full(0)) mission_next();
    else if (mission.since > 195 * 60 && units_left(KIND_TRUCK, SIDE_FOE) + units_left(KIND_TANK, SIDE_FOE) > 3) mission_lost("THE COLUMN HAS ARRIVED");
    else if (mission.since > 195 * 60) mission_next();
  } else if (mission.phase == 1){
    if (AT(0)){
      mission_start(5600, 7300, 210, 140);
      mission.middle[0] = 5000;
      mission.middle[1] = 6500;
      blooms();
      mission_supply(5050, 6900, 230);
      goal_set(0, "BLOOMS", BOMBERS);
      mission_clock(100 * 60, "CITADEL");
      say(HUD_HERON, "BLOOMS, FULL. THEY ARE GOING\nFOR THE CITADEL. STOP THEM.");
    }
    if (BOMBERS - bloom_left() > hud.goal[0].count && bloom_left()) guard(CITADEL_X + 700, CITADEL_Y + 900);
    goal_count(0, BOMBERS - bloom_left());
    if (goal_full(0)){
      mission_clock(0, NULL);
      /* She wants to be alone with us. */
      for (int i = 0; i < FLYERS; ++i){
        int who = flyer_at(i);
        if (who != NONE && g_target[flyer_target(who)].side == SIDE_FOE) flyer_order(who, ORDER_LEAVE, 0, 0);
      }
      mission_next();
    } else if (!mission_time()) mission_lost("THE CITADEL HAS BEEN HIT");
  } else {
    if (AT(0)){
      mission_start(5200, 6600, 240, 60);
      mission.middle[0] = 5500;
      mission.middle[1] = 7000;
      goal_set(0, "NOCTURNE", 1);
      song = falls = 0;
      dark = 40;
      nocturne = NOCTURNE_HULL;
      mission_supply(5000, 6700, 170);
      for (int i = 0; i < SELVES; ++i) self[i] = NONE;
      say(HUD_NOCTURNE, "YOU FLY SO LOUDLY, LITTLE LIGHT.");
    }
    nocturne_beat();
    mission.middle[0] = fx_clamp(me.bird.x >> 16, 4600, 6300);
    mission.middle[1] = fx_clamp(me.bird.y >> 16, 6100, 7500);
    mission_bar("NOCTURNE", nocturne * 256 / NOCTURNE_HULL);
    if (!nocturne){
      if (!falls++){
        goal_count(0, 1);
        if (!mission.bonus) mission.bonus = 1;
        mission_bar(NULL, 0);
        say_now(HUD_NOCTURNE, "THE NIGHT IS LONG. I WILL WAIT.");
        mission_watch(last[0], last[1], last[2], FALL_BEATS);
      }
      if (falls > FALL_BEATS) mission_won();
    }
  }
}

/* Lights, craft and column are drawn by others. */
void night_draw(struct Frame* f){ (void)f; }
