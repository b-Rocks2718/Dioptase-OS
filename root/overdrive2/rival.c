/* What all rivals have in common (rival.h).
 *
 * The way round: the region has a row of things of the kind `follow`, one on every edge of the round, in
 * order. Near the end of an edge the car is led to that part of the road from which the next edge of the
 * round goes on. If we leave the round, or fall far behind, it goes back and waits: one can always run
 * away from a duel, and always come back. */
#include "rival.h"
#include "traffic.h"
#include "thing.h"
#include "things.h"
#include "radio.h"
#include "hud.h"
#include "figures.h"
#include "figure_format.h"

struct Rival g_rival;

#define ROUND_MOST 24
static short way[ROUND_MOST];        /* the edges of the round */
static int ways;
static int place;                    /* the thing where it waits */
static int lost;                     /* how often we have lost each other lately */
static int thrown;                   /* beats since we have thrown it, or it itself: what it hits now counts */
static int lasted;                   /* beats of this duel */
static int burst = 1000;             /* beats since one of its lamps has burst */
#define LEFT_BEHIND 420              /* m */

/* How each of them looks: the figure, which lamps of it are what, the voice of the engine, what is played,
 * how many lamps the duel takes, half the length in cm. */
struct Look {
  short fig;
  short engine;
  short piece;
  short lamps;
  short half;
  short beam;                        /* metres */
  int head;
  int tail;
  int brake;
  int left;
  int right;
  int reverse;
  int fog;
};
static struct Look looks[RIVALS] = {
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {FIG_ODETTE, VEH_CABRIO, MUSIC_RIVAL_ODETTE, 5, 230, 46, 0x3, 0x30, 0xC0, 0x500, 0xA00, 0x1000, 0xC},
  {FIG_BRAM, VEH_PATROL, MUSIC_RIVAL_BRAM, 6, 240, 52, 0x3, 0xC0, 0x300, 0x1400, 0x2800, 0x4000, 0xC},
  {FIG_HAUL, VEH_HAUL, MUSIC_RIVAL_INES, 5, 330, 60, 0x3, 0xC0, 0x300, 0, 0, 0, 0xC},
  {FIG_PIM, VEH_MOTO, MUSIC_RIVAL_TWINS, 6, 110, 40, 0x1, 0x2, 0x2, 0, 0, 0, 0},
  {FIG_VEIT, VEH_RALLY, MUSIC_RIVAL_VEIT, 5, 180, 44, 0x1, 0x6, 0x18, 0x20, 0x40, 0x80, 0},
  {FIG_SAL, VEH_BOAT, MUSIC_RIVAL_SAL, 5, 250, 44, 0x3, 0x30, 0xC0, 0, 0, 0, 0xC},
  {FIG_TWIN, VEH_CAR, MUSIC_RIVAL_SEVEN, 6, 220, 58, 0xF, 0x300, 0xC00, 0x5000, 0xA000, 0x10000, 0}
};

int rival_duel(void){ return g_rival.who && g_rival.phase == PHASE_DUEL; }

int rival_stage(void){
  if (!g_rival.most) return 0;
  return (g_rival.who == RIVAL_SEVEN ? g_rival.lamps : g_rival.most - g_rival.lamps) * 3 / g_rival.most;
}

/* ---- Whose turn it is ---- */

/* A line of the one who is there: "odette", "_first". "*_lost": one that may come again. */
static void says(char* what){
  static char names[] = "odette\0bram\0\0\0haul\0\0\0twins\0\0veit\0\0\0sal\0\0\0\0seven\0\0";
  if (!g_rival.who) return;
  char* name = names + (g_rival.who - 1) * 7;
  char starred[8];
  if (*what != '*'){
    radio_tell_about(name, what);
    return;
  }
  starred[0] = '*';
  for (int i = 0; i < 7; ++i) starred[i + 1] = name[i];
  radio_tell_about(starred, what + 1);
}

void rival_left(void){
  if (!rival_duel() || st.stage >= 9) return;
  radio_hush();
  says(g_rival.who == RIVAL_SEVEN ? "*_lost" : "*_left");
}

