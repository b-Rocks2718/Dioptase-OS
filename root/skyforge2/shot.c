/* Ballistics and the player's armament. Keep the solution used by the
 * pilots and the aiming circle identical, including inherited velocity. */
#include "shot.h"
#include "hud.h"
#include "blast.h"
#include "spark.h"
#include "air.h"
#include "lump.h"
#include "figures.h"
#include "glass.h"
#include "waves.h"

struct Arms arms;

/* A shot has to match the target's sideways motion. The remaining
 * component closes the range, less the target's outward motion.
 * Use sixteenths of a metre and velocities in 1/256 m per beat for
 * the dot product. Keep eight fractional bits of flight time. */
int shot_lead(int* from, int* v, int speed, int t, int* at){
  if ((unsigned)t >= TARGETS || !g_target[t].hull || speed <= 0) return 0;
  struct Target* p = &g_target[t];
  int dx = p->x - from[0], dy = p->y - from[1], dz = p->z - from[2];
  int far = fx_hypot3(dx, dy, dz);
  if (far < CM(50)) return 0;
  int vx = p->vx - (v ? v[0] : 0), vy = p->vy - (v ? v[1] : 0), vz = p->vz - (v ? v[2] : 0);
  int a = vx >> 8, b = vy >> 8, c = vz >> 8;
  speed >>= 8;
  int out = ((dx >> 12) * a + (dy >> 12) * b + (dz >> 12) * c) / (far >> 12);
  int along = speed * speed - a * a - b * b - c * c + out * out;
  if (along < 0) return 0;
  int closes = (int)fx_isqrt((unsigned)along) - out;
  if (closes <= 0) return 0;
  int time = far / closes;
  if (time > 256 * 600) return 0;
  at[0] = p->x + FXMUL(vx, time * 256);
  at[1] = p->y + FXMUL(vy, time * 256);
  at[2] = p->z + FXMUL(vz, time * 256);
  return fx_max(1, (time + 128) >> 8);
}

#define GUN_SPEED M(7)               /* 420 m/s above our speed */
#define GUN_RANGE M(600)
#define CYCLE_RANGE M(1500)
#define CYCLE_CONE DEGREES(45)
#define GOAL_RANGE M(3000)
#define GOAL_ADVANTAGE DEGREES(720)  /* first all goals, wherever they are, then everybody else in view */
#define SEARCH_BEATS 300             /* taps that follow each other so soon belong to one search */
#define FOE_BEATS 420                /* so long after a hit or a seeker of his somebody is offered first, even from behind */
#define FOE_RANGE M(700)             /* unless he is farther away than this */
#define HOLD_CONE DEGREES(70)        /* whoever was chosen by hand stays chosen while he is in here, */
#define HOLD_BEATS 300               /* and for so long after he has left it */
#define KEEPS 220                    /* for how much the one we have counts against others: 440 m, or some 19 degrees, */
#define LOCKED_KEEPS 700             /* and a goal the missile already sees: whoever crosses our way does not cost us the shot */
#define VIEW_CONE DEGREES(30)
#define FRONT_CONE DEGREES(48)       /* what the picture shows, about */
#define NOT_BEFORE 20000             /* somebody who is not before us counts so much less, and once more who is no goal */
#define PASSED_BEATS 90              /* whoever has just gone past us stays chosen for so long, */
#define ROUND_BEATS 210              /* and whom we have already hit, long enough to come round once more */
#define WOUNDED_RANGE M(900)         /* nearer than this he stays chosen even then, until somebody else is before us */
#define DUEL_BEATS 300               /* after an ace, a giant, the Runner was in the sight, for so long, */
#define DUEL_COUNTS 1200             /* others who are no goals count this less: some 45 degrees */
#define GOAL_COUNTS 160              /* and a goal; */
#define FAR_COUNTS 900               /* against whom no seeker reaches yet, */
#define WILD_COUNTS 500              /* and who flies for neither side */
#define LOCK_RANGE M(1150)
#define LOCK_BEATS 30
#define GUN_INTERVAL 5
#define HOT_AFTER 240
#define SWARM_SIZE 8
#define MISSILE_SPEED M(5)
#define SEEK_STEP PER_BEAT(1900)     /* greatest steering correction in one beat */
#define SHAKEN_OFF -2                /* whom a seeker follows that has lost us: nobody, and it goes by us */
#define SHOT_STEP M(16)              /* swept box margin, larger than a boosted shot's step */

/* Remember both the side and the identity at launch. A missile in flight
 * cannot change allegiance when the shooter's number is used again. */
struct Round {
  int x;
  int y;
  int z;
  int vx;
  int vy;
  int vz;
  int kind;
  int life;
  int by;
  int side;
  int owner;
  int at;
  int follows;
  int trail;
};
static struct Round pool[SHOTS];
static int cursor;
static int firing;
static int cooling;
static int heat;
static int wing;
static int whizz;
#define TRENCH_STEP 12
#define TRENCH_END 168               /* the last two metres lie ahead of the blast */
#define DIGGING 8                    /* an internal stage of a torpedo */
#define RUN_SHOWN 420                /* metres of its way over the water that are drawn */
#define FLARES_MAX 3
#define FLARE_RELOAD 540
static int chosen;
static int manual;                   /* beats that a choice by hand still lasts, */
static int passed;                   /* and one that has made itself, after he has left our view */
static int duel;                     /* beats that we still fight one of the great ones */
static char hidden[TARGETS];         /* the land stands between him and us */

static int impact[3];
static int predicted;

/* Scale a direction without a long division for each component. */
static void direct(int x, int y, int z, int speed, int* v){
  int k = fx_div(speed, fx_max(CM(10), fx_hypot3(x, y, z)));
  v[0] = FXMUL(x, k);
  v[1] = FXMUL(y, k);
  v[2] = FXMUL(z, k);
}

/* The blast hits the near face of the hull. A burst on a friendly
 * target does not cost its side points or hull. */
static void splash(int x, int y, int z, int reach, int much, int by, int how, int side){
  if (reach <= 0 || much <= 0) return;
  for (int i = 0; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side == side || fx_abs(t->x - x) >= reach + t->reach) continue;
    int far = fx_max(0, fx_hypot3(t->x-x, t->y-y, t->z-z) - t->reach);
    if (far >= reach) continue;
    int damage = fx_max(1, much - fx_muldiv(much, far, reach));
    if (how == HOW_BOMB && side == SIDE_FOE && t->side == SIDE_US) event_new(EVENT_BOMBED, i, by, how);
    target_hurt(i, damage, by, how);
  }
}

