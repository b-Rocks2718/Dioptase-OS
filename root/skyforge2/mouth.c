/* THE MAW: a Thorn worm at the bottom of the great pit of ash. It rears up out of it on a neck of rings to see who comes and
 * to spit, and what runs into the pit it drinks.
 *
 * What one can see decides everything. Its jaws open wide before it throws and before it snaps: then a hit between them
 * hurts it (stage 0). Hurt, it digs itself in, and only a mound that wanders shows where it is; but it can no longer
 * drink all that runs in, and where the water stands over it, it has to come up for air: then it is soft (stage 1). At
 * last the pit is a lake, and it climbs out along the wall, throwing ash, and whatever hits it from above
 * washes it back (stage 2). So the water in the pit rises with every stage, and when all is over the lake runs over its old rim
 * and is a river again. Whoever has not brought the river here yet gets no farther than the first stage: the
 * mound stays dry, and the dry bed in the north says why.
 *
 * It does not die. It lies on the bank, its back splits, and something with four wings of glass flies up. */
#include "giant.h"
#include "mission.h"
#include "land_load.h"
#include "figures.h"
#include "spark.h"
#include "ribbon.h"
#include "scene.h"

#define PIT_REACH 210                /* metres from the middle to the rim */
#define BIG 480                      /* its size, 1/256 of the figure's: a head of ninety metres */
#define SIZED(n) ((n) * BIG / 256)
#define THROAT M(16)                 /* over the foot of its head: where a bomb goes in */

#define ACT_WAIT 1                   /* jaws half open, turning after us */
#define ACT_THROW 2                  /* wound up for `warn` beats, then lets fly */
#define ACT_SNAP 3
#define ACT_PULL 4                   /* the whole pit runs down to it, and the air with it */
#define ACT_HURT 5
#define ACT_MOUND 6                  /* under the ash, wandering */
#define ACT_CHOKE 7                  /* the water has driven it up */
#define ACT_CLIMB 8
#define ACT_WASHED 9                 /* sliding back */
#define ACT_REST 10                  /* over: it lies on the bank */
#define ACT_SPLIT 11
#define ACT_GONE 12

#define THROW_REACH 1000             /* metres: it spits at whoever comes nearer */
#define THROW_HIDDEN 520             /* the same while it is under the ash */
#define THROW_HIGH 620               /* and is not this much above it */
#define THROW_WARN 54                /* beats that its jaws are open before, for somebody near; for somebody far more */
#define THROW_AFTER 34               /* and that they stay open */
#define SNAP_WARN 46
#define PULL_WARN 60
#define PULL_BEATS 250
#define CHOKE_BEATS 390
#define BLIND_REST 20               /* under the ash it cannot see: it throws less often */
#define SOAKED_MOST 200
#define SNAP_REACH 80                /* metres */

static int pit_x;
static int pit_y;
static int thirst;                   /* height units of water that it takes out of the pit a step */
static int turn;                     /* which blow comes next */
static int again;                    /* beats until then */
static int jaw;                      /* 0 shut .. 256 wide open */
static int way;                      /* along the wall or as a mound: an angle round the pit's middle */
static int far;                      /* and how far from it, metres */
static int wing[4];                  /* the winged one: x, y, z, yaw */
static int wing_since;               /* beats that it has flown, 0: not yet */
static int soaked;                   /* beats that the lake has stood over it, whatever it threw meanwhile */
static int warn;                     /* beats that this throw is announced */
static int rise;                     /* how high its head stands over the ground, 16.16 m */

#define RINGS 6                      /* of its neck */
#define RING_ENDS 7                  /* and the joints between them */
#ifndef FIG_MOUTH_RING
#define FIG_MOUTH_RING FIG_WAGON_B
#endif

/* How high it wants its head: over the rim of the pit to look round, higher to spit, low to snap and when it is hurt. */
static int goal_rise(void){
  switch (g_giant.act){
    case ACT_WAIT: return M(52);
    case ACT_THROW: return M(g_giant.stage == 2 ? 50 : 78);
    case ACT_SNAP: return M(24);
    case ACT_PULL: return M(14);
    case ACT_HURT: return M(30);
    case ACT_CHOKE: return M(38);
    case ACT_CLIMB: return M(40);
    case ACT_WASHED: return M(18);
    default: return 0;
  }
}

/* ---- What it throws ---- */

