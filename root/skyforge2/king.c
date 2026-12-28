/* THE WARDEN, a colossus ninety metres high with a rotor in its back. The rotor spends a little more than the wind gives it: shot
 * at, or led under a bank where the air sinks, it runs down, he stops and bends over, and it lies open. In the last stage the
 * wind is a gale and too much of it stops him instead. The blades that show the wind are where one has to hit. In the code the
 * rotor is his key, and what it has left his spring.
 *
 * Places are 16.16 metres. The measures in tools/figures/_king.py are joint
 * centres. All the limbs, the target and the sword trail share one pose. */
#include "giant.h"
#include "king.h"
#include "mission.h"
#include "figures.h"
#include "land_load.h"
#include "spark.h"
#include "scene.h"
#include "lump.h"

#define FULL 19000                    /* spring at normal full travel */
#define STOP 720                      /* maximum time bent over */
#define STRIDE 32                     /* one footfall, beats */
#define PATROL M(109)                 /* inside the four outer towers */
#define REACH 24                      /* leaves plus a bomb's radius */
#define SALUTE 390                    /* length of the last two shots */
#define GUST_WARN 50                  /* beats from the first glow to the blow */
#define GUST_ENDS (GUST_WARN+22)
#define GUST_WIDE 44                  /* metres round the rotor, */
#define GUST_HIGH 170                 /* and over it */

/* One planted boot and the two ends of its next step. */
struct Boot {
  int at[3];
  int from[3];
  int to[3];
};
static struct Boot feet[2];
static int foot;
static int lifting;
static int spring;
static int missed;                   /* unspent openings since the last hit */
static int running;                  /* beats under load since the last stop */
static int turn;                     /* phase of the key */
static int windup;                   /* motion and audible speed of the wind wheel */
static int gale_time;                /* day_wind changes as the next water arrives */
static int back;                     /* beats before returning to the tower */
static int delay;
static int blows;
static int bent;                     /* 0 upright .. 256 fully open */
static int last;                     /* clock at the start of the last shots */
static int wheel[3];                 /* centre of shield while detached */
static int launch[3];
static int flight[3];                /* displacement a beat */
static int spent;                    /* the outward stroke can hit only once */
static int hangs;                    /* beats that somebody has been over his head, forgotten at the same pace */
static int gust;                     /* beats of the blow of air that comes of it, 0: none */
static int felled;                   /* 0..256: how far he has gone down at the end */

/* A joint in the plane of the body. Positive pitch raises the nose. */
static void joint(int* to, int* base, int yaw, int pitch, int forward, int left, int high){
  int c = fx_cos(pitch), s = fx_sin(pitch);
  int along = BYDIR(forward, c) - BYDIR(high, s);
  to[0] = base[0] + BYDIR(along, fx_cos(yaw)) - BYDIR(left, fx_sin(yaw));
  to[1] = base[1] + BYDIR(along, fx_sin(yaw)) + BYDIR(left, fx_cos(yaw));
  to[2] = base[2] + BYDIR(forward, s) + BYDIR(high, c);
}

/* Interpolate distances without overflowing over the whole shield flight. */
static int between(int a, int b, int t){ return a + ((b - a) >> 8)*t; }

/* The moving pelvis is also the origin of the body figure. */
static void pelvis(int* p){
  p[0] = g_giant.x;
  p[1] = g_giant.y;
  p[2] = g_giant.z;
}

/* Use the centre of the paddles, eleven metres from the socket. */
void king_key(int* at){
  int p[3];
  pelvis(p);
  joint(at, p, g_giant.yaw, -DEGREES(62)*bent/256, -CM(2050), 0, CM(1550));
}

/* The next footprint is fixed at lift-off. Don't march up a vertical
 * face if somebody has put a wall in the path. */
static void step_to(int* p, int side, int stride){
  int origin[3];
  pelvis(origin);
  joint(p, origin, g_giant.yaw, 0, stride, side ? -CM(750) : CM(750), 0);
  p[2] = land_ground(p[0], p[1]);
}

/* Keep the planted foot still while the other passes it. Lower the hips
 * between high steps so neither straight leg has to stretch. */
static void walk(int speed){
  struct Giant* g = &g_giant;
  if (speed){
    int dx = BYDIR(speed, fx_cos(g->yaw)), dy = BYDIR(speed, fx_sin(g->yaw));
    int x = g->x + dx, y = g->y + dy;
    int ahead = land_ground(x + dx*24, y + dy*24);
    if (fx_hypot(x-KING_COURT_X, y-KING_COURT_Y) <= PATROL && fx_abs(ahead-land_ground(x,y)) < M(12)){
      g->x = x;
      g->y = y;
    } else speed = 0;
  }
  struct Boot* b = &feet[foot];
  if (!lifting){
    step_to(b->to, foot, speed*STRIDE);
    if (speed || fx_hypot(b->to[0]-b->at[0], b->to[1]-b->at[1]) > M(3)){
      for (int i = 0; i < 3; ++i) b->from[i] = b->at[i];
      lifting = STRIDE;
    } else foot ^= 1;
  }
  if (lifting){
    int t = (STRIDE - --lifting)*256/STRIDE;
    for (int i = 0; i < 3; ++i) b->at[i] = between(b->from[i], b->to[i], t);
    b->at[2] += fx_sin(t*128)*32;
    if (!lifting){
      foot ^= 1;
      audio_effect(SFX_GIANT_STEP, 155);
      spark_burst(b->at[0], b->at[1], b->at[2], PER_BEAT(700), 6, 34, 420, 0x8BD, SPARK_PUFF);
    }
  }
  int floor = land_ground(g->x, g->y);
  int low = fx_min(feet[0].at[2], feet[1].at[2]);
  g->z = fx_toward(g->z, fx_max(floor-M(9), low) + M(40) - bent*CM(4), CM(65));
}