/* A blast without a shooter belongs to the land and can hurt either side. */
void shot_blast(int x, int y, int z, int reach, int much, int by, int how){
  splash(x, y, z, reach, much, by, how, (unsigned)by < TARGETS ? g_target[by].side : NONE);
}

/* Empty the pool before any of the targets are used again. */
void shots_open(void){
  for (int i = 0; i < SHOTS; ++i) pool[i].life = 0;
  cursor = whizz = 0;
}

static int sought_at;                /* when the last seeker was sent after us, */
static int needled_at;               /* and when a Needle has last opened fire at us */
/* A clock that has begun anew since then has seen nothing. */
static int beats_since(int at){ return g_ticks < at ? 100000 : g_ticks-at; }

/* An alarm that never stops is none. Between two seekers from the ground there is time to shake one off and to do something
 * of one's own. */
int seeker_may(void){
  int gap = g_skill < 110 ? 420 : g_skill > 170 ? 130 : 270;
  return beats_since(sought_at) >= gap && beats_since(needled_at) >= 80;
}

/* The same for the rockets of the Needles: whoever has rolled off one pair is not to fly into the next with his roll just
 * spent. */
int needle_may(void){
  int gap = g_skill < 110 ? 170 : g_skill > 170 ? 60 : 105;
  if (beats_since(needled_at) < gap || beats_since(sought_at) < 90) return 0;
  needled_at = g_ticks;
  return 1;
}

/* Whoever sends something after us is the first whom T offers. */
static void shot_at_us(struct Round* r){
  if (r->by == NONE || g_target[r->by].generation != r->owner) return;
  arms.foe = r->by;
  arms.foe_at = g_ticks;
}

/* Fuses of flak carry a height in the field otherwise used for a lock. */
int shot_new(int kind, int by, int x, int y, int z, int vx, int vy, int vz, int at){
  if (kind < SHOT_GUN || kind > SHOT_SHELL) return NONE;
  for (int i = 0; i < SHOTS; ++i){
    if (++cursor == SHOTS) cursor = whizz = 0;
    struct Round* r = &pool[cursor];
    if (r->life) continue;
    r->x = x;
    r->y = y;
    r->z = z;
    r->vx = vx;
    r->vy = vy;
    r->vz = vz;
    r->by = (unsigned)by < TARGETS ? by : NONE;
    r->side = r->by != NONE ? g_target[by].side : NONE;
    r->owner = r->by != NONE ? g_target[by].generation : 0;
    r->kind = kind;
    r->at = at;
    r->follows = (unsigned)at < TARGETS ? g_target[at].generation : 0;
    r->life = 480;
    r->trail = 0;
    if (at == TARGET_ME && (kind == SHOT_MISSILE || kind == SHOT_SWARM)){
      sought_at = g_ticks;
      shot_at_us(r);
    }
    if (kind == SHOT_GUN && by != TARGET_ME) audio_shot(SFX_GUN_THEIRS,fx_near_hypot(x-me.bird.x,y-me.bird.y) >> 16,0);
    if (kind == SHOT_GUN) r->life = fx_max(1, GUN_RANGE / fx_max(M(1), fx_hypot3(vx, vy, vz)));
    if (kind == SHOT_MISSILE || kind == SHOT_SWARM || kind == SHOT_ROCKET){
      r->life = 300;
      r->trail = trail_new(TRAIL_MISSILE);
      if (at == TARGET_ME && kind != SHOT_ROCKET) event_new(EVENT_LAUNCH, at, by, HOW_MISSILE);
    }
    return cursor;
  }
  return NONE;
}

/* Small targets overlap at most four 128 m squares including a step of
 * margin. Hash them into a repeating window. Large targets go on a
 * separate short list, so neither their size nor map edges can overflow
 * the index. Only the parent touches it, between movement and hits. */
#define BIN_SHIFT 23
#define LARGE_BIN 256
static short first[257];
static short link[512];
static short item[512];
static int entries;

/* A collision in the hash table only adds a distance test. */
static int bin(int x, int y){ return (x & 15) + (y & 15) * 16; }

/* The four entries reserved per target cover the worst case exactly. */
static void append(int k, int i){
  item[entries] = i;
  link[entries] = first[k];
  first[k] = entries++;
}

/* Rebuild after all owners have published their positions. */
static void index_targets(void){
  entries = 0;
  for (int i = 0; i <= LARGE_BIN; ++i) first[i] = NONE;
  for (int i = 0; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull) continue;
    int r = t->reach + SHOT_STEP;
    if (r > M(64)) append(LARGE_BIN, i);
    else for (int y = (t->y-r) >> BIN_SHIFT; y <= (t->y+r) >> BIN_SHIFT; ++y)
      for (int x = (t->x-r) >> BIN_SHIFT; x <= (t->x+r) >> BIN_SHIFT; ++x) append(bin(x, y), i);
  }
}

/* Test the whole last step, including tiny targets between samples.
 * Sixteenths of a metre keep the squared distance within a word. */
static int struck(struct Round* r){
  int k = bin(r->x >> BIN_SHIFT, r->y >> BIN_SHIFT);
  int best = NONE, nearest = 257;
  for (int pass = 0; pass < 2; ++pass){
    for (int j = first[k]; j != NONE; j = link[j]){
      int i = item[j];
      struct Target* t = &g_target[i];
      if (!t->hull || t->side == r->side || (i == TARGET_ME && r->at == SHAKEN_OFF)) continue;
      int dx = r->x-t->x, dy = r->y-t->y, dz = r->z-t->z, box = t->reach + SHOT_STEP;
      if (fx_abs(dx) > box || fx_abs(dy) > box || fx_abs(dz) > box) continue;
      dx >>= 12;
      dy >>= 12;
      dz >>= 12;
      int a = r->vx >> 12, b = r->vy >> 12, c = r->vz >> 12;
      int back = fx_clamp((dx*a + dy*b + dz*c) * 256 / fx_max(1, a*a+b*b+c*c), 0, 256);
      dx -= back*a >> 8;
      dy -= back*b >> 8;
      dz -= back*c >> 8;
      int radius = t->reach >> 12;
      if (dx*dx + dy*dy + dz*dz <= radius*radius && 256-back < nearest){
        nearest = 256-back;
        best = i;
      }
    }
    k = LARGE_BIN;
  }
  return best;
}