#define THROWN 20
/* A clod of ash in the air: place and speed in 16.16 m, beats left; 0 is a free slot. */
struct Thrown {
  int at[3];
  int v[3];
  int left;
  int wet;
};
static struct Thrown thrown[THROWN];
#define FALL PER_BEAT(20)

/* Throw one at where we shall be, `aside` angles beside that. */
static void fling(int aside, int wet){
  struct Bird* b = &me.bird;
  for (int i = 0; i < THROWN; ++i){
    struct Thrown* t = &thrown[i];
    if (t->left) continue;
    int z = g_giant.z + rise + M(10), d = us_far(g_giant.x, g_giant.y);
    int beats = fx_clamp(38 + d / 4, 48, 230);         /* long enough to see them come and to be elsewhere */
    int tx = b->x + BYDIR(b->speed * beats, b->nose_x), ty = b->y + BYDIR(b->speed * beats, b->nose_y), tz = b->z + BYDIR(b->speed * beats, b->nose_z);
    int yaw = fx_atan2(ty - g_giant.y, tx - g_giant.x) + aside, reach = fx_hypot(tx - g_giant.x, ty - g_giant.y) / beats;
    t->at[0] = g_giant.x;
    t->at[1] = g_giant.y;
    t->at[2] = z;
    t->v[0] = BYDIR(reach, fx_cos(yaw));
    t->v[1] = BYDIR(reach, fx_sin(yaw));
    t->v[2] = (tz - z) / beats + FALL * beats / 2;
    t->left = 340;
    t->wet = wet;
    return;
  }
}

/* How many beats the nearest of them needs to where we are, 0 if none comes nearer: for the test player, who has no eyes. */
int mouth_threat(void){
  int least = 0;
  for (int i = 0; i < THROWN; ++i){
    struct Thrown* t = &thrown[i];
    if (!t->left) continue;
    int d = us_near(t->at[0], t->at[1], t->at[2]), then = us_near(t->at[0] + t->v[0] * 4, t->at[1] + t->v[1] * 4, t->at[2] + t->v[2] * 4);
    if (then >= d) continue;
    int beats = d * 4 / fx_max(d - then, 1);
    if (!least || beats < least) least = beats;
  }
  return least;
}

/* They fall, smoke, and hurt whoever is near one. */
static void thrown_beat(void){
  for (int i = 0; i < THROWN; ++i){
    struct Thrown* t = &thrown[i];
    if (!t->left) continue;
    --t->left;
    t->v[2] -= FALL;
    for (int k = 0; k < 3; ++k) t->at[k] += t->v[k];
    if (t->left & 1) spark_new(t->at[0], t->at[1], t->at[2], spark_about(3000), spark_about(3000), 0, 26, 320, t->wet ? 0x568 : 0x79B, SPARK_PUFF);
    if (us_near(t->at[0], t->at[1], t->at[2]) < 9){
      if (me_hurt(t->at[0], t->at[1], t->at[2])) spark_burst(t->at[0], t->at[1], t->at[2], PER_BEAT(1200), 14, 40, 90, 0x8AC, SPARK_GRAIN);
      t->left = 0;
    } else if (t->at[2] < land_surface(t->at[0], t->at[1])){
      spark_burst(t->at[0], t->at[1], t->at[2] + M(1), PER_BEAT(900), 7, 40, 700, t->wet ? 0x79B : 0x9CE, SPARK_PUFF);
      t->left = 0;
    }
  }
}

/* ---- The pit ---- */

/* How deep the water stands over a place, 16.16 m. */
static int deep_at(int x, int y){ return g_water[land_at(x >> CELL_SHIFT, y >> CELL_SHIFT)] * 2048; }

/* It drinks: so much goes out of the cells round the lowest place, twenty times a second. */
static void drink(void){
  if (!thirst || g_ticks % 3) return;
  int cx = pit_x >> CELL_SHIFT, cy = pit_y >> CELL_SHIFT, left = thirst;
  for (int r = 0; r <= 5 && left > 0; ++r) for (int y = cy - r; y <= cy + r && left > 0; ++y) for (int x = cx - r; x <= cx + r && left > 0; ++x){
    if (fx_max(fx_abs(x - cx), fx_abs(y - cy)) != r) continue;
    int at = LAND_AT(x, y);
    int k = fx_min(g_water[at], left);
    if (!k) continue;
    g_water[at] = (unsigned short)(g_water[at] - k);
    left -= k;
    water_wake(x, y, x, y);
  }
}