static void its_beat(struct Rival* r){
  switch (r->who){
  case RIVAL_ODETTE: odette_beat(r); break;
  case RIVAL_BRAM: bram_beat(r); break;
  case RIVAL_HAUL: haul_beat(r); break;
  case RIVAL_TWINS: twins_beat(r); break;
  case RIVAL_VEIT: veit_beat(r); break;
  case RIVAL_SAL: sal_beat(r); break;
  case RIVAL_SEVEN: seven_beat(r); break;
  }
}

static void its_hit(struct Rival* r){
  switch (r->who){
  case RIVAL_ODETTE: odette_hit(r); break;
  case RIVAL_BRAM: bram_hit(r); break;
  case RIVAL_HAUL: haul_hit(r); break;
  case RIVAL_TWINS: twins_hit(r); break;
  case RIVAL_VEIT: veit_hit(r); break;
  case RIVAL_SAL: sal_hit(r); break;
  case RIVAL_SEVEN: seven_hit(r); break;
  }
}

static void its_draw(struct Rival* r, struct Frame* f){
  switch (r->who){
  case RIVAL_ODETTE: odette_draw(r, f); break;
  case RIVAL_BRAM: bram_draw(r, f); break;
  case RIVAL_HAUL: haul_draw(r, f); break;
  case RIVAL_TWINS: twins_draw(r, f); break;
  case RIVAL_VEIT: veit_draw(r, f); break;
  case RIVAL_SAL: sal_draw(r, f); break;
  case RIVAL_SEVEN: seven_draw(r, f); break;
  }
}

/* ---- Where it waits, and the round ---- */

static void gather_way(void){
  ways = 0;
  for (int order = 0; order < ROUND_MOST; ++order){
    for (int i = 0; i < g_region.head->nthing; ++i){
      struct Thing* t = &g_region.things[i];
      if (t->kind == THING_FOLLOW && t->p[0] == order + 1 && t->edge >= 0) way[ways++] = t->edge;
    }
  }
}

/* It stands where its thing is, with its nose the way of the round. `fresh`: all its lamps burn. */
static void set_out(int fresh){
  struct Rival* r = &g_rival;
  struct Spot s;
  thing_spot(place, &s);
  r->car.grip = 330;
  r->car.top = SPEED(95);
  car_place(&r->car, s.edge, s.along, s.across, fx_cos(s.yaw) < 0);
  r->phase = PHASE_WAITS;
  r->beats = r->seen = r->hurt = r->warn = r->warned = r->act = r->act_beats = r->away = r->open = r->struck = 0;
  r->rest = 120;
  r->most = looks[r->who].lamps;
  if (fresh) r->lamps = r->most;
  if (r->who == RIVAL_SEVEN){
    /* Its lamps are out, and what has been lit stays lit however often one begins again. */
    int bits = seven_lit();
    for (r->lamps = 0; bits; bits >>= 1) r->lamps += bits & 1;
  }
  r->half = CM(looks[r->who].half);
  r->across = s.across;
  for (int k = 0; k < 8; ++k) r->memory[k] = 0;
  thrown = 0;
}

/* The last one comes when all the others have been met: one may find its road earlier, and nobody is there. A
 * year later everybody knows the way, and may go straight to it. */
int rival_due(int who){ return who != RIVAL_SEVEN || st.year || (st.rivals & 126) == 126; }

void rival_open(void){
  g_rival.who = 0;
  if (st.region == REGION_HOME) return;
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = &g_region.things[i];
    /* By day they are all there again, for fun; only the last one is not. */
    if (t->kind != THING_RIVAL || (st.stage >= 9 ? t->p[0] == RIVAL_SEVEN : st.rivals >> t->p[0] & 1)) continue;
    if (!rival_due(t->p[0])) continue;
    place = i;
    g_rival.who = t->p[0];
  }
  if (!g_rival.who) return;
  if (g_rival.who == RIVAL_SEVEN) seven_open();
  gather_way();
  set_out(1);
}

int rival_again(void){
  if (!rival_duel()) return 0;
  struct Rival* r = &g_rival;
  set_out(1);
  /* We come up to it from behind, at speed. */
  struct Spot s = r->car.at;
  int back = fx_cos(s.yaw) < 0;
  s.along += back ? M(150) : -M(150);
  s.across = 0;
  road_cross(&s);
  car_place(&me.car, s.edge, fx_max(s.along, 0), 0, fx_cos(s.yaw) < 0);
  me.car.v = SPEED(40);
  radio_piece(0, 0);
  return 1;
}