/* A Needle's rocket flies straight. The alarm sounds for it only if it
 * would pass close, so whoever has already turned away hears nothing. */
static void rocket_warns(struct Round* r){
  int dx = me.bird.x-r->x, dy = me.bird.y-r->y, dz = me.bird.z-r->z;
  if (fx_abs(dx) > M(460) || fx_abs(dy) > M(460) || fx_abs(dz) > M(460)) return;
  int speed = fx_max(M(1),fx_hypot3(r->vx,r->vy,r->vz));
  int ahead = FXMUL(dx,fx_div(r->vx,speed)) + FXMUL(dy,fx_div(r->vy,speed)) + FXMUL(dz,fx_div(r->vz,speed));
  int far = fx_hypot3(dx,dy,dz);
  if (ahead <= 0 || far-ahead > fx_max(M(2),far/20)) return;
  /* The alarm tells one to roll half a second early: the wake of a roll
   * throws it off as it does a seeker, or the advice would be wrong. */
  if ((me.bird.rolling || me.bird.looping) && far < M(240)) r->vz += CM(70);
  int beats = fx_max(1,ahead/speed);
  if (!arms.warned || beats < arms.warned) arms.warned = beats;
  shot_at_us(r);
}

/* A seeker has lost us. It flies on and down, and does us no harm any more: whoever has done the right thing in time is not
 * to be hit by what happens to come along behind. */
static void shaken_off(struct Round* r){
  r->at = SHAKEN_OFF;
  r->vz -= PER_BEAT(4400);
  event_new(EVENT_NEAR,TARGET_ME,r->by,HOW_MISSILE);
}

/* Beats until a seeker is with whom it follows if both go on like this. From behind that is far longer than its speed says. */
static int arrives(struct Round* r, struct Target* t, int x, int y, int z, int far){
  int whole = fx_max(far,M(1));
  int closes = FXMUL(r->vx-t->vx,fx_div(x,whole)) + FXMUL(r->vy-t->vy,fx_div(y,whole)) + FXMUL(r->vz-t->vz,fx_div(z,whole));
  return far/fx_max(CM(50),closes)+1;
}

/* Limit the change of velocity so an overdue roll cannot make the
 * missile turn on the spot. A roll in the moment in which the picture
 * asks for it breaks its lock for good. There is no alarm for one that
 * burns out before it can reach us. */
static void seek(struct Round* r){
  int i = r->at;
  if ((unsigned)i >= TARGETS) return;
  struct Target* t = &g_target[i];
  if (!t->hull || t->generation != r->follows || !(t->bits & TARGET_LOCKS)){
    r->at = NONE;
    return;
  }
  int x = t->x - r->x, y = t->y - r->y, z = t->z - r->z;
  int far = fx_hypot3(x, y, z);
  if (far < M(118) && t->kind == KIND_ACE && flyer_flare(i)){
    r->at = NONE;
    r->vz += M(2);
    return;
  }
  int speed = r->side == SIDE_US ? MISSILE_SPEED : PER_BEAT(20500);
  int beats = fx_max(1, far / speed);
  if (i == TARGET_ME){
    int left = arrives(r,t,x,y,z,far);
    if ((far < M(95) || left < ROLL_NOW+10) && (me.bird.rolling || me.bird.looping)){
      shaken_off(r);
      audio_shot(SFX_MISSILE_PASS,far >> 16,0);
      return;
    }
    if (left <= r->life && (!arms.warned || left < arms.warned)) arms.warned = left;
  }
  int v[3];
  beats = fx_min(beats, 40);
  direct(x + t->vx*beats, y + t->vy*beats, z + t->vz*beats, speed, v);
  r->vx = fx_toward(r->vx, v[0], SEEK_STEP);
  r->vy = fx_toward(r->vy, v[1], SEEK_STEP);
  r->vz = fx_toward(r->vz, v[2], SEEK_STEP);
}

/* Test the map at intervals shorter than one cell so that pulling up
 * even a thin wall between us and a tracer can stop it. */
static int hits_land(struct Round* r){
  int n = 1 + (fx_max(fx_abs(r->vx), fx_abs(r->vy)) >> CELL_SHIFT);
  for (int j = n - 1; j >= 0; --j){
    int x = r->x - r->vx * j/n, y = r->y - r->vy * j/n;
    int at = land_at(x >> CELL_SHIFT, y >> CELL_SHIFT);
    int z = r->z - r->vz * j/n;
    if (z > HEIGHT_TO_FIX(g_ground[at] + g_water[at])) continue;
    r->x = x;
    r->y = y;
    r->z = z;
    return 1;
  }
  return 0;
}

/* What one round of theirs takes of our hull. From the fifth front on
 * they load something better, except where it is meant to be easy. */
#define LATE_KEEN 175
static int sting(void){
  int much = g_skill < 110 ? 2 : g_skill > 170 ? 4 : 3;
  return much + (g_skill > 110 && g_keen - (g_skill > 170 ? 62 : 0) > LATE_KEEN);
}

/* Detonate at contact. Gun hits are independent of the explosive
 * damage rules so a hard target may still be broken with a bomb. */
static void impact_at(struct Round* r, int t){
  int kind = r->kind, by = r->by;
  if (by != NONE && g_target[by].generation != r->owner) by = NONE;
  if (kind == SHOT_GUN){
    if (t != NONE){
      target_hurt(t, t == TARGET_ME ? sting() : 1, by, HOW_GUN);
      spark_burst(r->x,r->y,r->z,PER_BEAT(1900),5,12,105,0x8FF,SPARK_LIGHT);
    } else spark_new(r->x,r->y,r->z,0,0,PER_BEAT(460),22,460,0x9CE,SPARK_PUFF);
    return;
  }
  int bomb = kind == SHOT_BOMB;
  int damage = bomb ? 40 : kind == SHOT_SWARM ? 5 : kind == SHOT_FLAK ? 14 : kind == SHOT_SHELL ? 10 : 12;
  int radius = bomb ? M(54) : kind == SHOT_FLAK ? M(45) : M(24);
  splash(r->x,r->y,r->z,radius,damage,by,bomb ? HOW_BOMB : HOW_MISSILE,r->side);
  if (bomb && r->z <= land_surface(r->x,r->y) + M(35)){
    forge_bowl(r->x,r->y,24,13);
  }
  audio_shot(kind == SHOT_FLAK ? SFX_FLAK : SFX_BLAST_SMALL,fx_near_hypot(r->x-me.bird.x,r->y-me.bird.y) >> 16,0);
  if (kind == SHOT_FLAK) spark_burst(r->x,r->y,r->z,PER_BEAT(1700),9,75,1800,0x222,SPARK_PUFF);
  fx_burst((bomb ? BLAST_LARGE : BLAST_SMALL) | (r->side == SIDE_US ? 0 : BLAST_THORN),r->x,r->y,r->z,0,0,0);
}