/* The ash runs down in steps: puffs that begin at the rim and go to the middle. */
static void run_down(int many){
  while (many-- > 0){
    int yaw = spark_random(65536), r = M(40 + spark_random(PIT_REACH - 50));
    int x = pit_x + BYDIR(r, fx_cos(yaw)), y = pit_y + BYDIR(r, fx_sin(yaw));
    spark_new(x, y, land_surface(x, y) + M(1), -BYDIR(PER_BEAT(1900), fx_cos(yaw)), -BYDIR(PER_BEAT(1900), fx_sin(yaw)), -PER_BEAT(600), 40, 420, 0x9CE, SPARK_PUFF);
  }
}

/* ---- Its life ---- */

static void hurts(void);

/* The blow is over: back to what it does between blows at this stage, for so many beats. */
static void next(int beats){
  again = beats;
  giant_act(g_giant.stage == 1 ? ACT_MOUND : g_giant.stage == 2 ? ACT_CLIMB : ACT_WAIT);
}

void mouth_wake(void){
  struct LandThing* t = &g_things[g_giant.thing];
  pit_x = t->x;
  pit_y = t->y;
  for (int i = 0; i < THROWN; ++i) thrown[i].left = 0;
  thirst = 4000;
  soaked = 0;
  turn = 0;
  rise = 0;
  jaw = 100;
  way = 0;
  far = 0;
  giant_stage(0, 2);
  int i = thing_find(THING_FLAG, 20);
  if (i != NONE){
    g_giant.door[0] = g_things[i].x;
    g_giant.door[1] = g_things[i].y;
    g_giant.door[2] = M(40);
    g_giant.door[3] = fx_atan2(pit_y - g_things[i].y, pit_x - g_things[i].x);
  }
  next(120);
}

/* Its later stages, for whoever begins there again: it has dug itself in; it climbs. */
void mouth_stage(int stage){
  giant_stage(stage, 2);
  far = stage ? 20 : 0;
  thirst = stage == 0 ? 4000 : stage == 1 ? 60 : 0;
  next(150);
}

/* Turn after us, so many angles a beat. */
static void face(int most){
  int want = fx_turn(g_giant.yaw, fx_atan2(me.bird.y - g_giant.y, me.bird.x - g_giant.x));
  g_giant.yaw = (g_giant.yaw + fx_clamp(want, -most, most)) & ANGLE_MASK;
}

/* A place on the wall or the floor of the pit, by angle and distance from its middle. */
static void stand(void){
  g_giant.x = pit_x + BYDIR(M(far), fx_cos(way));
  g_giant.y = pit_y + BYDIR(M(far), fx_sin(way));
  g_giant.z = land_ground(g_giant.x, g_giant.y);
}

/* Its three blows, by turns; near and low, always the jaws. */
static void begin_blow(void){
  int d = us_near(g_giant.x, g_giant.y, g_giant.z);
  if (d > (g_giant.stage == 1 ? THROW_HIDDEN : THROW_REACH) || me.bird.z - g_giant.z > M(THROW_HIGH)){
    again = 30;
    return;
  }
  warn = THROW_WARN + fx_min(d / 9, 56);
  if (d < SNAP_REACH + 20) giant_act(ACT_SNAP);
  else giant_act(d < PIT_REACH + 60 && ++turn % 3 == 0 && g_giant.stage == 0 ? ACT_PULL : ACT_THROW);
  audio_effect(SFX_WARN_MOUTH, 235);
}

/* Turns after us until the next blow is due. */
static void waits(void){
  face(260);
  jaw = fx_toward(jaw, 90 + (fx_sin(g_ticks * 500) >> 9), 6);
  if (--again <= 0) begin_blow();
}