/* Whether the road on which we are ends before boards or mesh within seven hundred metres: whoever chases us
 * there would only drive into them beside us. */
static int dead_end(void){
  struct Spot s = me.car.at;
  int back = fx_cos(me.car.course) < 0;
  int on = -1;
  for (int k = 0; k < 28; ++k){
    if (s.edge != on){
      on = s.edge;
      int at = TO_UNITS(s.along);
      for (int i = 0; i < g_region.head->nblock; ++i){
        struct Block* b = &g_region.blocks[i];
        if (b->edge != on || b->thing < 0 || b->wide < UNITS_PER_M * 4 || thing_open(region_name(g_region.things[b->thing].name))) continue;
        if (back ? b->along <= at : b->along >= at) return 1;
      }
    }
    s.along += back ? -M(25) : M(25);
    s.across = 0;
    if (road_cross(&s) < 0) return 1;
    back = fx_cos(s.yaw) < 0;
  }
  return 0;
}

/* ---- Tools for their files ---- */

int rival_warn(int what, int beats){
  struct Rival* r = &g_rival;
  if (r->warn != what){
    r->warn = what;
    r->warned = 0;
  }
  r->warned += 1;
  if (what == WARN_LEFT || what == WARN_RIGHT || what == WARN_DROP){
    if (r->warned % 16 == 1) audio_effect(what == WARN_DROP ? SFX_HAZARD_THEIRS : SFX_BLINKER_THEIRS, r->phase == PHASE_DUEL ? 210 : 110);
  } else if (what == WARN_RAM && r->warned == 1) audio_effect(SFX_FLASH, 230);
  return r->warned >= beats;
}

int rival_keep(int metres){
  struct Rival* r = &g_rival;
  if (r->gap == ROAD_FAR) return SPEED(50);
  int behind = M(metres) + r->gap;   /* how far it has fallen back from where it wants to be */
  return fx_clamp(me.car.v + behind / 50, SPEED(18), SPEED(96));
}

void rival_swing(int side){
  struct Car* c = &g_rival.car;
  int road = fx_cos(c->course) < 0 ? -side : side;
  int room = road > 0 ? c->lie.right_side - CAR_HALF - c->at.across : c->lie.left_side - CAR_HALF + c->at.across;
  c->shunt = side > 0 ? 14 : -14;
  c->shunt_step = (fx_max(room, 0) + CM(60)) / 13;
  thrown = 40;
  audio_effect(SFX_SHUNT, 230);
}

int rival_burst(void){ return burst; }

/* Where it has been hit, 16.16 m: a car as a whole, the road train at the coupling beside us. */
static void hit_at(struct Rival* r, int* at){
  int train = r->who == RIVAL_HAUL && fx_abs(r->aside) < M(8);
  struct Lie* l = train ? &me.car.lie : &r->car.lie;
  int out = !train ? 0 : r->aside > 0 ? -CM(170) : CM(170);
  at[0] = l->x + BYDIR(out, l->right[0]);
  at[1] = l->y + BYDIR(out, l->right[1]);
  at[2] = l->z + BYDIR(out, l->right[2]) + CM(70);
}

int rival_lose(void){
  struct Rival* r = &g_rival;
  if (r->hurt || r->phase != PHASE_DUEL || r->who == RIVAL_SEVEN) return 0;
  int had = r->lamps;
  r->lamps -= 1;
  r->hurt = 100;
  r->warn = WARN_NONE;
  its_hit(r);
  if (r->lamps == had){
    /* That has only shaken it. */
    audio_effect(SFX_HIT, 200);
    return 0;
  }
  audio_effect(SFX_LAMP_BREAK, 255);
  burst = 0;
  int at[3];
  hit_at(r, at);
  burst_new(at, &r->car, r->gap == ROAD_FAR ? 60 : fx_max(fx_abs(r->gap) >> 16, 1));
  struct Lie* l = &r->car.lie;
  for (int i = 0; i < 24; ++i){
    unsigned k = fx_rand(&g_seed);
    spark_new(l->x, l->y, l->z + CM(50), BYDIR(r->car.v, l->ahead[0]) * 3 / 4 + (int)(k & 0x3FFF) - 0x2000, BYDIR(r->car.v, l->ahead[1]) * 3 / 4 + (int)(k >> 9 & 0x3FFF) - 0x2000, (int)(k >> 20 & 0xFFF),
              24 + i, 5 + (i & 7), i & 1 ? 0xCEF : 0x59F, i & 3 ? SPARK_LIGHT : SPARK_SPLINTER);
  }
  int gone = r->most - r->lamps;
  if (r->lamps == 1) says("_last");
  else if (r->lamps && gone < 4) says(gone == 1 ? "_first" : gone == 2 ? "_two" : "_three");
  if (r->lamps <= 0){
    r->phase = PHASE_BEATEN;
    r->beats = 0;
    radio_hush();
    says("_beaten");
  }
  return 1;
}

