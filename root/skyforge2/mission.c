/* The course of a mission: phases, goals, points, lives, the radio, the edge of the field, the last page's numbers. What
 * happens in it stands in its own file (mission.h). */
#include "mission.h"
#include "land_load.h"
#include "ribbon.h"
#include "giant.h"
#include "save.h"
#include "course.h"
#include "icons.h"
#include "spark.h"
#include "plat.h"

struct Mission mission;

/* The three functions of each mission's file: the compiler takes none in tables, so they are entered at the start. */
struct Script {
  void (*open)(void);
  void (*beat)(void);
  void (*draw)(struct Frame* f);
  void (*shut)(void);
};
static struct Script scripts[MISSION_SLOTS];

#define CHAIN_MOST 8
#define INTRO_BEATS 105              /* the eye comes round, and the stick is ours */
#define PLANE_POINTS 1500            /* at the end for every aircraft that is left */
#define COMPANY 900                  /* metres within which somebody has to be for the time of a chain to run */
#define OVER_BEATS 210               /* the last picture, before the page with the points; */
#define OVER_LEAST 50                /* after so many ENTER goes there at once */
#define EDGE 300                     /* metres beyond the land where the field ends at the latest */
#define OUTSIDE_BEATS 300            /* so long one may be outside the field */
#define LIVES 3                      /* aircraft, with the one we fly */

static int intro;                    /* beats left */
static int outside;                  /* beats outside the field */
static int clock;                    /* beats left, 0: none */
static char* clock_label;
static char* why;                    /* it has been lost */

/* A word over the picture, and one below it that says what for. */
static char* shout;
static int shout_beats;
static char* gain_why;
static int gain;                     /* points that are being shown */
static int gain_beats;

/* ---- The radio ---- */

#define SPEECHES 3
/* A line for the radio and who says it (HUD_*); the text is not copied. */
struct Speech {
  int who;
  char* text;
};
static struct Speech speech[SPEECHES];
static int speeches;                 /* the first one is on the air */
static int speech_beats;             /* left of it */

static int length_of(char* s){
  int n = 0;
  while (s[n]) ++n;
  return n;
}

/* The first line begins. It stays long enough to be read, or as long as the voice needs. */
static void on_air(void){
  speech_beats = 70 + length_of(speech[0].text) * 5 / 2;
#ifdef AUDIO_LINES
  int spoken = audio_line(speech[0].who, speech[0].text);
  if (spoken > speech_beats) speech_beats = spoken;
#endif
}

void say(int who, char* text){
  if (speeches >= SPEECHES) return;
  speech[speeches].who = who;
  speech[speeches].text = text;
  if (!speeches++) on_air();
}

/* Whoever speaks and whoever waits to speak are cut off. */
void say_now(int who, char* text){
  speeches = 0;
  say(who, text);
}

int radio_busy(void){ return speeches; }

/* When a line is over the next one moves up. */
static void radio_beat(void){
  if (!speeches || --speech_beats > 0) return;
  for (int i = 1; i < speeches; ++i){
    speech[i - 1].who = speech[i].who;
    speech[i - 1].text = speech[i].text;
  }
  if (--speeches) on_air();
}

/* ---- For the files of the missions ---- */

void mission_start(int x, int y, int above, int yaw){
  mission.start[0] = x;
  mission.start[1] = y;
  mission.start[2] = above;
  mission.start[3] = yaw;
}

static int safe_points;              /* what the pilot had at the last checkpoint and keeps when shot down */

static void goals_clear(void){
  hud.alarm = NULL;
  for (int i = 0; i < HUD_GOALS; ++i){
    hud.goal[i].text = NULL;
    hud.goal[i].count = 0;
    hud.goal[i].need = 0;
  }
  for (int i = 0; i < HUD_MARKS; ++i) hud.mark[i].x = 0;
}

/* A checkpoint: half the hull is mended (all of it where it is meant to be easy), everything is loaded, and the points so far
 * are safe. */
void mission_next(void){
  struct Target* t = &g_target[TARGET_ME];
  ++mission.phase;
  mission.since = -1;                /* the next beat is its first */
  safe_points = mission.points;
  if (t->hull) t->hull = g_skill < 110 ? t->hull_most : fx_min(t->hull + t->hull_most / 2, t->hull_most);
  me.hull = t->hull;
  goals_clear();
  arms_fill();
  me.bird.boost = BOOST_MOST;
  audio_effect(SFX_JINGLE_CHECKPOINT, 230);
}