/* Jaws open for `warn` beats, then the clods, and a while with its jaws still open. That is when it can be hurt. */
static void throws(void){
  int n = g_giant.beat;
  if (g_giant.stage == 2 || n < warn + THROW_AFTER) g_giant.open = 3;
  if (n < warn){
    /* It winds up: the jaws go wide, the head goes down, ash runs in between them. */
    face(180);
    jaw = fx_toward(jaw, 256, 9);
    if (n % 3 == 0) run_down(1);
    return;
  }
  int many = g_giant.stage == 1 && g_skill < 110 ? 2 : g_giant.stage ? 3 : 5;
  if (n == warn){
    for (int i = 0; i < many; ++i) fling((2 * i - many + 1) * DEGREES(3), g_giant.stage > 0);
    audio_effect(SFX_LAND_SLIDE, 200);
    spark_burst(g_giant.x, g_giant.y, g_giant.z + rise + M(8), PER_BEAT(1800), 12, 50, 900, 0x9CE, SPARK_PUFF);
  }
  if (n >= warn + THROW_AFTER) jaw = fx_toward(jaw, 40, 30);
  if (n > warn + THROW_AFTER + 20) next(70 + fx_random(&g_seed, 50) + (g_giant.stage == 1 && g_skill < 160 ? BLIND_REST : 0));
}

/* Whoever is still near when the jaws shut is hurt. */
static void snaps(void){
  int n = g_giant.beat;
  if (n < SNAP_WARN){
    face(300);
    jaw = fx_toward(jaw, 256, 12);
    g_giant.open = 3;
    return;
  }
  if (n == SNAP_WARN){
    audio_effect(SFX_GIANT_JAWS, 255);
    if (us_near(g_giant.x, g_giant.y, g_giant.z + rise + M(8)) < SNAP_REACH) me_hurt(g_giant.x, g_giant.y, g_giant.z + rise);
    me.shake = fx_max(me.shake, 90);
  }
  jaw = fx_toward(jaw, 0, 90);
  if (n > SNAP_WARN + 34) next(70);
}

/* All ash runs down, and the air over it: who is in the funnel is drawn to its middle, the lower the more. */
static void pulls(void){
  int n = g_giant.beat;
  run_down(n < PULL_WARN ? 1 : 2);
  audio_hum(HUM_MOUTH_SAND, fx_min(n * 3, 255));
  if (n < PULL_WARN){
    jaw = fx_toward(jaw, 120, 4);
    return;
  }
  jaw = 200 + (fx_sin(n * 2600) >> 8);
  g_giant.open = 3;
  int d = us_far(pit_x, pit_y);
  if (d < PIT_REACH + 30 && me.bird.above < M(140)){
    int k = (PIT_REACH + 30 - d) * PER_BEAT(1500) / PIT_REACH;
    int yaw = fx_atan2(pit_y - me.bird.y, pit_x - me.bird.x);
    me.bird.x += BYDIR(k, fx_cos(yaw)) / 2;
    me.bird.y += BYDIR(k, fx_sin(yaw)) / 2;
    me.bird.z -= k / 3;
  }
  if (us_near(g_giant.x, g_giant.y, g_giant.z + M(8)) < 26) me_hurt(g_giant.x, g_giant.y, g_giant.z);
  if (n > PULL_WARN + PULL_BEATS){
    audio_hum(HUM_MOUTH_SAND, 0);
    next(100);
  }
}

/* Under the ash it goes round and round, and always to where the pit is dry, if there is such a place. */
static void mound(void){
  thirst = 60;
  way = (way + 110) & ANGLE_MASK;
  far = fx_clamp(far + (g_ticks % 30 == 0 ? 1 : 0), 14, 34);
  stand();
  jaw = fx_toward(jaw, 0, 10);
  if (g_ticks % 4 == 0) spark_new(g_giant.x + spark_about(M(6)), g_giant.y + spark_about(M(6)), land_surface(g_giant.x, g_giant.y) + M(2), 0, 0, 5000, 50, 620, deep_at(g_giant.x, g_giant.y) ? 0xBCC : 0x9CE, SPARK_PUFF);
  /* Water over it for a while: up it comes. */
  if (deep_at(g_giant.x, g_giant.y) > M(3)) ++soaked;
  if (soaked > SOAKED_MOST){
    soaked = 0;
    giant_act(ACT_CHOKE);
    g_giant.open = CHOKE_BEATS;
    audio_effect(SFX_GIANT_BREATH, 255);
    spark_burst(g_giant.x, g_giant.y, land_surface(g_giant.x, g_giant.y), PER_BEAT(2000), 30, 60, 140, 0xFFE, SPARK_SPRAY);
    return;
  }
  if (--again <= 0) begin_blow();
}