int rival_beside(void){ return g_rival.gap != ROAD_FAR && fx_abs(g_rival.gap) < g_rival.half + CAR_LONG + M(1); }

int rival_before_us(int metres){ return g_rival.gap != ROAD_FAR && g_rival.gap < 0 && g_rival.gap > -M(metres); }

int rival_behind_us(int metres){ return g_rival.gap != ROAD_FAR && g_rival.gap > 0 && g_rival.gap < M(metres); }

void rival_key(int gap, int within){
  struct Rival* r = &g_rival;
  if (r->lamps == r->most && r->gap != ROAD_FAR && fx_abs(gap) < M(14) && fx_abs(r->aside) < within) hud_remind(KEY_SHUNT, r->aside > 0 ? -1 : 1);
}

int rival_steady(void){ return drive_most(&g_rival.car, PULL(40)) > SPEED(29); }

/* ---- Driving ---- */

int rival_way(struct Car* c, int across){
  int back = fx_cos(c->course) < 0;
  int left = back ? c->at.along : edge_length(c->at.edge) - c->at.along;
  int now = -1;
  if (left > M(150)) return across;
  for (int i = 0; i < ways; ++i) if (way[i] == c->at.edge) now = i;
  if (now < 0) return across;
  int next = way[(now + 1) % ways];
  struct EdgeLink* l = g_region.edges[c->at.edge].link[back ? 0 : 1];
  for (int k = 0; k < LINKS; ++k){
    if (l[k].edge != next) continue;
    int margin = UNITS_PER_M * 3 / 2;
    return fx_clamp(across, FROM_UNITS(fx_min(l[k].from + margin, (l[k].from + l[k].to) / 2)), FROM_UNITS(fx_max(l[k].to - margin, (l[k].from + l[k].to) / 2)));
  }
  return across;
}

static void drive(void){
  struct Rival* r = &g_rival;
  struct Car* c = &r->car;
  struct Drive d;
  int most = drive_most(c, PULL(40));
  int across = r->who == RIVAL_SEVEN && r->phase == PHASE_BEATEN ? r->across : rival_way(c, r->across);
  drive_follow(c, &d, across, fx_min(r->speed, most));
  if (r->warn == WARN_BRAKE && r->act_beats < 0) d.brake = 256;
  c->did = 0;
  car_tick(c, &d);
  int block = blocks_meet(c, 0);
  c->did |= block;
  if (thrown) thrown -= 1;
  if (c->did & (DID_SLAM | DID_HIT) && thrown){
    thrown = 0;
    c->stun = 40;
    c->v = c->v * 3 / 4;
    audio_effect(SFX_HIT, 230);
    rival_lose();
  }
  /* It smokes for a while after it has lost a lamp. */
  if (burst < 80 && burst % 5 == 2 && r->gap != ROAD_FAR){
    struct Lie* l = &c->lie;
    int size = 60 + fx_min(fx_abs(r->gap) >> 16, 50) * 7;
    int v = (fx_cos(c->course) < 0 ? -c->v : c->v) * 5 / 8;
    spark_new(l->x, l->y, l->z + CM(80), BYDIR(v, l->ahead[0]), BYDIR(v, l->ahead[1]), 900, 36, size, burst < 40 ? 0xAAB : 0x889, SPARK_SMOKE);
  }
  if (c->did & (DID_SCRAPE | DID_SLAM) && g_beats % 2){
    int side = c->at.across > 0 ? 1 : -1;
    struct Lie* l = &c->lie;
    int out = side * CM(98);
    spark_new(l->x + BYDIR(out, l->right[0]), l->y + BYDIR(out, l->right[1]), l->z + BYDIR(out, l->right[2]) + CM(45), BYDIR(c->v, l->ahead[0]) / 2, BYDIR(c->v, l->ahead[1]) / 2, 1500, 20, 5, 0x5CF, SPARK_LIGHT);
  }
}