/* In the lee the air sinks. A narrow freshly raised bank can also stop
 * the wheel before it shows up in the smoothed wind map. Sample upwind
 * along the shaft, where the wind map averages narrow banks away. */
static void winding(void){
  struct Giant* g = &g_giant;
  int air[3], key[3];
  king_key(key);
  wind_at(key[0], key[1], key[2], air);
  int gust = air[2]*16 / fx_max(M(1), g_wind.speed);
  int x = BYDIR(M(8), fx_cos(g_wind.yaw)), y = BYDIR(M(8), fx_sin(g_wind.yaw));
  int level = land_ground(key[0], key[1]);
  for (int i = 2; i <= 15; ++i){
    int up = land_ground(key[0]-x*i, key[1]-y*i);
    int down = land_ground(key[0]+x*i, key[1]+y*i);
    if (up > level+M(9)) gust = fx_min(gust, -((up-level)>>17));
    else if (gust >= 0 && down > level+M(12)) gust = fx_max(gust, (down-level)>>17);
  }
  int guard = g->stage == 1 && !back;
  int drive = fx_clamp(16 + gust*3, 0, 48);
  if (guard) drive = 16;
  else if (g->stage != 2) drive = fx_min(drive,25);
  if (g->stage == 2) drive = fx_clamp(drive+7,24,51);
  windup = drive*5;
  turn = (turn + drive*18) & ANGLE_MASK;
  /* The balance catches on its last few teeth in free air. Only a lee
   * can stop it, and only a rising wind can drive it beyond the catch. */
  if (g->stage == 2){
    if (drive >= 28 || spring < FULL*4/5) spring = fx_min(FULL, spring+3+(drive-24)/3);
  } else if (drive < 16 || spring > FULL/6){
    spring = fx_clamp(spring + drive - 26, 0, FULL);
  }
}

/* A wind shift belongs to this encounter alone. The ordinary hour is
 * restored when we leave, fall or finish. */
static void gale(void){
  gale_time = g_time;
  day_wind(g_time);
  if (g_giant.stage == 2){
    g_wind.yaw = (g_wind.yaw + ANGLE_QUARTER) & ANGLE_MASK;
    g_wind.speed = M(21);
  }
}

/* The key after a hit or after the opportunity passed. */
static void reset_wheel(void){
  spring = g_giant.stage == 2 ? FULL/4 : FULL;
  running = 0;
  delay = 100;
  back = 0;
  gale();
  giant_act(KING_RISE);
}

/* Reset spring travel as well as the number of hits on a checkpoint. */
void king_stage(int stage){
  missed = 0;
  giant_stage(stage,king_needs(stage));
  reset_wheel();
}

int king_needs(int stage){ return stage == 1 ? 1 : 2; }

int king_sheltered(void){ return g_giant.stage == 1 && !back && !g_giant.open; }

/* Show the pilot how much travel remains before the key stops. */
int king_travel(void){ return spring*256/FULL; }

/* The court is wide enough for a turn back into the shelter of a tower. */
void king_wake(void){
  struct Giant* g = &g_giant;
  giant_stage(0, 2);
  g->door[0] = KING_COURT_X;
  g->door[1] = KING_COURT_Y - M(285);
  g->door[2] = M(132);
  g->door[3] = ANGLE_QUARTER;
  g->z += M(40);
  missed = bent = lifting = foot = turn = blows = hangs = gust = felled = 0;
  for (int i = 0; i < 2; ++i) step_to(feet[i].at, i, 0);
  reset_wheel();
}

/* The second watch returns to the northeast tower until lured away by
 * a long pass. A man at the edge of the court turns back across it. */
static void pursue(void){
  struct Giant* g = &g_giant;
  int far = us_far(g->x, g->y);
  int dx = me.bird.x - g->x, dy = me.bird.y - g->y;
  int stop = 44;
  if (g->stage == 1){
    if (back) --back;
    else {
      int tx = KING_COURT_X+M(68)-g->x, ty = KING_COURT_Y+M(68)-g->y;
      if (fx_hypot(tx, ty) > M(9)){
        dx = tx;
        dy = ty;
        stop = 6;
      } else if (far > 145) back = 1160;
      else stop = 1000;
    }
  }
  int direction = fx_atan2(dy, dx);
  int off = fx_turn(g->yaw, direction);
  g->yaw = (g->yaw + fx_clamp(off, -DEGREES(2), DEGREES(2))) & ANGLE_MASK;
  int speed = g->stage == 2 ? PER_BEAT(2250) : PER_BEAT(1440) + spring*32/60;
  if (fx_abs(off) > DEGREES(40) || fx_hypot(dx,dy) < M(stop)) speed = 0;
  walk(speed);
  if (delay > 0) --delay;
  if (delay || far > 380) return;
  int yaw = fx_atan2(me.bird.y-g->y, me.bird.x-g->x);
  if (fx_abs(fx_turn(g->yaw,yaw)) > DEGREES(36)) return;
  int act = KING_THROW;
  if (far < 114 && me.bird.z < g->z+M(55)) act = blows%2 ? KING_SWEEP : KING_CHOP;
  else if (far < 173 && me.bird.z < g->z+M(15)) act = KING_CHOP;
  ++blows;
  spent = 0;
  giant_act(act);
  audio_effect(SFX_WARN_TIN_KING, 255);
}