/* Up on the water, coughing, and soft; after a while it digs itself in again. */
static void chokes(void){
  g_giant.z = land_surface(g_giant.x, g_giant.y) - M(3);
  jaw = 120 + (fx_sin(g_ticks * 1700) >> 8);
  if (g_ticks % 9 == 0) spark_burst(g_giant.x, g_giant.y, g_giant.z + M(9), PER_BEAT(1100), 4, 40, 120, 0xFFE, SPARK_SPRAY);
  if (g_giant.beat > CHOKE_BEATS) next(150);
}

/* Out along the wall in a rising line; at the rim it throws and has to begin again. */
static void climbs(void){
  thirst = 0;
  way = (way + 40) & ANGLE_MASK;
  if (g_ticks % 7 == 0 && far < PIT_REACH - 36) ++far;
  stand();
  face(200);
  g_giant.open = 3;
  jaw = fx_toward(jaw, 60, 5);
  if (g_ticks % 5 == 0) spark_new(g_giant.x, g_giant.y, g_giant.z + M(2), spark_about(5000), spark_about(5000), 3000, 50, 700, 0x8AC, SPARK_PUFF);
  if (--again <= 0) begin_blow();
}

/* Slides down the wall to the middle and begins to climb again. */
static void washed(void){
  if (far > 30) far -= 2;
  way = (way + 300) & ANGLE_MASK;
  stand();
  g_giant.z = fx_max(g_giant.z, land_surface(g_giant.x, g_giant.y) - M(5));
  if (g_ticks % 3 == 0) spark_new(g_giant.x + spark_about(M(9)), g_giant.y + spark_about(M(9)), g_giant.z + M(3), 0, 0, 4000, 50, 900, 0xBCC, SPARK_PUFF);
  if (far <= 30 && g_giant.beat > 90) next(130);
}

/* ---- The end of it ---- */

static void eye_on_it(void){
  struct Shot s[2];
  shot_round(&s[0], g_giant.x, g_giant.y, g_giant.z + M(12), way + DEGREES(200), DEGREES(40), 86, 26, 300);
  shot_round(&s[1], g_giant.x, g_giant.y, g_giant.z + M(40), way + DEGREES(150), DEGREES(70), 150, 10, 300);
  scene_play(s, 2, NULL);
}

/* Lies still on the bank until its back splits. */
static void rests(void){
  thirst = 0;
  jaw = fx_toward(jaw, 20, 2);
  if (g_giant.beat == 40) eye_on_it();
  if (g_giant.beat > 150) giant_act(ACT_SPLIT);
}

/* The winged one leaves the shell. */
static void splits(void){
  if (g_giant.beat == 10) audio_effect(SFX_GIANT_CALM, 255);
  if (g_giant.beat == 110){
    wing[0] = g_giant.x;
    wing[1] = g_giant.y;
    wing[2] = g_giant.z + M(14);
    wing[3] = g_giant.yaw;
    wing_since = 1;
    audio_effect(SFX_GIANT_WINGS, 255);
    giant_act(ACT_GONE);
  }
}

/* It flies: first straight up, then round, higher and higher, and off towards the sun. */
static void wings(void){
  if (!wing_since) return;
  ++wing_since;
  int v = fx_min(wing_since, 90) * PER_BEAT(26);
  wing[3] = (wing[3] + (wing_since < 700 ? 150 : 0)) & ANGLE_MASK;
  if (wing_since > 60){
    wing[0] += BYDIR(v, fx_cos(wing[3]));
    wing[1] += BYDIR(v, fx_sin(wing[3]));
  }
  wing[2] += wing_since < 900 ? PER_BEAT(520) : PER_BEAT(100);
  if (g_ticks % 4 == 0) spark_new(wing[0] + spark_about(M(30)), wing[1] + spark_about(M(30)), wing[2], 0, 0, -1500, 90, 80, 0xEFF, SPARK_LIGHT);
  if (wing_since > 2400) wing_since = 0;
}

/* What it does now, and whether something has hit its throat. */
void mouth_beat(void){
  thrown_beat();
  rise = fx_toward(rise, goal_rise(), g_giant.act == ACT_SNAP ? M(2) : M(1));
  if (g_giant.act < ACT_REST && giant_spot(0, g_giant.x, g_giant.y, g_giant.z + rise + THROAT, 30, g_giant.open && g_giant.act != ACT_MOUND)) hurts();
  wings();
  drink();
  switch (g_giant.act){
    case ACT_WAIT: waits(); break;
    case ACT_THROW: throws(); break;
    case ACT_SNAP: snaps(); break;
    case ACT_PULL: pulls(); break;
    case ACT_MOUND: mound(); break;
    case ACT_CHOKE: chokes(); break;
    case ACT_CLIMB: climbs(); break;
    case ACT_WASHED: washed(); break;
    case ACT_REST: rests(); break;
    case ACT_SPLIT: splits(); break;
    case ACT_HURT:
      jaw = fx_toward(jaw, 0, 20);
      if (g_giant.beat > 60) next(110);
      break;
    default: break;
  }
}