void goal_set(int slot, char* text, int need){
  hud.goal[slot].text = text;
  hud.goal[slot].count = 0;
  hud.goal[slot].need = need;
}

/* Forwards it ticks, and rings when it is full; backwards it is silent. */
void goal_count(int slot, int n){
  if (n == hud.goal[slot].count) return;
  if (n > hud.goal[slot].count) audio_effect(n >= hud.goal[slot].need ? SFX_GLYPH_DONE : SFX_STONE_TICK, 220);
  hud.goal[slot].count = n;
}

void dare_count(int n, int need){
  hud.dared = fx_min(n, need);
  hud.dares = need;
}

int goal_full(int slot){ return hud.goal[slot].need && hud.goal[slot].count >= hud.goal[slot].need; }

void mission_clock(int beats, char* label){
  clock = beats;
  clock_label = label;
}

int mission_time(void){ return clock; }

void mission_mark(int slot, int x, int y, int z, char* text){
  hud.mark[slot].x = x;
  hud.mark[slot].y = y;
  hud.mark[slot].z = z;
  hud.mark[slot].text = text;
  hud.mark[slot].how = 0;
}

void mission_mark_how(int slot, int how){ hud.mark[slot].how = how; }

void mission_bar(char* name, int part){
  hud.bar = name;
  hud.part = part;
  hud.shut = 0;
}

void mission_bar_shield(void){ hud.shut = 1; }

/* Cyan with a shield, for something of ours; it stays until it is called with NULL or all is over. */
void mission_guard(char* name, int part){
  hud.guard = name;
  hud.guarded = part;
}

int fell(int kind){
  int n = 0;
  for (int i = 0; i < g_events; ++i) if (g_event[i].what == EVENT_DOWN && g_event[i].kind == kind) ++n;
  return n;
}

int mission_over(int x, int y, int above){ return (land_surface(M(x), M(y)) >> 16) + above; }

void mission_shout(char* text){
  shout = text;
  shout_beats = 100;
}

void mission_points(int n, char* reason){
  mission.points += n;
  gain = gain_beats > 0 && gain_why == reason ? gain + n : n;
  gain_why = reason;
  gain_beats = 80;
}

/* ---- The supply drone ---- */

#define SUPPLY_REACH 36              /* metres: whoever looks to be in the ring is in it, though the eye is above and behind */
#define SUPPLY_MENDS 40
#define SUPPLY_NEEDED 62             /* with less hull than this one comes by itself, */
#define SUPPLY_HELPS 90              /* and with less than this one is told where it is */
static int supply;                   /* number of the flyer, NONE */

int mission_supplies(void){ return supply == NONE ? NONE : flyer_target(supply); }

void mission_supply(int x, int y, int above){
  if (mission_supplies() != NONE) return;
  supply = flyer_new(KIND_BALLOON, SIDE_US, x, y, mission_over(x, y, above), 0);
  int t = mission_supplies();
  /* No stray shell is to take it from us. */
  if (t != NONE) g_target[t].bits |= TARGET_CLOSED;
}

/* Once in every phase a drone comes to whoever has been flying with little hull for some seconds, some way ahead of us; not
 * under a roof, not where everything over 45 metres is shot at, not in the last fight of all nor in the long day, and not on
 * HARD. */
#define LOW_BEATS 420
static void relief(void){
  static int low, given;             /* beats; the phase that has had its drone, from one */
  struct Bird* b = &me.bird;
  if (mission.since < 2){
    low = 0;
    if (mission.since < 0 || mission.phase + 1 != given) given = 0;
  }
  if (g_skill > 160 || mission.number == 13 || mission.number == 15 || mission.number >= MISSIONS || given) return;
  low = g_target[TARGET_ME].hull < SUPPLY_NEEDED ? low + 1 : 0;
  if (low < LOW_BEATS) return;
  int x = (b->x >> 16) + (620 * fx_cos(b->yaw) >> 14), y = (b->y >> 16) + (620 * fx_sin(b->yaw) >> 14);
  if (fx_near_hypot(x - mission.middle[0], y - mission.middle[1]) > mission.far - 300) return;
  mission_supply(x, y, fx_max(110, (b->z - land_surface(M(x), M(y))) >> 16));
  given = mission.phase + 1;
}