/* Whether we are over his head, where neither sword nor shield reaches. */
static int over_him(int* key, int wide){
  return us_far(key[0],key[1]) < wide && me.bird.z > key[2]+M(6) && me.bird.z < key[2]+M(GUST_HIGH);
}
/* Whoever stays there is blown off: a ring closes in round the rotor, then the air shoots up through it. A single dive is
 * short enough in the first watch; in the last one has to break off early. */
static void updraught(void){
  static short bears[3] = {96,74,58};
  int key[3];
  king_key(key);
  if (g_giant.act == KING_STILL || g_giant.act == KING_RISE){
    gust = 0;
    return;
  }
  if (!gust){
    hangs = over_him(key,GUST_WIDE+10) ? hangs+1 : fx_max(0,hangs-1);
    if (g_skill < 110 ? hangs > 2*bears[g_giant.stage] : hangs > bears[g_giant.stage]){
      gust = 1;
      hangs = 0;
      audio_effect(SFX_WARN_TIN_KING,255);
    }
    return;
  }
  turn = (turn + 40*gust) & ANGLE_MASK;
  if (++gust == GUST_WARN){
    audio_effect(SFX_SPRING_SNAP,255);
    for (int i = 0; i < 12; ++i){
      int a = i*(ANGLE_TURN/12);
      spark_burst(key[0]+BYDIR(M(GUST_WIDE-12),fx_cos(a)),key[1]+BYDIR(M(GUST_WIDE-12),fx_sin(a)),key[2],PER_BEAT(9000),3,40,700,0xFDC,SPARK_SPRAY);
    }
  }
  if (gust >= GUST_WARN && gust < GUST_WARN+8 && over_him(key,GUST_WIDE) && me_hurt(key[0],key[1],key[2]-M(20))) me_push(0,0,PER_BEAT(6000));
  if (gust > GUST_ENDS) gust = 0;
}

int king_gusts(void){
  int key[3];
  king_key(key);
  return gust && gust < GUST_WARN && over_him(key,GUST_WIDE+6) ? GUST_WARN-gust : 0;
}

/* Throw to meet the current flight, with no steering once released. */
static void throw_shield(void){
  struct Bird* b = &me.bird;
  int v = b->speed * KING_FLIGHT;
  int p[3];
  pelvis(p);
  joint(launch, p, g_giant.yaw, 0, M(28), CM(1350), M(26));
  flight[0] = (b->x + BYDIR(v,b->nose_x) - launch[0])/KING_FLIGHT;
  flight[1] = (b->y + BYDIR(v,b->nose_y) - launch[1])/KING_FLIGHT;
  flight[2] = (b->z + BYDIR(v,b->nose_z) - launch[2])/KING_FLIGHT;
  for (int i = 0; i < 3; ++i) wheel[i] = launch[i];
}

/* The returning shield is spent. Flying over a ridge can stop it too. */
static void shield_beat(int n){
  for (int i = 0; i < 3; ++i) wheel[i] = launch[i] + flight[i]*fx_min(n, 2*KING_FLIGHT-n);
  if (n > KING_FLIGHT || spent) return;
  if (wheel[2] < land_surface(wheel[0],wheel[1])) spent = 1;
  if (us_near(wheel[0],wheel[1],wheel[2]) < 18 && !spent){
    me_hurt(wheel[0],wheel[1],wheel[2]);
    spent = 1;
  }
  if (!(n & 1)) spark_new(wheel[0],wheel[1],wheel[2],0,0,0,15,630,0x36F,SPARK_LIGHT);
}

/* The cleft runs on from the point where the sword enters the sand. */
static void cleave(int n){
  struct Giant* g = &g_giant;
  int x = g->x + BYDIR(M(44 + n*6), fx_cos(g->yaw));
  int y = g->y + BYDIR(M(44 + n*6), fx_sin(g->yaw));
  int z = land_surface(x,y);
  if (!(n%2)) forge_bowl(x, y, 12, 5);
  spark_burst(x,y,z,PER_BEAT(2900),7,35,730,0x7BF,SPARK_GRAIN);
  if (!spent && us_far(x,y)<20 && fx_abs(me.bird.z-z)<M(38)){
    me_hurt(x,y,z);
    spent = 1;
  }
}

/* At the warning the shoulder cocks. At full extension the blade travels
 * in the same plane and at the same speed for the eye and the collision. */