/* Whatever it was has hit it where it is soft. */
static void hurts(void){
  int last = giant_hit(g_giant.x, g_giant.y, g_giant.z + rise + THROAT);
  if (!g_giant.flash) return;
  if (g_giant.over){
    /* On the bank, where one can see it. */
    far = fx_max(far, 90);
    stand();
    giant_act(ACT_REST);
    return;
  }
  if (last) mouth_stage(g_giant.stage + 1);
  giant_act(g_giant.stage == 2 ? ACT_WASHED : ACT_HURT);
}

/* A bomb between the jaws. Under the ash or with its jaws shut it only makes a noise. */
int mouth_hit(struct Lump* l){
  if (g_giant.act >= ACT_REST) return 0;
  /* Into the jaws, or onto it when it lies open. */
  int reach = g_giant.stage == 0 ? 28 : 34;
  if (!lump_near(l, g_giant.x, g_giant.y, g_giant.z + rise + THROAT, reach)) return 0;
  spark_burst(l->x, l->y, l->z, PER_BEAT(1400), 14, 50, 1000, 0x9CE, SPARK_PUFF);
  if (g_giant.act == ACT_MOUND || !g_giant.open){
    audio_drop(DROP_SHELL, 160, 6000);
    return 1;
  }
  if (mission.number && !mission.bonus){
    mission.bonus = 1;
    mission_shout("DOWN THE THROAT");
  }
  hurts();
  return 1;
}

/* ---- Pictures ---- */

/* Puts a part at a spot of a body (cm ahead, left, up), turned by an angle in the body's own plane. */
static void figure_place(struct FigureDraw* d, struct FigureDraw* body, int ax, int ay, int az, int swing){
  for (int i = 0; i < 3; ++i){
    int* p = i == 0 ? &d->x : i == 1 ? &d->y : &d->z;
    *p = (i == 0 ? body->x : i == 1 ? body->y : body->z) + BYDIR(CM(ax), body->ahead[i]) - BYDIR(CM(ay), body->right[i]) + BYDIR(CM(az), body->up[i]);
    int c = fx_cos(swing), s = fx_sin(swing);
    d->ahead[i] = (short)((body->ahead[i] * c - body->right[i] * s) >> 14);
    d->right[i] = (short)((body->right[i] * c + body->ahead[i] * s) >> 14);
    d->up[i] = body->up[i];
  }
}

/* Its neck: rings from the ground to the back of the head, bent backwards in the middle, swaying. */
static void neck(struct Frame* f, int x, int y, int z, int up, int yaw){
  int back[RING_ENDS], side[RING_ENDS];
  for (int k = 0; k < RING_ENDS; ++k){
    int t = k * 32768 / RINGS;       /* half a turn from the ground to the head */
    back[k] = M(24) + BYDIR(M(26), fx_sin(t));
    side[k] = BYDIR(BYDIR(M(12), fx_sin(g_beats * 260 + k * 5200)), fx_sin(t));
  }
  for (int k = 0; k < RINGS; ++k){
    int low = z - M(6) + (up + M(12)) / RINGS * k, step = (up + M(12)) / RINGS;
    int bx = -BYDIR(back[k], fx_cos(yaw)) - BYDIR(side[k], fx_sin(yaw)), by = -BYDIR(back[k], fx_sin(yaw)) + BYDIR(side[k], fx_cos(yaw));
    struct FigureDraw* d = figure_add(f, FIG_MOUTH_RING, figure_first(FIG_MOUTH_RING, 0), x + bx, y + by, low);
    figure_turn(d, yaw, fx_atan2(step, back[k] - back[k + 1]), 0);
    d->scale = BIG;
  }
}

/* Head, neck and jaws, awake or asleep in its pit; the winged one has its own beats and may still fly when all is over.
 * */