/* We and it. */
static void cars_touch(void){
  struct Rival* r = &g_rival;
  int hard = cars_meet(&me.car, &r->car, r->half);
  if (!hard) return;
  if (r->who == RIVAL_SEVEN){
    /* Nobody hurts anybody here. */
    if (hard > SPEED(3) || g_beats % 16 == 0) audio_effect(SFX_HIT_LIGHT, 150);
    if (hard == HIT_SHUNT || hard > SPEED(8)) seven_hit(r);
    return;
  }
  if (r->open && hard > SPEED(4)){
    /* It could not hold its line anyway: it goes, we stay. */
    r->struck = 1;
    me.shake = 6;
    audio_effect(SFX_SHUNT_HIT, 240);
  } else if (hard == HIT_SHUNT){
    thrown = 40;
    audio_effect(SFX_SHUNT_HIT, 240);
  } else if (hard == HIT_SHUNTED){
    me.thrown = 50;
    me.shake = 10;
    thrown = 0;
    audio_effect(SFX_SHUNT_HIT, 240);
  } else if (hard > SPEED(22)){
    audio_effect(SFX_HIT, 230);
    me_hurt();
  } else if (g_beats % 8 == 0) audio_effect(SFX_HIT_LIGHT, 130);
}

/* ---- The course of a duel ---- */

/* How fast somebody has to go by to wake it. */
static int wakes(void){
  int p = g_region.things[place].p[2];
  return p ? SPEED(p) : SPEED(11);
}

static void begin(void){
  struct Rival* r = &g_rival;
  r->phase = PHASE_DUEL;
  lasted = 0;
  r->beats = 1;
  lost = 0;
  r->away = 0;
  r->rest = 150;
  traffic_quiet(g_region.things[place].p[1]);
  audio_effect(SFX_HORN_CAR + r->who, 230);
  says(r->who == RIVAL_SEVEN ? "" : st.stage >= 9 ? "*_day" : "_start");
  radio_piece(looks[r->who].piece, LAYER_STAGE_1);
}

/* Beaten: it rolls out, and what it has kept for us changes hands. */
static void beaten(void){
  static short gives[RIVALS] = {0, PART_SHUNT, PART_MAGNETS, 0, PART_SKIRT, PART_WING, PART_OLD_LAMPS, 0};
  struct Rival* r = &g_rival;
  if (r->who == RIVAL_SEVEN){
    seven_leads(r);
    if (r->beats != 1) return;
    st.rivals |= 1 << RIVAL_SEVEN;
    st.year_done = 1;
    g_keep = 1;
    return;
  }
  r->warn = WARN_DROP;
  r->warned += 1;
  r->speed = fx_max(SPEED(40) - SPEED(40) / 300 * r->beats, SPEED(9));
  r->across = r->car.lie.right_side - M(2);
  /* What has been won is ours at once, whatever happens in the next second; it is shown a little later. */
  static int faster;                 /* than ever before, by day */
  if (r->beats == 1){
    if (st.stage >= 9){
      int best = st.duels[r->who];
      faster = best && lasted < best;
      if (!best || faster) st.duels[r->who] = lasted;
    } else {
      st.rivals |= 1 << r->who;
      if (gives[r->who]) st.parts |= gives[r->who];
    }
    g_keep = 1;
  }
  if (r->beats == 60 && st.stage >= 9){
    /* Nothing changes hands by day but the time that it took. */
    char text[24];
    int took = lasted / 6;
    char* end = number_text(text, took / 600);
    *end++ = ':';
    if (took / 10 % 60 < 10) *end++ = '0';
    end = number_text(end, took / 10 % 60);
    *end++ = '.';
    end = number_text(end, took % 10);
    if (faster) *end++ = '!';
    *end = 0;
    radio_note(text, 420);
    traffic_quiet(OTHERS);
    audio_effect(SFX_DUEL_WIN, 230);
    radio_piece(0, 0);
    return;
  }
  if (r->beats == 60){
    traffic_quiet(OTHERS);
    audio_effect(SFX_DUEL_WIN, 230);
    radio_piece(0, 0);
    /* What it is for one sees where one gets it: the key, once. */
    if (r->who == RIVAL_ODETTE) hud_key(KEY_SHUNT);
    if (r->who == RIVAL_VEIT) hud_key(KEY_GLIDE);
    if (r->who == RIVAL_SAL) hud_key(KEY_FLASH);
    audio_effect(SFX_PART_GET, 230);
  }
  if (r->beats > 400 && (r->gap == ROAD_FAR || fx_abs(r->gap) > M(250))) r->who = 0;
}