static void sword(int* hand, int* tip, int* angles, int* shoulder, int act, int beat, int yaw, int bow){
  int ready = fx_clamp(beat*256/32,0,256);
  int stroke = fx_clamp((beat-KING_WARN)*256/KING_STROKE,0,256);
  int ease = fx_clamp((beat-KING_WARN-KING_STROKE-21)*256/32,0,256);
  int up = DEGREES(24);
  int wrist = DEGREES(49);
  int edge = DEGREES(17);
  if (act == KING_CHOP){
    up = between(up, between(DEGREES(143),DEGREES(50),stroke), ready);
    wrist = between(wrist, between(DEGREES(168),DEGREES(45),stroke), ready);
    edge = between(edge, between(DEGREES(104),-DEGREES(54),stroke), ready);
  } else if (act == KING_SWEEP){
    yaw += between(0, between(-DEGREES(98),DEGREES(97),stroke), ready);
    up = between(up, DEGREES(84),ready);
    wrist = between(wrist, DEGREES(90),ready);
    edge = between(edge, 0,ready);
  } else if (act == KING_REST) edge = between(DEGREES(14),-DEGREES(38),fx_clamp((g_beats-last-60)*3,0,256));
  if (felled){
    up = between(up,DEGREES(86),felled);
    wrist = between(wrist,DEGREES(90),felled);
    edge = between(edge,0,felled);
  }
  if (act == KING_CHOP || act == KING_SWEEP){
    yaw += fx_turn(yaw, g_giant.yaw)*ease/256;
    up = between(up, DEGREES(24),ease);
    wrist = between(wrist, DEGREES(49),ease);
    edge = between(edge, DEGREES(17),ease);
  }
  int elbow[3];
  joint(elbow,shoulder,yaw,up,0,0,-M(16));
  joint(hand,elbow,yaw,wrist,0,0,-M(16));
  angles[0] = yaw;
  angles[1] = up;
  angles[2] = wrist;
  angles[3] = between(edge,-DEGREES(34),bow);
  joint(tip,hand,yaw,angles[3],M(56),0,0);
}

/* Sample the whole edge as it travels. A roll that touches the edge
 * consumes the strike, so its trailing end cannot hit a second time. */
static void blade_beat(void){
  if (spent) return;
  struct Giant* g = &g_giant;
  int p[3], shoulder[3], hand[3], blade[3], a[4];
  pelvis(p);
  joint(shoulder,p,g->yaw,0,0,-CM(1350),CM(2450));
  sword(hand,blade,a,shoulder,g->act,g->beat,g->yaw,0);
  for (int i = 0; i <= 8; ++i){
    int x = between(hand[0],blade[0],i*32), y = between(hand[1],blade[1],i*32);
    int z = between(hand[2],blade[2],i*32);
    if (us_near(x,y,z)<13){
      me_hurt(x,y,z);
      spent = 1;
      break;
    }
  }
}

/* Finish each announced movement before letting the catch slip. */
static void attack(void){
  struct Giant* g = &g_giant;
  int n = g->beat-KING_WARN;
  if (n < -12){
    int yaw = fx_atan2(me.bird.y-g->y,me.bird.x-g->x);
    g->yaw += fx_clamp(fx_turn(g->yaw,yaw),-DEGREES(2),DEGREES(2));
    g->yaw &= ANGLE_MASK;
  }
  walk(0);
  if (g->act == KING_THROW){
    if (!n) throw_shield();
    if (n >= 0 && n <= KING_FLIGHT*2) shield_beat(n);
    if (n < KING_FLIGHT*2) return;
  } else {
    if (n>=0 && n<=KING_STROKE) blade_beat();
    if (g->act == KING_CHOP && n>=KING_STROKE && n<=KING_STROKE+22) cleave(n-KING_STROKE);
    if (n < KING_STROKE+53) return;
  }
  delay = (g_skill < 110 ? 340 : g_skill > 160 ? 96 : 116) - 24*g->stage;
  /* In the last watch the shield comes back and goes out again at once. */
  if (g->act == KING_THROW && g->stage == 2 && g_skill > 110 && blows%2) delay = 14;
  giant_act(KING_WALK);
}