/* The entry point fixes the bed for the entire run, including under
 * water. The chain advances every four beats and keeps its original
 * slot, so even a full shot pool cannot interrupt it. */
static void trench(struct Round* r){
  if (r->kind != DIGGING){
    r->kind = DIGGING;
    r->at = fx_atan2(r->vy,r->vx);
    r->vx = BYDIR(M(TRENCH_STEP),fx_cos(r->at));
    r->vy = BYDIR(M(TRENCH_STEP),fx_sin(r->at));
    r->z = land_ground(r->x,r->y)-M(11);
    r->life = TRENCH_END / TRENCH_STEP * 4 + 1;
  }
  if ((--r->life & 3) != 0) return;
  int z = land_surface(r->x,r->y) + M(1);
  forge_dig(r->x,r->y,r->z,r->at,14,2);
  fx_burst(BLAST_MEDIUM,r->x,r->y,z,0,0,0);
  shot_blast(r->x,r->y,z,M(20),25,r->by,HOW_BOMB);
  if (!(r->life & 15)) audio_shot(SFX_BLAST_MED,fx_near_hypot(r->x-me.bird.x,r->y-me.bird.y)>>16,0);
  r->x += r->vx;
  r->y += r->vy;
  r->z -= M(TRENCH_STEP)/60;
}

/* In the great seas a torpedo that has come down on the water runs on over it until it meets the swell. 1: it does. */
static int runs_on(struct Round* r){
  int z = land_surface(r->x,r->y);
  if (!g_waves || wave_state() != WAVE_RUNNING || z-land_ground(r->x,r->y) < M(3)) return 0;
  r->z = z+M(1);
  r->vz = SHOT_GRAVITY;              /* which the next beat takes away again */
  if (!(r->life & 3)) spark_new(r->x,r->y,r->z,0,0,PER_BEAT(500),34,520,0xFFE,SPARK_SPRAY);
  return 1;
}

/* A hit ends a round immediately. Expiry merely turns off its trail. */
void shots_beat(void){
  arms.warned = arms.threat;
  arms.threat = 0;
  if (whizz) --whizz;
  index_targets();
  for (int i = 0; i < SHOTS; ++i){
    struct Round* r = &pool[i];
    if (!r->life) continue;
    int kind = r->kind;
    if (kind == DIGGING){
      trench(r);
      continue;
    }
    if (kind == SHOT_MISSILE || kind == SHOT_SWARM) seek(r);
    if (kind == SHOT_ROCKET && r->side != SIDE_US) rocket_warns(r);
    if (kind == SHOT_BOMB || kind == SHOT_TORPEDO || kind == SHOT_SHELL) r->vz -= SHOT_GRAVITY;
    int before = r->z;
    r->x += r->vx;
    r->y += r->vy;
    r->z += r->vz;
    --r->life;
    if (r->trail) r->trail = trail_point(r->trail,r->x,r->y,r->z) ? r->trail : 0;
    if (kind == SHOT_GUN || kind == SHOT_SHELL || kind == SHOT_FLAK)
      fx_tracer(r->x,r->y,r->z,r->vx,r->vy,r->vz,r->side == SIDE_US ? 0 : TRACER_THORN);
    int fuse = kind == SHOT_FLAK && (before <= r->at ? r->z >= r->at : r->z <= r->at);
    if (kind == SHOT_TORPEDO){
      if (g_waves && wave_blast(r->x,r->y,r->z,r->vx,r->vy,1)) r->life=0;
      else if (r->z <= land_surface(r->x,r->y) && !runs_on(r)) trench(r);
      continue;
    }
    if (!whizz && kind == SHOT_GUN && r->side != SIDE_US && fx_abs(r->x-me.bird.x) < M(26)
        && fx_hypot3(r->x-me.bird.x,r->y-me.bird.y,r->z-me.bird.z) < M(26)){
      audio_shot(SFX_BULLET_PASS,0,0);
      whizz = 18;
    }
    int ground = hits_land(r);
    int t = ground || kind == SHOT_FLAK ? NONE : struck(r);
    if (fuse || ground || t != NONE){
      impact_at(r,t);
      r->life = 0;
    }
    if (!r->life && r->trail) trail_end(r->trail);
  }
  audio_warn(arms.warned ? fx_max(12,256-arms.warned) : 0);
}

static int loads[ARMS] = {6,4,2,0,3};
static int reload[ARMS] = {420,420,720,0,660};

/* Resupply both weapons and clear the gun temperature. */
void arms_fill(void){
  arms.flares = FLARES_MAX;
  arms.flares_back = 0;
  heat = arms.heat = arms.hot = 0;
  for (int i = 0; i < 2; ++i){
    arms.left[i] = loads[arms.special[i]];
    arms.back[i] = 0;
  }
}

/* How long the display's line grows until there is one more. */
int arms_reload(int arm){ return (unsigned)arm < ARMS ? reload[arm] : 0; }

/* A fresh loadout begins without a lock or an incoming warning. */
void arms_open(int first_arm, int second){
  arms.special[0] = fx_clamp(first_arm, 0, ARMS-1);
  arms.special[1] = fx_clamp(second, 0, ARMS-1);
  arms.which = arms.tone = arms.warned = arms.threat = arms.aims = arms.kick = arms.refused = arms.pinged = 0;
  arms.target = arms.foe = NONE;
  arms.hidden = 0;
  for (int i = 0; i < TARGETS; ++i) hidden[i] = 0;
  firing = cooling = manual = passed = duel = predicted = 0;
  wing = 1;
  for (int i = 0; i < 4; ++i) arms.locked[i] = NONE;
  arms_fill();
}