void mouth_draw(struct Frame* f){
  int awake = g_giant.who == GIANT_MOUTH;
  if (wing_since){
    struct FigureDraw* d = figure_add(f, FIG_MOUTH_WINGED, figure_wave(FIG_MOUTH_WINGED, MOUTH_WINGED_FLY, g_beats / 3), wing[0], wing[1], wing[2]);
    figure_turn(d, wing[3], DEGREES(wing_since < 120 ? 50 : 14), DEGREES(-12));
    d->shine = 120;
  }
  if (!awake && st.giants >> GIANT_MOUTH & 1) return;
  int i = thing_find(THING_GIANT, GIANT_MOUTH);
  if (i == NONE) return;
  struct LandThing* t = &g_things[i];
  int x = awake ? g_giant.x : t->x, y = awake ? g_giant.y : t->y, z = awake ? g_giant.z : land_ground(x, y);
  int act = awake ? g_giant.act : 0;
  if (act == ACT_GONE && g_giant.over > 700) return;
  if (!in_sight(f, x, y, z + M(30), M(150), NULL)) return;
  /* How much of it stands out of the ground, and how it leans. */
  int sunk = act == ACT_MOUND ? M(15) : act == ACT_CHOKE || act == ACT_CLIMB || act == ACT_WASHED || act >= ACT_REST ? 0 : M(6);
  int pitch = act == ACT_THROW && g_giant.beat < warn ? -DEGREES(10) : act == ACT_CHOKE ? DEGREES(24) : act == ACT_CLIMB ? DEGREES(12) : DEGREES(16);
  int pose = act == ACT_CHOKE ? figure_wave(FIG_MOUTH, MOUTH_CHOKE, g_beats / 8) : act == ACT_CLIMB || act == ACT_WASHED ? figure_wave(FIG_MOUTH, MOUTH_CLIMB, g_beats / 9)
           : act == ACT_THROW && g_giant.beat >= warn ? figure_first(FIG_MOUTH, MOUTH_FLING) + fx_min((g_giant.beat - warn) / 5, 2)
           : act == ACT_SPLIT ? figure_first(FIG_MOUTH, MOUTH_SPLIT) + fx_min(g_giant.beat / 30, 3) : act == ACT_GONE ? figure_first(FIG_MOUTH, MOUTH_SPLIT) + 3
           : figure_first(FIG_MOUTH, MOUTH_WAIT);
  int up = awake && act != ACT_MOUND && act < ACT_REST ? rise : 0, yaw = awake ? g_giant.yaw : t->yaw;
  if (up > M(12)) neck(f, x, y, z, up, yaw);
  if (up) sunk = 0;
  struct FigureDraw* d = figure_add(f, FIG_MOUTH, pose, x, y, z + up - sunk);
  figure_turn(d, yaw, up ? pitch / 3 : pitch, act >= ACT_REST ? DEGREES(8) : 0);
  d->scale = BIG;
  if (awake && g_giant.flash){
    d->look = LOOK_TINTED;
    d->tint = 0xFFF;
    d->much = (unsigned char)(g_giant.flash * 9);
  }
  int open = awake ? jaw : 100;
  struct FigureDraw* l = figure_add(f, FIG_MOUTH_JAW_L, figure_first(FIG_MOUTH_JAW_L, MOUTH_JAW_L_STAND), 0, 0, 0);
  figure_place(l, d, SIZED(1550), SIZED(620), SIZED(440), open * DEGREES(52) / 256);
  struct FigureDraw* r = figure_add(f, FIG_MOUTH_JAW_R, figure_first(FIG_MOUTH_JAW_R, MOUTH_JAW_R_STAND), 0, 0, 0);
  figure_place(r, d, SIZED(1550), -SIZED(620), SIZED(440), -open * DEGREES(52) / 256);
  l->scale = r->scale = BIG;
  /* Wide open: a light in its throat shows where to. */
  if (awake && g_giant.open && g_giant.stage < 2) glow_add(f, x + BYDIR(M(30), fx_cos(yaw)), y + BYDIR(M(30), fx_sin(yaw)), z + up + THROAT, 1700 + (fx_sin(g_beats * 2500) >> 6), 0x25C, GLOW_ROUND);
  if (awake) for (int k = 0; k < THROWN; ++k){
    struct Thrown* w = &thrown[k];
    if (w->left) glow_add(f, w->at[0], w->at[1], w->at[2], 620, w->wet ? 0x457 : 0x58A, GLOW_PUFF);
  }
}