/* His end: the rotor runs away and flies apart, that goes on through his back, and he goes down on his face. */
#define RUNAWAY 58                    /* beats until the rotor bursts, */
#define TOPPLES 104                   /* until he begins to fall, */
#define FALLS 40                      /* and for so long he falls */
void king_falls(void){
  struct Giant* g = &g_giant;
  static short next[5] = {0,13,24,31,38};
  int t = g_beats-last, key[3], at[3];
  if (!g->over || t < 0) return;
  pelvis(at);
  king_key(key);
  if (t < RUNAWAY){
    turn = (turn + 700 + t*110) & ANGLE_MASK;
    if (!(t & 3)) spark_burst(key[0],key[1],key[2],PER_BEAT(2400+t*40),5,30,420,t > 30 ? 0xDFF : 0x5BF,SPARK_LIGHT);
    return;
  }
  for (int i = 0; i < 5; ++i) if (t == RUNAWAY+next[i]){
    static short up[5] = {0,26,14,2,30}, aside[5] = {0,12,-9,8,-13};
    if (i) joint(key,at,g->yaw,-DEGREES(45),-M(6),M(aside[i]),M(up[i]));
    fx_burst(BLAST_LARGE | (i & 1 ? 0 : BLAST_THORN),key[0],key[1],key[2],0,0,0);
    spark_burst(key[0],key[1],key[2],PER_BEAT(4200),i ? 16 : 44,70,520,0x9EF,SPARK_LIGHT);
    audio_effect(i ? SFX_BLAST_MED : SFX_BLAST_LARGE,i ? 200 : 255);
  }
  int down = fx_clamp((t-TOPPLES)*256/FALLS,0,256);
  felled = down*down >> 8;
  if (t == TOPPLES+FALLS) for (int i = 0; i < 4; ++i){
    int x = g->x+BYDIR(M(8+i*14),fx_cos(g->yaw)), y = g->y+BYDIR(M(8+i*14),fx_sin(g->yaw)), z = land_surface(x,y);
    spark_burst(x,y,z+M(2),PER_BEAT(3300),14,90,1500,0x867,SPARK_PUFF);
    spark_burst(x,y,z+M(2),PER_BEAT(4400),12,70,520,0x7BF,SPARK_GRAIN);
    if (!i){
      fx_burst(BLAST_LARGE,x,y,z,0,0,0);
      audio_effect(SFX_BLAST_LARGE,255);
      audio_effect(SFX_GIANT_STEP,255);
    }
  }
  if (t > RUNAWAY && t%3 == 0) spark_new(key[0]+spark_about(M(6)),key[1]+spark_about(M(6)),key[2],PER_BEAT(200),0,PER_BEAT(1400),70,1500,0x223,SPARK_PUFF);
}

/* On the second cut bring our plane to a hover just beyond the open hand.
 * Keep a full wingspan above any new ground, and fly on out of the court
 * from here when the shot ends. */
static void hover(int shot){
  if (!shot) return;
  int p[3], at[3];
  pelvis(p);
  joint(at,p,g_giant.yaw,0,M(47),M(14),M(18));
  game_place(at[0],at[1],fx_max(M(22),at[2]-land_surface(at[0],at[1])),g_giant.yaw+DEGREES(55));
  me.hurt = 0;
}

/* The eye pauses on the lowered sword, then comes round to the open hand. */
static void rest(void){
  struct Giant* g = &g_giant;
  struct Shot s[2];
  last = g_beats;
  giant_act(KING_REST);
  day_wind(g_time);
  audio_spring(0,0,0);
  /* Face the open court. Both camera tracks and the departing plane stay
   * on the inside of the walk, clear of the four ruined towers. */
  g->yaw = fx_atan2(KING_COURT_Y-g->y,KING_COURT_X-g->x)-DEGREES(6);
  shot_round(&s[0],g->x,g->y,g->z+M(12),g->yaw-DEGREES(53),DEGREES(34),96,27,165);
  /* In the war he falls on his face: once from the side of his back, once from before him, low. */
  if (mission.number) shot_round(&s[0],g->x,g->y,g->z+M(18),g->yaw-DEGREES(128),DEGREES(40),112,34,165);
  int p[3], at[3];
  pelvis(p);
  joint(at,p,g->yaw,0,M(25),M(8),M(18));
  shot_round(&s[1],at[0],at[1],at[2],g->yaw+DEGREES(58),DEGREES(31),78,9,SALUTE-165);
  if (mission.number){
    shot_round(&s[1],g->x+BYDIR(M(24),fx_cos(g->yaw)),g->y+BYDIR(M(24),fx_sin(g->yaw)),g->z-M(16),g->yaw+DEGREES(62),-DEGREES(34),104,6,165);
    s[0].beats = TOPPLES+4;
    s[1].beats = 176;
    scene_play(s,2,NULL);
  } else scene_play(s,2,hover);
}

/* The stopped wheel accepts the same blow from a burst or a bomb. */
static void give_way(int* key){
  struct Giant* g = &g_giant;
  missed = 0;
  int done = giant_hit(key[0],key[1],key[2]);
  if (g->over) rest();
  else {
    if (done) giant_stage(g->stage+1,king_needs(g->stage+1));
    g->open = 0;
    reset_wheel();
  }
}

/* Shooting the moving vanes helps the escapement along, even in calm
 * air. A bank across the wind can do the whole job on its own. Keep
 * that damage separate from the wheel exposed when the spring stops. */
static void gunfire(void){
  struct Giant* g = &g_giant;
  int key[3];
  king_key(key);
  if (g->act==KING_STILL){
    int reach=29+fx_min(10,missed*3);
    if (giant_spot(0,key[0],key[1],key[2],reach,bent>=160 && g->open && !g->flash)) give_way(key);
    return;
  }
  int step=g->stage ? FULL/3 : FULL/5;
  if (giant_spot(1,key[0],key[1],key[2],22,g->act!=KING_RISE)){
    spark_burst(key[0],key[1],key[2],PER_BEAT(2300),14,43,93,0x9EF,SPARK_LIGHT);
    if (g->stage==2) spring=fx_min(FULL,spring+step);
    else if (!back && g->stage==1) back=850;
    else spring=fx_max(0,spring-step);
    audio_effect(SFX_STONE_TICK,200);
  }
}