/* Shows where the drone is to whoever needs it, and lets go of it when somebody has flown through its ring. */
static void supply_beat(void){
  int slot = mission_supplies();
  struct HudMark* m = &hud.mark[HUD_MARKS - 1];
  static char* word = "SUPPLY";
  if (slot == NONE){
    if (m->text == word) m->x = 0;
    relief();
    return;
  }
  struct Target* t = &g_target[slot];
  struct Target* me_slot = &g_target[TARGET_ME];
  if (me_slot->hull < SUPPLY_HELPS && !m->x){
    /* Green as its ring: yellow is what the mission wants, and this one only helps. */
    mission_mark(HUD_MARKS - 1, t->x >> 16, t->y >> 16, t->z >> 16, word);
    mission_mark_how(HUD_MARKS - 1, MARK_OPEN);
  }
  if (us_near(t->x, t->y, t->z) > SUPPLY_REACH) return;
  me_slot->hull = fx_min(me_slot->hull + SUPPLY_MENDS, me_slot->hull_most);
  me.hull = me_slot->hull;
  arms_fill();
  me.bird.boost = BOOST_MOST;
  spark_burst(t->x, t->y, t->z, PER_BEAT(2200), 26, 60, 260, 0x6F8, SPARK_LIGHT);
  audio_effect(SFX_JINGLE_CHECKPOINT, 235);
  flyer_withdraw(supply);
  supply = NONE;
  if (m->text == word) m->x = 0;
}

/* The ring one has to fly through, wide enough to be seen from a kilometre. */
static void supply_draw(struct Frame* f){
  int slot = mission_supplies();
  if (slot == NONE) return;
  struct Target* t = &g_target[slot];
  glow_add(f, t->x, t->y, t->z, 5600 + (fx_sin(g_beats * 900) >> 5), 0x5F8, GLOW_RING);
  glow_add(f, t->x, t->y, t->z + M(4), 1500, 0x8FB, GLOW_ROUND);
}

/* ---- Won and lost ---- */

int mission_prize(int number){
  if (number == 4) return 2;
  if (number == 6) return 16 + ARM_HAMMER;
  if (number == 8) return 3;
  if (number == 12) return 16 + ARM_SWARM;
  if (number == 16) return 4;
  if (number == 20) return 16 + ARM_LANCE;
  if (number == 23) return 5;
  return 0;
}

/* The points for hull, planes, time and the bonus goal are added here, then the medal is chosen and what it brings
 * unlocked. */
void mission_won(void){
  if (mission.over) return;
  struct MissionInfo* info = &g_missions[mission.number];
  mission.over = 1;
  g_slow = 80;
  mission.hull_points = me.hull * 10 + mission.lives * PLANE_POINTS;
  mission.time_points = fx_max(0, (5 * 3600 - mission.beats) / 6);
  mission.bonus_points = mission.bonus > 0 ? 2000 : 0;
  mission.points += mission.hull_points + mission.time_points + mission.bonus_points;
  int hundreds = mission.points / 100;
  mission.medal = hundreds >= info->gold ? 4 : hundreds >= info->silver ? 3 : hundreds >= info->bronze ? 2 : 1;
  /* Whoever has kept his plane and done what was dared has flown well, whatever the points say. */
  if (mission.bonus > 0 && mission.lives == LIVES && mission.medal < 3){
    mission.medal = 3;
    mission.raised = 1;
  }
  int before = st.medal[mission.number];
  mission.fresh = mission.medal > before;
  if (mission.fresh) st.medal[mission.number] = mission.medal;
  if (mission.points > st.best[mission.number]) st.best[mission.number] = mission.points;
  int p = mission_prize(mission.number);
  if (p && !before){
    mission.unlocked = p;
    if (p >= 16) st.arms |= 1 << (p - 16);
    else st.planes |= 1 << (p - 1);
  }
  mission_shout("MISSION WON");
  audio_effect(mission.medal == 4 ? SFX_JINGLE_GOLD : mission.medal == 3 ? SFX_JINGLE_SILVER : SFX_JINGLE_BRONZE, 245);
  goals_clear();
  hud.bar = hud.guard = NULL;
  g_keep = 1;
}

void mission_lost(char* reason){
  if (mission.over) return;
  mission.over = -1;
  why = reason;
  mission_shout(mission.number > MISSIONS ? "THE DAY IS OVER" : "MISSION LOST");
  audio_effect(SFX_JINGLE_LOST, 235);
  goals_clear();
  hud.bar = hud.guard = NULL;
}