/* Projection along our flight path, independent of where the camera looks. */
static int ahead_of(int x, int y, int z){
  struct Bird* b = &me.bird;
  return BYDIR(x,b->nose_x) + BYDIR(y,b->nose_y) + BYDIR(z,b->nose_z);
}

/* Menu skill levels are 80, 128 and 190, as for hostile gun damage. */
static int gun_cone(void){
  return g_skill < 110 ? DEGREES(8) : g_skill > 170 ? DEGREES(4) : DEGREES(6);
}

/* Whom the sight may be on. A goal behind its shield may, so that one can follow it, but nothing locks onto it. */
static int may_be_chosen(struct Target* t){
  if (t->hull <= 0 || t->side == SIDE_US || (t->bits & TARGET_HIDDEN)) return 0;
  return !(t->bits & TARGET_CLOSED) || (t->bits & (TARGET_GOAL | TARGET_PART)) == TARGET_GOAL;
}

/* A mine, a bridge: chosen only by hand and after everybody else, unless the mission wants it. */
static int trifle(struct Target* t){ return (t->kind == KIND_MINE || t->kind == KIND_BRIDGE) && !(t->bits & TARGET_GOAL); }

/* Whoever fights one of these wants nobody else in the sight. */
static int great(struct Target* t){
  return t->kind == KIND_ACE || t->kind == KIND_GIANT || t->kind == KIND_MINER || t->kind == KIND_AIRSHIP;
}

/* On a tap: whoever has just hit us or sent a seeker after us, then the goals of the mission, both even from behind, then
 * whoever else is in view, by how far they are from the nose and how far away. While the taps go on nobody is offered twice
 * before everybody has had a turn, however they fly about meanwhile. */
static int cycle_target(int old){
  static char offered[TARGETS];
  static int tapped;
  struct Bird* b = &me.bird;
  int limit = fx_cos(CYCLE_CONE), nearest = NONE, shortest = 0;
  /* From one of theirs it goes to a goal, and from there to whoever hunts us: to and fro in a great fight. */
  int back = old > 0 && !(g_target[old].bits & TARGET_GOAL);
  int fresh = g_ticks < tapped || g_ticks-tapped > SEARCH_BEATS;
  tapped = g_ticks;
  /* The second time everybody may be offered again. */
  for (int round = 0; round < 2; ++round){
    int best = NONE, lowest = 0;
    if (fresh || round) for (int i = 0; i < TARGETS; ++i) offered[i] = 0;
    if (old > 0) offered[old] = 1;
    for (int i = 1; i < TARGETS; ++i){
      struct Target* t = &g_target[i];
      if (offered[i] || !may_be_chosen(t)) continue;
      int x = t->x-b->x, y = t->y-b->y, z = t->z-b->z;
      int far = fx_hypot3(x,y,z);
      if (!trifle(t) && (nearest == NONE || far < shortest)){
        nearest = i;
        shortest = far;
      }
      int ahead = ahead_of(x,y,z);
      int goal = t->bits & TARGET_GOAL, foe = !back && i == arms.foe && far < FOE_RANGE && g_ticks >= arms.foe_at && g_ticks-arms.foe_at < FOE_BEATS;
      if (far >= (goal ? GOAL_RANGE : CYCLE_RANGE) || (!goal && !foe && ahead < BYDIR(far,limit))) continue;
      int off = fx_hypot3(x-BYDIR(ahead,b->nose_x),y-BYDIR(ahead,b->nose_y),z-BYDIR(ahead,b->nose_z));
      /* A hundred metres count as much as nine degrees. */
      int cost = fx_atan2(off,ahead)+(far >> 12);
      if (!goal) cost += trifle(t) ? 2*GOAL_ADVANTAGE : GOAL_ADVANTAGE;
      if (foe) cost -= 2*GOAL_ADVANTAGE;
      if (best == NONE || cost < lowest){
        best = i;
        lowest = cost;
      }
    }
    if (best != NONE){
      offered[best] = 1;
      return best;
    }
  }
  return old > 0 ? old : nearest;
}

/* Whether a hill stands between us and somebody: the ground at up to twenty places on the way to his upper edge. What he
 * himself stands on does not count. */
static int land_hides(struct Target* t){
  struct Bird* b = &me.bird;
  int dx = t->x-b->x, dy = t->y-b->y, dz = t->z+t->reach-b->z;
  int far = fx_hypot3(dx,dy,dz), clear = far-t->reach-M(14);
  if (clear < M(40)) return 0;
  int steps = fx_clamp(clear/M(45),2,20), part = fx_muldiv(clear,256,far);
  dx = (dx >> 8)*part/steps;
  dy = (dy >> 8)*part/steps;
  dz = (dz >> 8)*part/steps;
  for (int k = 1; k <= steps; ++k) if (land_ground(b->x+dx*k,b->y+dy*k) > b->z+dz*k) return 1;
  return 0;
}

/* The sight goes over to this one, unless it is on something else that can be hurt: a joint that has just opened is offered
 * where another one was, but nobody is taken off what he shoots at. */
static int opened = NONE;            /* whom it has named since the last beat */
void sight_on(int slot){
  int t = arms.target;
  if (t <= 0 || g_target[t].kind != g_target[slot].kind || g_target[t].bits & TARGET_CLOSED) opened = slot;
}

/* Prefer the centre of the sight with a bias towards the current target,
 * so that nobody who crosses our way takes the sight off a run. Whoever
 * has been chosen by hand stays chosen until he falls or we have turned
 * away from him for a while. Swarm acquires independent locks on up to
 * four targets in the front cone. No lock comes through a hill. */