/* Stop when out of travel. The return stroke slowly raises the body,
 * revealing the speed of the new wind before another blow is possible. */
void king_beat(void){
  struct Giant* g = &g_giant;
  if (g->over) return;
  if (us_far(g->x,g->y)>700){
    audio_spring(0,0,0);
    day_wind(g_time);
    return;
  }
  if (g->stage == 2 && gale_time != g_time) gale();
  if (g->act == KING_STILL){
    bent = fx_min(256,bent+6);
    walk(0);
    int k[3];
    king_key(k);
    if (!(g->beat%4)) spark_new(k[0]+spark_about(M(10)),k[1]+spark_about(M(10)),k[2],0,0,CM(15),64,430,0x9EF,SPARK_LIGHT);
    if (!g->open){ ++missed; reset_wheel(); }
  } else if (g->act == KING_RISE){
    bent = fx_max(0,bent-4);
    walk(0);
    turn = (turn+1040) & ANGLE_MASK;
    if (g->beat>=90) giant_act(KING_WALK);
  } else {
    winding();
    /* The clutch slips as it heats up. Wind and hits can bring the
     * stop forward, but even a pilot who keeps missing gets a shot. */
    if (++running>=(g->stage ? 840 : 1200)) spring=g->stage==2 ? FULL : 0;
    if (g->act == KING_WALK){
      if ((g->stage == 2 && spring >= FULL) || (g->stage != 2 && !spring)){
        giant_act(KING_STILL);
        g->open = STOP + 30*missed;
        audio_effect(SFX_SPRING_SNAP,255);
      } else pursue();
    } else attack();
  }
  updraught();
  gunfire();
  audio_spring(spring*255/FULL, g->act == KING_STILL ? 0 : windup, fx_clamp(340-us_far(g->x,g->y)/2,0,255));
}

/* Only a falling bomb counts. One that passes through the turning wheel reaches the ground. */
int king_hit(struct Lump* l){
  struct Giant* g = &g_giant;
  if (!g->open || g->flash || bent<160 || l->vz>=0) return 0;
  int key[3];
  king_key(key);
  if (!lump_near(l,key[0],key[1],key[2],REACH)) return 0;
  give_way(key);
  return 1;
}

/* The armour gets its colour from the skin. Only a hit or warning
 * temporarily lights the metal from within. */
static void piece(struct Frame* f, int fig, int pose, int* p, int yaw, int pitch, int roll, int light){
  struct FigureDraw* d = figure_add(f,fig,pose,p[0],p[1],p[2]);
  figure_turn(d,yaw,pitch,roll);
  if (light){
    d->look = LOOK_TINTED;
    d->tint = (short)light;
    d->much = 172;
  }
}

/* Roll the plane of the knee about the forward axis until it contains
 * the footprint. Project a 20 m thigh onto the hip-to-sole line, using
 * the cosine rule in eighths of a metre. The positive root bends forward. */
static void leg(struct Frame* f, int* hip, int* boot, int yaw){
  int dx = boot[0]-hip[0], dy = boot[1]-hip[1];
  int along = BYDIR(dx,fx_cos(yaw)) + BYDIR(dy,fx_sin(yaw));
  int left = BYDIR(dy,fx_cos(yaw)) - BYDIR(dx,fx_sin(yaw));
  int below = hip[2]-boot[2];
  int roll = fx_atan2(left,below);
  int down = fx_hypot(left,below);
  int d = fx_clamp(fx_hypot(along,down)>>13,17,336);
  int a = (d*d + 160*160 - 176*176)/(2*d);
  int h = (int)fx_isqrt((unsigned)(160*160-a*a));
  int axis = fx_atan2(along,down);
  int thigh = axis + fx_atan2(h,a);
  int shin = axis - fx_atan2(h,d-a);
  /* figure_turn rolls about the pitched axis. Convert the bent plane's
   * two directions into pitch and roll for that order of rotation. */
  int knee[3];
  for (int i = 0; i < 2; ++i){
    int angle = i ? shin : thigh;
    int x = fx_sin(angle), y = fx_cos(angle)*fx_sin(roll)>>14;
    int z = fx_cos(angle)*fx_cos(roll)>>14;
    int pitch = fx_atan2(x,z), tilt = fx_atan2(y,fx_hypot(x,z));
    piece(f,i ? FIG_KING_LEG_B : FIG_KING_LEG_A,0,i ? knee : hip,yaw,pitch,tilt,0);
    if (!i) joint(knee,hip,yaw,0,x*80,y*80,-z*80);
  }
}

/* A light runs from the guard to the tip. For a throw it circles the rim
 * instead. The streaks belong to the weapon and vanish on release. */
static void warning(struct Frame* f, int* a, int* b, int beat){
  int pulse = 3000 + (fx_sin(beat*2200)>>2);
  stroke_add(f,a,b,420,640,0x39F,STROKE_LIGHT);
  glow_add(f,b[0],b[1],b[2],4200+pulse/2,0x38F,GLOW_ROUND);
  int t = beat*13 & 255;
  glow_add(f,between(a[0],b[0],t),between(a[1],b[1],t),between(a[2],b[2],t),2400,0xFFF,GLOW_ROUND);
}