static char* failed;                 /* what has gone wrong in this beat */

void mission_failed(char* reason){
  if (mission.lives < 2) mission_lost(reason);
  else failed = reason;
}

/* ---- Its course ---- */

static int downfall;                 /* beats since a great flier has been brought down, 0: nobody has */
static int downfall_struck;          /* when he struck the ground, 0: not yet */

/* Nobody is in the air or on the ground but us; the giants sleep. */
static void clear(void){
  supply = NONE;
  downfall = 0;
  targets_open();
  shots_open();
  air_open();
  ground_open();
  lumps_open();
  blast_clear();
  giants_open();
  hud.bar = NULL;
}

/* Puts our plane where the last mission_start said. */
static void take_place(void){
  game_place(M(mission.start[0]), M(mission.start[1]), M(mission.start[2]), DEGREES(mission.start[3]));
}

void mission_is(int number, void (*open)(void), void (*beat)(void), void (*draw)(struct Frame* f)){
  scripts[number].open = open;
  scripts[number].beat = beat;
  scripts[number].draw = draw;
}

void mission_ends(int number, void (*shut)(void)){ scripts[number].shut = shut; }

int mission_runs(void){ return mission.number && !mission.over && !intro; }

void mission_begin(int number){ mission_from(number, 0); }

void mission_from(int number, int phase){
  struct MissionInfo* info = &g_missions[number];
  if (mission.number) mission_shut();
  st.stage = info->stage;
  int takes = mission_takes(number);
  if (takes && !(takes & (1 << st.arm[0] | 1 << st.arm[1]))) st.arm[1] = takes >> info->special[0] & 1 ? info->special[0] : info->special[1];
  st.giants = 0;
  st.waters = 0;
  static short zones[7] = {BIOME_EMERALD, BIOME_EMERALD, BIOME_CITADEL, BIOME_SHALLOWS, BIOME_CALDERA, BIOME_CRYO, BIOME_TAKEN};
  g_biome = zones[fx_clamp(info->front, 0, 6)];
  course_restore();
  fill_words((unsigned*)&mission, 0, sizeof(struct Mission) / 4);
  mission.number = number;
  mission.phase = phase;
  supply = NONE;
  failed = NULL;
  mission.lives = LIVES;
  mission.far = 2600;
  safe_points = 0;
  mission.middle[0] = info->x;
  mission.middle[1] = info->y;
  goals_clear();
  speeches = 0;
  clock = 0;
  outside = 0;
  shout_beats = 0;
  gain_beats = 0;
  why = NULL;
  mission_start(info->x, info->y, info->z, info->yaw);
  if (scripts[number].open) scripts[number].open();
  take_place();
  intro = INTRO_BEATS;
  me.leads = LEADS_MISSION;
  me.swing = DEGREES(165);
  mission_shout(info->name);
  shout_beats = 170;
  if (!info->boss) audio_music(info->front < 3 ? MUSIC_BATTLE_1 : info->front == 3 ? MUSIC_BATTLE_2 : info->front == 4 ? MUSIC_BATTLE_3 : MUSIC_BATTLE_4);
}

int mission_fell(void){
  if (!mission.number) return 0;
  if (mission.over) return 1;
  if (--mission.lives <= 0){
    mission.lives = 0;
    mission_lost(mission.number > MISSIONS ? hud.goal[0].text : "SHOT DOWN");
    me.wreck = 1;
    return 1;
  }
  /* In the long day nothing is begun again: the next plane joins the fight as it stands. */
  if (mission.number > MISSIONS){
    shots_open();
    arms_open(st.arm[0], st.arm[1]);
    me.hull = g_target[TARGET_ME].hull = g_target[TARGET_ME].hull_most;
    mission.chain = 0;
    outside = 0;
    mission_shout(mission.lives == 1 ? "LAST PLANE" : "TWO PLANES LEFT");
    take_place();
    return 1;
  }
  /* What a giant has taken in this phase it keeps: the next plane goes on where this one fell. */
  int giant = g_giant.who, stage = g_giant.stage, hits = g_giant.hits;
  clear();
  arms_open(st.arm[0], st.arm[1]);
  mission.points = safe_points;
  mission.since = -1;
  mission.chain = 0;
  outside = 0;
  goals_clear();
  mission_shout(mission.lives == 1 ? "LAST PLANE" : "TWO PLANES LEFT");
  if (scripts[mission.number].open) scripts[mission.number].open();
  if (giant != NONE && g_giant.who == giant && g_giant.stage == stage && hits > 0) g_giant.hits = hits;
  take_place();
  return 1;
}