static void sights(int next){
  struct Bird* b = &me.bird;
  int old = arms.target;
  if (old != NONE && g_target[old].generation != chosen) old = NONE;
  int best = NONE, score = 999999;
  if (opened != NONE && !next){
    old = opened;
    manual = HOLD_BEATS;
  } else if (next){
    old = cycle_target(old);
    manual = old == NONE ? 0 : HOLD_BEATS;
  } else if (manual){
    struct Target* t = &g_target[old == NONE ? 0 : old];
    if (old == NONE || !may_be_chosen(t)) manual = 0;
    else {
      int x = t->x-b->x, y = t->y-b->y, z = t->z-b->z;
      if (ahead_of(x,y,z) >= BYDIR(fx_hypot3(x,y,z),fx_cos(HOLD_CONE)) && !(t->bits & TARGET_CLOSED)) manual = HOLD_BEATS;
      else --manual;
    }
  }
  opened = NONE;
  /* Who was before us a moment ago and is not any more has flown past, not away. */
  int past = 0;
  if (old != NONE && !manual && may_be_chosen(&g_target[old])){
    struct Target* t = &g_target[old];
    int x = t->x-b->x, y = t->y-b->y, z = t->z-b->z;
    if (ahead_of(x,y,z) >= BYDIR(fx_hypot3(x,y,z),fx_cos(VIEW_CONE))) passed = t->bits & TARGET_CLOSED ? 0 : t->hull < t->hull_most ? ROUND_BEATS : PASSED_BEATS;
    else if (passed) past = passed--;
  }
  if (duel) --duel;
  if (old != NONE && great(&g_target[old])) duel = DUEL_BEATS;
  int ranks[4];
  int mode = arms.special[arms.which];
  int slots = mode == ARM_SWARM ? 4 : 1;
  int limit = fx_cos(DEGREES(29));
  for (int j = 0; j < 4; ++j){
    arms.locked[j] = NONE;
    ranks[j] = 99999;
  }
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!may_be_chosen(t) || (trifle(t) && !(manual && i == old))){
      t->lock = 0;
      continue;
    }
    int x = t->x-b->x, y = t->y-b->y, z = t->z-b->z;
    int ahead = ahead_of(x,y,z);
    int far = fx_hypot3(x,y,z);
    if (far > (t->bits & TARGET_GOAL ? GOAL_RANGE : M(2200)) && !(manual && i == old)){ t->lock = 0; continue; }
    int cost = (far >> 17) + (far - ahead) / fx_max(1, far / 4096);
    /* Inside the gun cone, a marked weak point can beat
     * the old lock plus a guard up to 70 m nearer. A deliberate choice
     * still takes precedence throughout the manual lock interval. */
    if (t->bits & TARGET_FOCUS){
      if (ahead >= BYDIR(far,fx_cos(gun_cone()))) cost -= 125;
      else if (ahead >= BYDIR(far,fx_cos(DEGREES(12)))) cost -= 60;
    }
    if (far > LOCK_RANGE) cost += FAR_COUNTS;
    if (t->bits & TARGET_CLOSED) cost += GOAL_COUNTS;
    else if (t->bits & TARGET_GOAL) cost -= GOAL_COUNTS;
    else if (t->side == SIDE_WILD) cost += WILD_COUNTS;
    if (duel && !(t->bits & TARGET_GOAL)) cost += DUEL_COUNTS;
    /* With nobody before us the nearest goal, wherever it is: then the arrow at the edge leads there. */
    if (far > LOCK_RANGE || ahead < BYDIR(far,fx_cos(FRONT_CONE))){
      /* In a great fight nobody small turns the sight round while the great one shows nothing that can be hurt. */
      if (duel && i != old && !(t->bits & TARGET_GOAL)){ t->lock = 0; continue; }
      int off = (far-ahead)/fx_max(1,far/256);
      cost = (t->bits & TARGET_GOAL ? NOT_BEFORE : 2*NOT_BEFORE)+(far >> 16)+off*2;
    }
    if (i == old){
      if (manual || past) cost = -1000;
      else if (t->lock >= 256 && t->bits & TARGET_GOAL) cost -= LOCKED_KEEPS;
      else if (t->hull < t->hull_most && far < WOUNDED_RANGE) cost = fx_min(cost,NOT_BEFORE)-KEEPS;
      else cost -= KEEPS;
    }
    if (cost < score){
      score = cost;
      best = i;
    }
    int near = far <= LOCK_RANGE && ahead >= BYDIR(far,limit);
    if (!near) hidden[i] = 0;
    else if (!((g_ticks+i) & 7)) hidden[i] = (char)land_hides(t);
    if (!near || hidden[i] || (t->bits & (TARGET_LOCKS | TARGET_CLOSED)) != TARGET_LOCKS){
      t->lock = 0;
      continue;
    }
    for (int j = 0; j < slots; ++j) if (cost < ranks[j]){
      for (int k = slots-1; k > j; --k){
        ranks[k] = ranks[k-1];
        arms.locked[k] = arms.locked[k-1];
      }
      arms.locked[j] = i;
      ranks[j] = cost;
      break;
    }
  }
  arms.target = best;
  arms.hidden = best == NONE ? 0 : g_target[best].bits & TARGET_CLOSED ? 2 : hidden[best];
  arms.tone = arms.aims = 0;
  if (mode != ARM_SWARM && arms.locked[0] != best) arms.locked[0] = NONE;
  for (int i = 1; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (mode != ARM_MISSILES && mode != ARM_SWARM) t->lock = 0;
    else if (i == arms.locked[0] || i == arms.locked[1] || i == arms.locked[2] || i == arms.locked[3]){
      t->lock = t->lock >= 8*(LOCK_BEATS-1) ? 256 : t->lock+8;
      arms.tone = fx_max(arms.tone,t->lock);
    } else t->lock = 0;
  }
  if (best == NONE) return;
  chosen = g_target[best].generation;
  int from[3], v[3];
  from[0] = b->x;
  from[1] = b->y;
  from[2] = b->z;
  v[0] = BYDIR(b->speed,b->nose_x);
  v[1] = BYDIR(b->speed,b->nose_y);
  v[2] = BYDIR(b->speed,b->nose_z);
  int time = shot_lead(from,v,GUN_SPEED,best,arms.aim);
  arms.aims = !arms.hidden && time > 0 && time * (GUN_SPEED + b->speed) <= GUN_RANGE;
}

/* Cosine projection avoids an inverse trig call on each shot. The
 * inner two thirds of the cone give full convergence, then the offset
 * fades continuously to zero at the rim. The weight is in 256ths. */
static int gun_weight(int x, int y, int z){
  int cone = gun_cone();
  int far = fx_hypot3(x,y,z);
  int ahead = ahead_of(x,y,z);
  int rim = BYDIR(far,fx_cos(cone));
  if (ahead <= rim) return 0;
  int inner = BYDIR(far,fx_cos(cone*2/3));
  if (ahead >= inner) return 256;
  return fx_muldiv(ahead-rim,256,inner-rim);
}