/* Hands move from the shoulders. The shield rests beside the knee as the
 * left palm opens. After release draw the shield even outside the court. */
static void king_arms(struct Frame* f, int* p, int yaw, int pitch, int act, int beat, int bow, int reach){
  int shoulder[3], elbow[3], hand[3], tip[3], a[4];
  int warns = beat<KING_WARN;
  joint(shoulder,p,yaw,pitch,0,-CM(1350),CM(2450));
  sword(hand,tip,a,shoulder,act,beat,yaw,bow);
  joint(elbow,shoulder,a[0],a[1],0,0,-M(16));
  piece(f,FIG_KING_ARM_A,0,shoulder,a[0],a[1],0,0);
  piece(f,FIG_KING_ARM_B,0,elbow,a[0],a[2],0,0);
  int hot = warns && (act == KING_SWEEP || act == KING_CHOP);
  piece(f,FIG_KING_SWORD,0,hand,a[0],a[3],0,hot ? 0xADF : 0);
  if (hot) warning(f,hand,tip,beat);
  /* The edge always shines a little: he is dark, and so is the ground. */
  else if (g_giant.who == GIANT_KING) stroke_add(f,hand,tip,210,330,0xF4C,STROKE_LIGHT);
  if (act == KING_CHOP && beat >= KING_WARN+KING_STROKE && beat <= KING_WARN+KING_STROKE+22){
    int end[3];
    int length = M(44 + (beat-KING_WARN-KING_STROKE)*6);
    joint(end,p,yaw,0,length,0,0);
    end[2] = land_surface(end[0],end[1])+M(3);
    stroke_add(f,tip,end,730,1150,0x27F,STROKE_LIGHT);
  }
  joint(shoulder,p,yaw,pitch,0,CM(1350),CM(2450));
  int n = beat-KING_WARN;
  int out = act == KING_THROW;
  int raise = out ? fx_clamp(beat*256/36,0,256) : 0;
  if (out && n>=-12) raise = fx_clamp(-n*256/12,0,256);
  int first = between(DEGREES(20),DEGREES(127),raise);
  int second = between(DEGREES(91),DEGREES(165),raise);
  if (out && n>=-12){
    first = between(DEGREES(65),DEGREES(127),raise);
    second = between(DEGREES(121),DEGREES(165),raise);
  }
  /* Let the shield settle on its edge as the key stops. The hand held
   * beyond it is the first hint that it can be hit now. */
  int set = act == KING_REST ? 256 : bow;
  if (act == KING_STILL || act == KING_RISE) reach = bow*3/4;
  first = between(first,DEGREES(73),reach);
  second = between(second,DEGREES(104),reach);
  if (felled){
    first = between(first,DEGREES(84),felled);
    second = between(second,DEGREES(92),felled);
  }
  joint(elbow,shoulder,yaw,first,0,0,-M(16));
  joint(hand,elbow,yaw,second,0,0,-M(16));
  piece(f,FIG_KING_ARM_A,0,shoulder,yaw,first,0,0);
  piece(f,FIG_KING_ARM_B,reach>80 || (out && n>=0) ? KING_ARM_B_OPEN : 0,elbow,yaw,second,0,0);
  if (out && n>=0) return;
  if (set){
    joint(tip,p,yaw,0,M(6),M(25),0);
    tip[2] = land_ground(tip[0],tip[1])+M(14);
    for (int i = 0; i < 3; ++i) hand[i] = between(hand[i],tip[i],set);
  }
  piece(f,FIG_KING_SHIELD,0,hand,yaw,0,0,out ? 0x49F : 0);
  if (out){
    joint(tip,hand,yaw,0,M(4),fx_cos(beat*900)*60,fx_sin(beat*900)*60);
    warning(f,hand,tip,beat);
  }
}

/* A glint on the wing facing the strike remains visible even with the
 * weapon astern. It draws inward to the root at the instant of release. */
static void glint(struct Frame* f, int beat){
  struct Bird* b = &me.bird;
  int a[3], r[3], u[3], tip[3];
  bird_axes(b,a,r,u);
  int side = BYDIR(g_giant.x-b->x,r[0]) + BYDIR(g_giant.y-b->y,r[1]) < 0 ? -1 : 1;
  int span = M(9)-M(6)*beat/KING_WARN;
  for (int i = 0; i < 3; ++i)
    tip[i] = BYDIR(span*side,r[i]) - BYDIR(M(2),a[i]) + BYDIR(M(1),u[i]);
  glow_add(f,b->x+tip[0],b->y+tip[1],b->z+tip[2],840+(fx_sin(beat*2350)>>6),0x16E,GLOW_ROUND);
}