/* What the land has done for us, mostly behind our back, somebody has seen. */
#define PRAISE_GAP 1500              /* beats between two such words */
#define PRAISE_HULL 35               /* nobody jokes about who has hit the hill when we are about to follow him */
static void praise(int how){
  static int rest, turn;
  if (mission.beats < rest && mission.beats > rest - PRAISE_GAP) return;
  if (radio_busy() || me.hull < PRAISE_HULL) return;
  rest = mission.beats + PRAISE_GAP;
  ++turn;
  if (how == HOW_WALL){
    if (turn % 3 == 0) say(HUD_MAGPIE, "THAT ONE FOUND THE HILL.\nALL BY HIMSELF.");
    else if (turn % 3 == 1) say(HUD_MAGPIE, "FLY LOWER. THEY CANNOT.");
    else say(HUD_WREN, "THE HILL SCORES AGAIN.");
  } else {
    if (turn & 1) say(HUD_WREN, "THEY CANNOT SWIM.\nGOOD TO KNOW.");
    else say(HUD_MAGPIE, "THERE THEY GO.\nALL THE WAY TO THE SEA.");
  }
}

/* Points for whoever has been brought down: more for several in a row, twice as many for what the land or a ram has done,
 * half for what our wing has done. */
static void count(void){
  static char* deeds[8] = {"", "", "", "", "FLOOD", "CRASH", "RAM", ""};
  for (int i = 0; i < g_events; ++i){
    struct Event* e = &g_event[i];
    if (e->what != EVENT_DOWN || e->a < 0 || g_target[e->a].side == SIDE_US) continue;
    int ours = e->by == TARGET_ME || e->how == HOW_WALL || e->how == HOW_FLOOD;
    int worth = g_target[e->a].worth;
    if (!ours){
      mission.points += worth >> 1;
      continue;
    }
    mission.chain = mission.chain_rest ? fx_min(mission.chain + 1, CHAIN_MOST) : 1;
    mission.chain_rest = CHAIN_BEATS;
    audio_shot(SFX_KILL, fx_min(fx_hypot3(e->x - me.bird.x, e->y - me.bird.y, e->z - me.bird.z) >> 17, 300), mission.chain);
    if (e->how == HOW_WALL || e->how == HOW_FLOOD) praise(e->how);
    char* deed = deeds[e->how & 7];
    mission_points(worth * mission.chain * (deed[0] ? 2 : 1), deed);
  }
  /* Its time only runs while there is somebody to shoot at. */
  static int company;
  if (!mission.chain_rest) return;
  if (!(mission.beats & 7)) company = target_find(SIDE_FOE, me.bird.x, me.bird.y, me.bird.z, NULL, 0, M(COMPANY)) != NONE;
  if (company && !--mission.chain_rest) mission.chain = 0;
}

/* Whoever leaves the field is called back, and then turned round. */
static void field(void){
  int far = fx_near_hypot((me.bird.x >> 16) - mission.middle[0], (me.bird.y >> 16) - mission.middle[1]);
  /* Beyond the edge of the land there is nothing, however large the field is. */
  int beyond = -us_inside();
  if (me.leads == LEADS_BACK){
    if (far < mission.far - 250 && beyond < 0){
      me.leads = 0;
      outside = 0;
    }
    return;
  }
  if (far < mission.far && beyond < EDGE){
    outside = 0;
    return;
  }
  if (++outside == 1) audio_effect(SFX_RATCHET, 220);
  if (outside > OUTSIDE_BEATS || far > mission.far + 500 || beyond > EDGE + 500) me.leads = LEADS_BACK;
}

#define SEEN_WELL 420                /* metres from which a deed fills the picture */
void mission_watch(int x, int y, int z, int beats){ mission_watch_large(x, y, z, beats, SEEN_WELL); }