/* Blend the two muzzle directions, preserving speed and the velocity
 * inherited from the jet. Each round flies straight once fired. */
static void guns(void){
  struct Bird* b = &me.bird;
  int a[3], right[3], up[3], v[3];
  bird_axes(b,a,right,up);
  int side = M(6)*wing;
  int x = b->x + BYDIR(side,right[0]), y = b->y + BYDIR(side,right[1]), z = b->z + BYDIR(side,right[2]);
  wing = -wing;
  int help = arms.aims ? gun_weight(arms.aim[0]-b->x,arms.aim[1]-b->y,arms.aim[2]-b->z) : 0;
  if (help) direct(arms.aim[0]-x,arms.aim[1]-y,arms.aim[2]-z,GUN_SPEED,v);
  if (help < 256){
    /* The painted nose bobs relative to the reticle and flight path. */
    a[0] = b->nose_x;
    a[1] = b->nose_y;
    a[2] = b->nose_z;
    for (int i = 0; i < 3; ++i){
      int straight = BYDIR(GUN_SPEED,a[i]);
      v[i] = help ? straight + ((v[i]-straight)*help >> 8) : straight;
    }
    if (help) direct(v[0],v[1],v[2],GUN_SPEED,v);
  }
  shot_new(SHOT_GUN,TARGET_ME,x,y,z,v[0]+BYDIR(b->speed,b->nose_x),v[1]+BYDIR(b->speed,b->nose_y),v[2]+BYDIR(b->speed,b->nose_z),NONE);
  spark_new(x,y,z,0,0,0,3,470,0x7FF,SPARK_LIGHT);
  audio_shot(SFX_GUN_OURS,0,0);
  firing = GUN_INTERVAL;
}

/* Wings of a swarm fan out before they bend back onto their targets. */
static int salvo(int mode){
  struct Bird* b = &me.bird;
  int n = 0, fired = 0, ready[4];
  for (int j = 0; j < 4; ++j){
    int t = arms.locked[j];
    if (t != NONE && g_target[t].lock == 256) ready[n++] = t;
  }
  if (!n) return 0;
  int swarm = mode == ARM_SWARM;
  for (int j = 0; j < (swarm ? SWARM_SIZE : 1); ++j){
    int spread = swarm ? (2*j-7)*CM(20) : 0;
    int vx = BYDIR(MISSILE_SPEED,b->nose_x) + BYDIR(spread,fx_sin(b->yaw));
    int vy = BYDIR(MISSILE_SPEED,b->nose_y) - BYDIR(spread,fx_cos(b->yaw));
    int vz = BYDIR(MISSILE_SPEED,b->nose_z) + (swarm ? (j & 1 ? CM(80) : -CM(80)) : 0);
    if (shot_new(swarm ? SHOT_SWARM : SHOT_MISSILE,TARGET_ME,b->x,b->y,b->z,vx,vy,vz,ready[j%n]) != NONE) ++fired;
  }
  return fired;
}

/* Let a bomb or a torpedo go. The torpedo's cross comes from lump_aim, which takes the same steps as the thing itself; the
 * ring for bombs is drawn by lump.c. */
static void bomb(int release, int mode){
  struct Bird* b = &me.bird;
  struct Round r;
  r.x = b->x;
  r.y = b->y;
  r.z = b->z - M(3);
  r.vx = BYDIR(b->speed,b->nose_x);
  r.vy = BYDIR(b->speed,b->nose_y);
  r.vz = BYDIR(b->speed,b->nose_z) - PER_BEAT(400);
  if (release){
    if (mode == ARM_BOMBS){
      if (lump_new(TARGET_ME,r.x,r.y,r.z,r.vx,r.vy,r.vz,LOAD_BASE) == NONE) return;
    } else if (shot_new(SHOT_TORPEDO,TARGET_ME,r.x,r.y,r.z,r.vx,r.vy,r.vz,NONE) == NONE) return;
    --arms.left[arms.which];
    cooling = 18;
  }
  if (mode == ARM_TORPEDO && arms.left[arms.which] && lump_aim(impact)){
    impact[2] += M(1);
    predicted = 1;
  }
}

/* A fan of hot decoys: every seeker and rocket that is nearly here
 * bursts in it, and those farther away lose us. */
static void flare(void){
  if (!arms.flares){
    audio_shot(SFX_EMPTY,0,0);
    return;
  }
  --arms.flares;
  struct Bird* b = &me.bird;
  for (int i = 0; i < SHOTS; ++i){
    struct Round* r = &pool[i];
    int seeks = r->kind == SHOT_MISSILE || r->kind == SHOT_SWARM;
    if (!r->life || r->side == SIDE_US || (!seeks && r->kind != SHOT_ROCKET)) continue;
    if (fx_hypot3(r->x-b->x,r->y-b->y,r->z-b->z) < M(300)){
      fx_burst(BLAST_SMALL | BLAST_THORN,r->x,r->y,r->z,0,0,0);
      if (r->trail) trail_end(r->trail);
      r->life = 0;
    } else if (seeks && r->at == TARGET_ME) shaken_off(r);
  }
  for (int i = -5; i <= 5; ++i){
    int yaw = b->yaw + i*DEGREES(14);
    int vx = -BYDIR(PER_BEAT(5400),fx_cos(yaw));
    int vy = -BYDIR(PER_BEAT(5400),fx_sin(yaw));
    spark_new(b->x,b->y,b->z,vx,vy,-CM(20),70,820,0x9FF,SPARK_LIGHT);
    spark_new(b->x,b->y,b->z,vx,vy,CM(10),50,460,0x6CF,SPARK_LIGHT);
  }
  audio_shot(SFX_MISSILE_PASS,0,0);
}

/* Each rack reloads independently, including while the other is selected.
 * The lance draws from the same heat budget as the guns. */