/* What is about to shoot up: a red ring that stands, a white one that closes in on the rotor, then streaks of air. */
static void gust_draw(struct Frame* f){
  int key[3], a[3], b[3];
  king_key(key);
  if (gust < GUST_WARN){
    ring_draw(f,key[0],key[1],key[2],GUST_WIDE,0x36F,STROKE_COVERS | STROKE_OVER);
    ring_draw(f,key[0],key[1],key[2],GUST_WIDE+(GUST_WARN-gust)*2,0xEEF,STROKE_COVERS | STROKE_OVER);
    return;
  }
  int t = gust-GUST_WARN;
  for (int i = 0; i < 10; ++i){
    int angle = i*(ANGLE_TURN/10)+t*500, out = GUST_WIDE-6-(i & 1)*17;
    a[0] = b[0] = key[0]+BYDIR(M(out),fx_cos(angle));
    a[1] = b[1] = key[1]+BYDIR(M(out),fx_sin(angle));
    a[2] = key[2]+M(t*11);
    b[2] = a[2]+M(64);
    stroke_add(f,a,b,120,420,0xFDC,STROKE_LIGHT);
  }
}

/* The same figure stands at the gate later. A sleeping or distant Warden
 * must never borrow the active giant's position or its animation. */
void king_draw(struct Frame* f){
  struct Giant* g = &g_giant;
  int active = g->who == GIANT_KING;
  int wall = (st.giants & (1 << GIANT_KING)) && !active;
  int p[3], q[3], r[3], far;
  int yaw = -ANGLE_QUARTER, act = 0, beat = 0, bow = 0, reach = 0, gone = 0;
  if (active){
    pelvis(p);
    yaw = g->yaw;
    act = g->act;
    beat = g->beat;
    bow = bent;
    if (act>=KING_CHOP && act<=KING_THROW && beat<KING_WARN) glint(f,beat);
    if (act == KING_THROW && beat>=KING_WARN){
      piece(f,FIG_KING_SHIELD,0,wheel,fx_atan2(flight[1],flight[0])+ANGLE_QUARTER,0,beat*1700,spent ? 0 : 0x49F);
      if (!spent) glow_add(f,wheel[0],wheel[1],wheel[2],5400,0x27B,GLOW_ROUND);
    }
    if (g->over){
      int t = g_beats-last;
      if (mission.number){
        /* Up on his feet once more, then all the way down. */
        bow = fx_clamp(256-fx_max(0,t-RUNAWAY)*4,90,256);
        bow = between(bow,370,felled);
        int floor = land_ground(p[0],p[1])+M(9);
        p[0] += BYDIR(M(26)*felled/256,fx_cos(yaw));
        p[1] += BYDIR(M(26)*felled/256,fx_sin(yaw));
        p[2] = between(p[2],floor,felled);
        gone = t >= RUNAWAY;
      } else {
        bow = fx_clamp(256-t*3,40,256);
        p[2] -= fx_clamp(t-65,0,90)*CM(9);
        reach = fx_clamp((t-136)*256/191,0,256);
      }
    }
  } else {
    p[0] = wall ? M(4210) : KING_COURT_X;
    p[1] = wall ? M(3400) : KING_COURT_Y;
    p[2] = land_ground(p[0],p[1])+M(42);
  }
  if (!in_sight(f,p[0],p[1],p[2],M(136),&far) || far>M(2100)) return;
  int pitch = -DEGREES(62)*bow/256;
  piece(f,FIG_KING_BODY,0,p,yaw,pitch,0,active && g->flash && !g->over ? 0xFFF : 0);
  joint(q,p,yaw,pitch,0,0,M(28));
  int gaze = active && !g->over ? fx_clamp(fx_turn(yaw,fx_atan2(me.bird.y-q[1],me.bird.x-q[0])),-DEGREES(28),DEGREES(28)) : 0;
  piece(f,FIG_KING_HEAD,0,q,yaw+gaze,pitch/2,0,0);
  if (active && !g->over) for (int side = -1; side <= 1; side += 2){
    joint(r,q,yaw+gaze,0,CM(520),CM(170)*side,CM(560));
    glow_add(f,r[0],r[1],r[2],620,0xF7E,GLOW_ROUND);
  }
  joint(q,p,yaw,pitch,-CM(950),0,CM(1550));
  if (!gone) piece(f,FIG_KING_KEY,0,q,yaw,pitch,active ? turn : 0,active && (g->open || g->over) ? 0x8FF : 0);
  if (active && gust && gust < GUST_ENDS) gust_draw(f);
  if (active && !g->open && !g->over){
    king_key(r);
    glow_add(f,r[0],r[1],r[2],2500+(fx_sin(g_beats*500)>>5),0xF3B,GLOW_ROUND);
  }
  if (active && g->open && !g->over){
    king_key(r);
    glow_add(f,r[0],r[1],r[2],5700+(fx_sin(g_beats*1200)>>3),0x5BE,GLOW_ROUND);
  }
  for (int i = 0; i < 2; ++i){
    joint(q,p,yaw,0,0,i ? -CM(750) : CM(750),0);
    if (active && !g->over) leg(f,q,feet[i].at,yaw);
    else {
      joint(r,q,yaw,0,active ? between(i ? -M(16) : M(14),i ? -M(37) : -M(33),felled) : 0,0,0);
      r[2] = land_ground(r[0],r[1]);
      leg(f,q,r,yaw);
    }
  }
  king_arms(f,p,yaw,pitch,act,beat,bow,reach);
}