void mission_watch_large(int x, int y, int z, int beats, int well){
  if (me.leads || me.falling || mission.over || scene_runs()) return;
  me.watch_at[0] = M(x);
  me.watch_at[1] = M(y);
  me.watch_at[2] = M(z);
  me.watch_beats = beats;
  me.watch_well = well;
  me.leads = LEADS_WATCH;
  g_slow = fx_max(g_slow, 45);
}

#define DOWNFALL_MOST 400            /* so many beats at most the eye follows a great one down, */
#define DOWNFALL_STAYS 75            /* and so long it stays where he has struck */
#define DOWNFALL_WELL 75             /* metres from which he is seen well */
int mission_downfall(int slot){
  struct Target* t = &g_target[slot];
  if (!downfall++){
    downfall_struck = 0;
    goals_clear();
    hud.bar = NULL;
    mission_watch_large(t->x >> 16, t->y >> 16, t->z >> 16, DOWNFALL_MOST, DOWNFALL_WELL);
    g_slow = fx_max(g_slow, 80);
  }
  if (t->kind == KIND_ACE && !t->hull){
    me.watch_at[0] = t->x;
    me.watch_at[1] = t->y;
    me.watch_at[2] = t->z;
    t->vz -= PER_BEAT(30);           /* like a stone: nobody wants to wait */
    if (downfall % 16 == 8){
      int x = t->x + spark_about(M(7));
      int y = t->y + spark_about(M(7));
      fx_burst(BLAST_MEDIUM | BLAST_THORN, x, y, t->z, 0, 0, 0);
      audio_shot(SFX_BLAST_MED, fx_near_hypot(x - me.bird.x, y - me.bird.y) >> 16, 0);
    }
  } else if (!downfall_struck){
    downfall_struck = downfall;
    int* at = me.watch_at;
    for (int k = 0; k < 3; ++k){
      int turn = k * DEGREES(120) + DEGREES(40);
      fx_burst(BLAST_LARGE | BLAST_THORN, at[0] + BYDIR(M(17), fx_cos(turn)), at[1] + BYDIR(M(17), fx_sin(turn)), at[2] + M(6 + 7 * k), 0, 0, 0);
    }
    spark_burst(at[0], at[1], at[2] + M(6), PER_BEAT(4200), 40, 90, 160, 0xF9F, SPARK_LIGHT);
    spark_burst(at[0], at[1], at[2] + M(4), PER_BEAT(2400), 26, 110, 700, 0x546, SPARK_PUFF);
    audio_shot(SFX_BLAST_LARGE, fx_near_hypot(at[0] - me.bird.x, at[1] - me.bird.y) >> 16, 0);
    me.shake = fx_max(me.shake, 130);
  }
  if (downfall > 40 && !me.leads) return 1;
  return downfall >= DOWNFALL_MOST || (downfall_struck && downfall - downfall_struck >= DOWNFALL_STAYS);
}

/* The stick while somebody else holds it: level at the beginning and the end and while we look at a deed, back to the middle
 * from outside. */
void mission_leads(struct Stick* s){
  struct Bird* b = &me.bird;
  fill_words((unsigned*)s, 0, sizeof(struct Stick) / 4);
  if (b->above < (me.leads == LEADS_WATCH ? M(70) : M(30))) s->climb = 120;
  if (me.leads != LEADS_BACK) return;
  int off = fx_turn(b->yaw, fx_atan2(M(mission.middle[1]) - b->y, M(mission.middle[0]) - b->x));
  s->turn = fx_clamp(-off / 16, -256, 256);
}

/* ---- Keys that one has not used yet ---- */

#define TEACH_GAP 420                /* beats between two hints */
#define TEACH_UNTIL 9                /* the first mission without hints: by then one knows */

/* The key that would help in this moment, NONE. */
static int helps(void){
  struct Bird* b = &me.bird;
  if (mission.number == 1 && mission.phase == 0 && mission.since > 30 && mission.since < 420) return KEY_STEER;
  if (arms.warned) return st.keys[KEY_FLARE] < 3 && arms.flares ? KEY_FLARE : KEY_ROLL;
  if (me.stung > 110) return KEY_ROLL;
  for (int i = 0; i < HUD_MARKS; ++i){
    struct HudMark* m = &hud.mark[i];
    if (m->x && arms.special[arms.which] != ARM_BOMBS && arms.special[1 - arms.which] == ARM_BOMBS && arms.target == NONE && fx_near_hypot(M(m->x) - b->x, M(m->y) - b->y) < M(900)) return KEY_SWAP;
  }
  if (arms.target == NONE) return NONE;
  struct Target* t = &g_target[arms.target];
  int dx = t->x - b->x, dy = t->y - b->y, far = fx_near_hypot(dx, dy) >> 16, off = fx_abs(fx_turn(b->yaw, fx_atan2(dy, dx)));
  if (off < DEGREES(12) && far < 620 && st.keys[KEY_FIRE] < 3) return KEY_FIRE;
  if (t->lock == 256 && arms.left[arms.which]) return KEY_SPECIAL;
  if (off > DEGREES(140) && far > 160) return KEY_LOOP;
  if (off > DEGREES(60) && far < 420) return KEY_BRAKE;
  if (off < DEGREES(30) && far > 900) return KEY_BOOST;
  return NONE;
}