void rival_beat(void){
  struct Rival* r = &g_rival;
  if (!r->who) return;
  int across;
  r->beats += 1;
  burst += 1;
  if (r->hurt) r->hurt -= 1;
  if (r->rest) r->rest -= 1;
  r->gap = road_gap(&r->car.at, &me.car.at, &across);
  r->aside = across;
  if (r->phase == PHASE_WAITS){
    /* It stands with its hazard lights on; when we come up from behind it rolls out before us. */
    int day = st.stage >= 9;
    int comes = !day && r->gap != ROAD_FAR && r->gap < 0 && r->gap > -M(160) && me.car.v > wakes();
    r->warn = WARN_NONE;
    /* By day somebody has to ask. */
    if (day){
      if (me.flash == 24 && r->gap != ROAD_FAR && fx_abs(r->gap) < M(90)) begin();
      return;
    }
    r->speed = SPEED(27);
    if (comes || r->car.v > SPEED(2)) r->across = r->across * 31 / 32;
    if (r->gap != ROAD_FAR && fx_abs(r->gap) < M(48) && me.car.v > wakes()) begin();
    else if (comes && me.flash == 24) begin();
    if (r->phase == PHASE_WAITS){
      if (comes) drive();
      else if (r->car.v) r->car.v = 0;
      return;
    }
  }
  if (r->phase == PHASE_DUEL){
    /* Our last lamp is out: a word in the dark, every second time one that helps. */
    static int falls;
    static int by;
    if (by != r->who) falls = 0;
    by = r->who;
    if (me.dark == 24) says(++falls & 1 ? "*_won" : "*_wins");
    /* And one for whoever does not get anywhere, once a minute. */
    static int vain;
    static int burning;
    vain = r->lamps != burning || r->beats < 2 ? 0 : vain + 1;
    burning = r->lamps;
    if (vain % 3600 == 2700 && r->away < 60) says("*_wins");
    r->open = 0;
    lasted += 1;
    r->seen += 1;
    r->away = r->gap == ROAD_FAR || fx_abs(r->gap) > M(LEFT_BEHIND) ? r->away + 1 : 0;
    if (r->away == 150 && me.car.v > SPEED(14) && lost < 4 && !dead_end()){
      /* One of us has missed the turning. It knows the short cuts, and comes up from behind. */
      struct Spot s = me.car.at;
      int back = fx_cos(me.car.course) < 0;
      s.along += back ? M(64) : -M(64);
      s.across = 0;
      s.yaw = back ? ANGLE_HALF : 0;
      if (road_cross(&s) >= 0){
        car_place(&r->car, s.edge, s.along, 0, fx_cos(s.yaw) < 0);
        r->car.v = me.car.v;
        r->act = r->act_beats = r->away = 0;
        r->warn = WARN_NONE;
        r->rest = 150;
        lost += 1;
        audio_effect(SFX_HORN_CAR + r->who, 200);
      }
    }
    if (r->away > 420){
      /* Whoever really leaves it finds it at its place again, as it was when he left. */
      says("*_lost");
      traffic_quiet(OTHERS);
      set_out(0);
      radio_piece(0, 0);
      return;
    }
    if (r->beats % 1200 == 0 && lost) lost -= 1;
    its_beat(r);
    int stage = rival_stage();
    radio_piece(looks[r->who].piece, LAYER_STAGE_1 | (stage > 0 ? LAYER_STAGE_2 : 0) | (stage > 1 ? LAYER_STAGE_3 : 0));
  } else beaten();
  drive();
  if (r->phase == PHASE_DUEL) cars_touch();
}