void arms_beat(struct Stick* s){
  if (firing) --firing;
  if (cooling) --cooling;
  if (arms.kick) --arms.kick;
  if (arms.refused) --arms.refused;
  /* The word goes as soon as it is no longer true. */
  if (arms.tone >= 256) arms.refused = 0;
  if (arms.pinged) --arms.pinged;
  if (s->flare) flare();
  if (arms.flares < FLARES_MAX && ++arms.flares_back >= FLARE_RELOAD){
    ++arms.flares;
    arms.flares_back = 0;
    audio_shot(SFX_RELOAD,0,0);
  }
  if (s->swap) arms.which ^= 1;
  int slot = arms.which, mode = arms.special[slot];
  for (int i = 0; i < 2; ++i){
    int type = arms.special[i];
    if (arms.left[i] < loads[type] && ++arms.back[i] >= reload[type]){
      ++arms.left[i];
      audio_shot(SFX_RELOAD,0,0);
      arms.back[i] = 0;
    }
  }
  sights(s->next);
  audio_lock(arms.tone);
  predicted = 0;
  if (arms.hot) --arms.hot;
  int beam = glass_lance(!arms.hot && s->special && mode == ARM_LANCE);
  if (!arms.hot && (s->fire || beam)){
    if (!beam && !firing) guns();
    if (++heat >= HOT_AFTER) arms.hot = 90;
  } else heat = fx_max(0,heat - (arms.hot ? 3 : 2));
  arms.heat = heat * 256 / HOT_AFTER;
  if (mode != ARM_LANCE && s->special == 2 && !arms.left[slot]) audio_shot(SFX_EMPTY,0,0);
  int release = s->special && !cooling && arms.left[slot];
  if (mode == ARM_BOMBS || mode == ARM_TORPEDO) bomb(release && s->special == 2,mode);
  else if (release && mode != ARM_LANCE && salvo(mode)){
    --arms.left[slot];
    audio_shot(SFX_MISSILE_LAUNCH,0,0);
    cooling = 28;
    arms.refused = 0;
  } else if (release && mode != ARM_LANCE && s->special == 2){
    audio_shot(SFX_EMPTY,0,0);
    arms.refused = 40;
  }
}

/* The places that the mission wants cut and that a torpedo let go now would cut through, a bit for each mark. In the great seas
 * it runs on over the water, so there it is enough that the place on the crest lies ahead of it. */
static int trench_holds(void){
  int c = fx_cos(me.bird.yaw), s = fx_sin(me.bird.yaw), cuts = 0;
  for (int i = 0; i < HUD_MARKS; ++i){
    struct HudMark* m = &hud.mark[i];
    if (!m->x || m->how) continue;
    int dx = M(m->x)-impact[0], dy = M(m->y)-impact[1];
    if (fx_abs(dx) > M(700) || fx_abs(dy) > M(700)) continue;
    int along = BYDIR(dx,c)+BYDIR(dy,s), aside = fx_abs(BYDIR(dx,s)-BYDIR(dy,c));
    if (g_waves ? along > -M(60) && along < M(650) && aside < M(40) : along > M(22) && along < M(TRENCH_END-24) && aside < M(13)) cuts |= 1 << i;
  }
  return cuts;
}

/* A line of the torpedo's sight: bright on a dark edge, so that one sees it on sand and snow as well as on water. */
void sight_line(struct Frame* f, int* a, int* b, int wide, int narrow, int ink, int over){
  int from[3], to[3], kind = STROKE_COVERS | (over ? STROKE_OVER : 0);
  for (int i = 0; i < 3; ++i){
    from[i] = a[i] + (i == 2 ? CM(60) : 0);
    to[i] = b[i] + (i == 2 ? CM(60) : 0);
  }
  stroke_add(f,a,b,wide*2,narrow*2+90,0x210,kind);
  stroke_add(f,from,to,wide,narrow,ink,kind);
}

/* The line of the torpedo's trench stands in the world, so that a ridge can hide it, but its cross is seen even through our own
 * plane, as the ring of the bombs is; then what flies. Tracers
 * and shells are drawn by fx_tracer. */
void shots_draw(struct Frame* f){
  arms.cuts = 0;
  if (predicted){
    int end[3];
    int runs = g_waves && wave_state() == WAVE_RUNNING ? M(RUN_SHOWN) : M(TRENCH_END);
    end[0] = impact[0] + BYDIR(runs,fx_cos(me.bird.yaw));
    end[1] = impact[1] + BYDIR(runs,fx_sin(me.bird.yaw));
    end[2] = land_surface(end[0],end[1])+M(1);
    /* Green as the ring of the bombs when it would cut what is wanted. */
    int holds = arms.cuts = trench_holds();
    sight_line(f,impact,end,holds ? 460 : 300,holds ? 220 : 120,holds ? 0x5F4 : 0x8EF,0);
    for (int i = 0; i < 2; ++i){
      int a[3], b[3];
      for (int j = 0; j < 3; ++j){
        a[j] = impact[j] - (i == j ? M(9) : 0);
        b[j] = impact[j] + (i == j ? M(9) : 0);
      }
      sight_line(f,a,b,holds ? 340 : 240,holds ? 340 : 240,holds ? 0x7F6 : 0x8FF,1);
    }
  }
  glass_draw(f);
  for (int i = 0; i < SHOTS; ++i){
    struct Round* r = &pool[i];
    if (!r->life || r->kind == DIGGING || r->kind == SHOT_GUN || r->kind == SHOT_SHELL || r->kind == SHOT_FLAK) continue;
    if (!in_sight(f,r->x,r->y,r->z,M(7),NULL)) continue;
    if (r->kind == SHOT_ROCKET && r->side == SIDE_FOE){
      int a[3], b[3];
      a[0] = r->x-r->vx*5;
      a[1] = r->y-r->vy*5;
      a[2] = r->z-r->vz*5;
      b[0] = r->x;
      b[1] = r->y;
      b[2] = r->z;
      stroke_add(f,a,b,384,384,0xF4B,STROKE_LIGHT);
      stroke_add(f,a,b,90,90,0xFEF,STROKE_COVERS);
      glow_add(f,r->x,r->y,r->z,1024,0xF4B,GLOW_ROUND);
      continue;
    }
    int fig = r->kind == SHOT_ROCKET ? FIG_ROCKET : r->kind == SHOT_BOMB || r->kind == SHOT_TORPEDO ? FIG_BOMB : FIG_MISSILE;
    struct FigureDraw* d = figure_add(f,fig,figure_wave(fig,0,g_beats/2),r->x,r->y,r->z);
    figure_turn(d,fx_atan2(r->vy,r->vx),fx_atan2(r->vz,fx_near_hypot(r->vx,r->vy)),0);
    if (fig != FIG_BOMB) d->lamps = MISSILE_LAMP_ENGINE;
    if (r->side == SIDE_FOE) d->paint = TRACER_THORN;
  }
}