/* Show a key in the moment in which it helps, to whoever has never used it. */
static void teach(struct Input* in){
  static int wants[KEYS_SHOWN] = {0, IN_FIRE, IN_DROP, IN_PUSH, IN_BRAKE, IN_ROLL, IN_FLARE, IN_LOOP, IN_SWAP, IN_NEXT};
  static int rest;
  for (int k = 1; k < KEYS_SHOWN; ++k) if (in->pressed & wants[k]) st.keys[k] = 3;
  if (mission.number >= TEACH_UNTIL || intro || speeches || rest-- > 0) return;
  int k = helps();
  if (k == NONE || st.keys[k] >= 3){
    rest = 0;
    return;
  }
  hud_key(k);
  rest = TEACH_GAP;
}

void mission_beat(struct Input* in){
  radio_beat();
  if (shout_beats) --shout_beats;
  if (gain_beats) --gain_beats;
  hud.clock = clock;
  hud.label = clock_label;
  hud.face = speeches ? speech[0].who : 0;
  hud.radio = speeches ? speech[0].text : NULL;
  if (mission.over){
    if (mission.over > 0) mission.over = fx_min(mission.over + 1, OVER_BEATS);
    else mission.over = fx_max(mission.over - 1, -OVER_BEATS);
    /* Not the space bar: whoever is still shooting does not mean that. */
    if ((in->pressed & (IN_OK | IN_FIRE)) == IN_OK && fx_abs(mission.over) > OVER_LEAST) mission.over = mission.over > 0 ? OVER_BEATS : -OVER_BEATS;
    if (mission.over == 40) me.leads = LEADS_MISSION;
    return;
  }
  if (intro && !--intro) me.leads = 0;
  if (me.falling) return;
  if (mission.since < 0) mission.since = 0;
  count();
  if (scripts[mission.number].beat) scripts[mission.number].beat();
  if (failed && !mission.over){
    clock = 0;
    mission_fell();
    me.hull = g_target[TARGET_ME].hull = 100;
    me.stung = 0;
    mission_shout(failed);
    audio_effect(SFX_JINGLE_LOST, 200);
    failed = NULL;
    return;
  }
  supply_beat();
  if (clock) --clock;
  if (mission.since >= 0) ++mission.since;
  ++mission.beats;
  if (!intro) field();
  teach(in);
}

/* Over or given up: whatever a mission has changed of the display and the eye goes back. Its own shut comes first,
 * while its number still stands. */
void mission_shut(void){
  g_biome = BIOME_EMERALD;
  if (scripts[mission.number].shut) scripts[mission.number].shut();
  mission.number = 0;
  me.leads = 0;
  me.swing = me.watch = me.watch_beats = 0;
  intro = 0;
  speeches = 0;
  goals_clear();
  hud.radio = NULL;
  hud.bar = hud.guard = NULL;
  hud.clock = 0;
  clock = 0;
}

int mission_ended(void){ return mission.over >= OVER_BEATS || mission.over <= -OVER_BEATS; }

char* mission_why(void){ return why; }

/* What the mission's own file draws, the supply drone, and large words. */
void mission_draw(struct Frame* f){
  if (scripts[mission.number].draw) scripts[mission.number].draw(f);
  supply_draw(f);
  if (shout_beats && shout){
    int how = !mission.over ? 0 : mission.over < 0 ? -1 : 1;
    hud_shout(f, shout, how >= 0 ? NULL : mission.lives || mission.number > MISSIONS ? why : hud_cause(), shout_beats, how);
  }
  if (gain_beats) hud_gain(f, gain, mission.chain, gain_why, gain_beats);
}