/* ---- Pictures ---- */

/* Whoever waits for us has the hazard lights on, and those are seen from two kilometres away, whatever roads lie
 * between: in the right direction, but drawn so near that the haze does not take them. */
#define SEEN_AT 420                  /* metres */
static void waits_draw(struct Rival* r, struct Frame* f){
  if (r->phase != PHASE_WAITS || r->who == RIVAL_SEVEN || st.stage >= 9 || g_beats >> 5 & 1) return;
  int dx = r->car.lie.x - me.car.lie.x, dy = r->car.lie.y - me.car.lie.y, dz = r->car.lie.z - me.car.lie.z;
  int far = fx_near_hypot(dx, dy) >> 16;
  if (far < 150 || far > 2000) return;
  int near = fx_min(far, SEEN_AT);
  int x = me.car.lie.x + dx / far * near, y = me.car.lie.y + dy / far * near, z = me.car.lie.z + dz / far * near + CM(90);
  int side = CM(130) + near * 1500;
  for (int k = -1; k <= 1; k += 2) glow_add(f, x - dy / far * k * (side >> 8) / 256, y + dx / far * k * (side >> 8) / 256, z, 60 + near * 8, 0x1AF, GLOW_ROUND, 0);
}

void rival_draw(struct Frame* f){
  struct Rival* r = &g_rival;
  if (r->who) waits_draw(r, f);
  if (!r->who || r->gap == ROAD_FAR || fx_abs(r->gap) > M(700)) return;
  struct Look* k = &looks[r->who];
  struct Car* c = &r->car;
  unsigned lamps = k->head | k->fog;
  int blink = (r->warned >> 3 & 1) == 0;
  /* Its own lamps go out as ours do. The tail lamps are what one sees most, so they tell it, too. */
  int left = r->phase == PHASE_WAITS || r->who == RIVAL_SEVEN ? r->most : r->lamps;
  if (left > r->most / 2) lamps |= k->tail;
  else if (left > 1 || g_beats % 23 > 5) lamps |= k->tail & -k->tail;
  if (r->warn == WARN_LEFT && blink) lamps |= k->left;
  if (r->warn == WARN_RIGHT && blink) lamps |= k->right;
  if (r->warn == WARN_DROP && blink) lamps |= k->left | k->right;
  if (r->warn == WARN_BRAKE || c->dive > 100) lamps |= k->brake;
  if (r->warn == WARN_REVERSE) lamps |= k->reverse;
  if (r->phase == PHASE_WAITS && !(g_beats >> 5 & 1)) lamps |= k->left | k->right;
  struct FigureDraw* d = car_draw(f, c, k->fig, lamps, -1);
  if (d){
    d->shine = 220;
    if (c->stun){ d->tint = 0xFFF; d->look = r->hurt > 90 ? LOOK_TINTED : LOOK_PLAIN; d->much = 120; }
    /* The first poses of all of them are the same: standing, braking, faster, drifts, steering, landing. */
    if (r->who == RIVAL_ODETTE) d->pose = d->pose2 = (short)figure_wave(k->fig, 0, g_beats / 6);
    if (c->dive > 100){ d->pose2 = 1; d->mix = 200; }
    else if (c->wheel){ d->pose2 = (short)(figure_pose(k->fig, c->wheel < 0 ? 5 : 6)); d->mix = (short)fx_abs(c->wheel); }
  }
  its_draw(r, f);
  if (burst < BURST_BEATS){
    int at[3];
    hit_at(r, at);
    burst_draw(f, at, &c->lie, burst);
  }
  int bright = r->warn == WARN_RAM;
  /* Veit's own lamp is out in the last third: one follows his tracks. */
  if (!(r->who == RIVAL_VEIT && r->phase == PHASE_DUEL && rival_stage() > 1)) beam_add(f, c, 3, 0, bright ? 90 : k->beam, bright ? 0xFFFFFF : 0xFFE0B0);
  if (fx_abs(r->gap) < M(90)){
    int closing = me.car.v - c->v;
    audio_other(0, k->engine, c->v / 656 * 60, fx_abs(r->gap) >> 16, (r->gap < 0 ? closing : -closing) / 656 * 60, fx_clamp(-r->aside >> 12, -64, 64));
  }
}
