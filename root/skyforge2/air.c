/* Orders are long lived. Pilots glance at the opponent every few beats,
 * hold a course between glances, and bank towards it continuously. A
 * climbing extension or a defensive roll temporarily overrides orders.
 * The target list always holds the actual position and velocity. */
#include "mission.h"
#include "day.h"
#include "figure_format.h"
#include "blast.h"
#include "spark.h"
#include "figures.h"

#define POINTS_MAX 256
#define GLANCE 8
#define BANK_MAX DEGREES(70)
#define BURST 4
#define TRACER_SPEED PER_BEAT(26000)
#define BREAK_BEATS 42
#define SEEK 0
#define PEEL 1
#define EXTEND 2
#define FALL 3
#define SLIP 4
#define WARN 30
#define WARN_DART 14                 /* it is past in a second: a short glow, and the alarm */
#define OPEN_POSE 3
#define WHIP 5
#define WHIP_BEATS 64
#define TAILED_MOST 200              /* so long an ace lets us sit on his tail */

/* A pilot owns one target until a wreck touches down or leaves sight. */
struct Pilot {
  int slot;
  int order;
  int a;
  int b;
  int point;
  int state;
  int timer;
  int hand;
  int yaw;
  int pitch;
  int bank;
  int speed;
  int lift;
  int heading;
  int climb;
  int throttle;
  int enemy;
  int stale;
  int trigger;
  int rest;
  int burst;
  int evade;
  int flash;
  int error;
  int smoke;
  int vapour;
  int partner;
  int age;
  int pace;
  int rank;
  int broken;
  int opening;
  int members;
  int joined;
  int pattern;
  int decoy;
  int turn;
  int breaks;
  int tailed;                        /* beats that we have been behind an ace */
  int number;                        /* what it goes by outside of this file */
};
/* The number of a flier is its place in the list and, above that, how many had been made before it. A place is given again
 * as soon as its flier has fallen, a number never: whoever still keeps the old one finds nobody, not the next one. */
#define PLACE_BITS 5
#define PLACE(who) ((who) & (1 << PLACE_BITS)-1)
static struct Pilot plane[FLYERS];
#define DUSK 1480                    /* the hour (day.h) from which on it is night to the eye */
static int points[POINTS_MAX][3];
static int count;
static int tick;
static int wrecks;
static int made;                     /* fliers since the program began */
static int patterns;
static int few;                      /* 1: at most two fighters of theirs are left: they come for us */
static int steady;
static int bearing;
static int slope;
static int tail;
static int sunward;
int g_keen;                          /* g_skill, and more of it from front to front */
int g_skill = 128;
#define KEEN_FRONT 13

/* Health, radius in metres, value, and cruising speed for each airframe.
 * The first entry is the player's escort, the rest follow KIND_SPARROW. */
static short specs[40] = {
  44,9,0,102,
  6,10,100,78,
  9,9,180,132,
  80,20,400,65,
  4,9,80,95,
  22,11,450,112,
  84,11,1200,111,
  120,51,1800,34,
  3,16,80,14,
  1,7,20,0
};

/* Index the compact table only for kinds accepted by flyer_new. */
static int row(int kind){ return kind == KIND_WING ? 0 : (kind-KIND_SPARROW+1)*4; }

/* Heights for distant course planning only need the resolution of the map. */
static int terrain(int x, int y){
  int at = land_at(x >> CELL_SHIFT,y >> CELL_SHIFT);
  return HEIGHT_TO_FIX(g_ground[at] + g_water[at]);
}

/* Release only slots that still belong to this flight. */
static void dismiss(struct Pilot* p){
  if (p->smoke) trail_end(p->smoke);
  if (p->vapour) trail_end(p->vapour);
  target_gone(p->slot);
  p->slot = NONE;
}

/* A new sortie has no surviving orders, trails or waypoints. */
void air_open(void){
  for (int i = 0; i < FLYERS; ++i){
    if (plane[i].slot > 0) dismiss(&plane[i]);
    plane[i].slot = NONE;
  }
  tick = count = wrecks = patterns = steady = 0;
  g_keen = fx_min(256,g_skill + (g_skill < 110 ? KEEN_FRONT/3 : KEEN_FRONT)*fx_max(0,g_missions[mission.number].front-1));
  bearing = me.bird.yaw;
  slope = me.bird.climb;
  tail = NONE;
  struct Hour h;
  day_light(g_time,&h);
  sunward = h.sun_yaw;
}

/* Copy triples so the mission may build its route on the stack. */
int air_route(int* route, int n){
  if (!route || n <= 0 || n > POINTS_MAX-count) return NONE;
  int first = count;
  for (int i = 0; i < n; ++i){
    for (int j = 0; j < 3; ++j) points[count][j] = route[i*3+j];
    ++count;
  }
  return first;
}

/* Falling aircraft have already been counted and cannot take orders. */
static int alive(int i){
  int t = plane[i].slot;
  return t > 0 && g_target[t].hull ? t : NONE;
}

/* The pilot who goes by this number, if he still flies. */
static struct Pilot* pilot(int who){
  int i = PLACE(who);
  return who > 0 && i < FLYERS && plane[i].number == who && alive(i) != NONE ? &plane[i] : NULL;
}
int flyer_target(int who){
  struct Pilot* p = pilot(who);
  return p ? p->slot : NONE;
}
int flyer_at(int i){ return (unsigned)i < FLYERS && alive(i) != NONE ? plane[i].number : NONE; }
int flyer_leaves(int who){
  struct Pilot* p = pilot(who);
  return p && p->order == ORDER_LEAVE;
}

/* Count actual pilots, never their separate turrets or wrecks. */
int flyers_left(int side){
  int n = 0;
  for (int i = 0; i < FLYERS; ++i){
    int t = alive(i);
    if (t != NONE && g_target[t].side == side) ++n;
  }
  return n;
}

/* Every member starts on the specified heading with its engine running. */
int flyer_new(int kind, int side, int x, int y, int z, int yaw){
  if (kind != KIND_WING && (kind < KIND_SPARROW || kind > KIND_MINE)) return NONE;
  int r = row(kind);
  for (int i = 0; i < FLYERS; ++i){
    struct Pilot* p = &plane[i];
    if (p->slot > 0) continue;
    int t = target_new(kind,side,i,specs[r],M(specs[r+1]),specs[r+2]);
    if (t == NONE) return NONE;
    struct Target* q = &g_target[t];
    q->x = M(x);
    q->y = M(y);
    q->z = M(z);
    p->slot = t;
    p->number = i | ++made << PLACE_BITS;
    p->rank = p->broken = p->opening = p->joined = 0;
    p->members = 1;
    p->pattern = 0;
    p->turn = 1;
    p->decoy = p->breaks = p->tailed = 0;
    p->order = ORDER_FREE;
    p->state = SEEK;
    p->enemy = p->partner = NONE;
    p->yaw = p->heading = yaw & ANGLE_MASK;
    p->pitch = p->bank = p->climb = p->lift = 0;
    p->hand = i & 1 ? 1 : -1;
    p->age = p->timer = p->stale = p->trigger = p->burst = p->error = 0;
    p->evade = p->flash = p->smoke = p->vapour = 0;
    p->rest = fx_random(&g_seed,36);
    p->speed = p->throttle = p->pace = M(specs[r+3])/60;
    q->vx = BYDIR(p->speed,fx_cos(yaw));
    q->vy = BYDIR(p->speed,fx_sin(yaw));
    return p->number;
  }
  return NONE;
}

/* A ship leaving the field or joining another returns both its slots. */
void flyer_withdraw(int who){
  struct Pilot* p = pilot(who);
  if (p) dismiss(p);
}

/* The joined Shards fly as a single body with one collision volume. */
void flyer_join(int who){
  struct Pilot* p = pilot(who);
  if (!p) return;
  p->joined = 1;
  g_target[p->slot].reach = M(19);
}

/* Each ace has one decoy bank with a long recharge. An entire
 * incoming salvo can be spoofed while the cloud is still hot. */
int flyer_flare(int slot){
  if (slot <= 0 || slot >= TARGETS) return 0;
  struct Target* t = &g_target[slot];
  int i = t->owner;
  if (t->kind != KIND_ACE || (unsigned)i >= FLYERS || alive(i) != slot) return 0;
  struct Pilot* p = &plane[i];
  if (p->order == ORDER_DOCK || p->order == ORDER_ROUTE) return 0;
  if (p->decoy) return p->decoy > 525;
  p->decoy = 540;
  for (int j = -3; j <= 3; ++j){
    int yaw = p->yaw + j*DEGREES(23);
    spark_new(t->x,t->y,t->z,-BYDIR(CM(90),fx_cos(yaw)),-BYDIR(CM(90),fx_sin(yaw)),CM(9)*j,51,670,0xFBD,SPARK_LIGHT);
  }
  return 1;
}

/* Anybody can see that: he lights up. */
int flyer_turns(int slot){
  if (slot <= 0 || slot >= TARGETS || g_target[slot].kind != KIND_ACE) return 0;
  int i = g_target[slot].owner;
  if ((unsigned)i >= FLYERS || alive(i) != slot || plane[i].state != WHIP) return 0;
  return WHIP_BEATS+1-plane[i].timer;
}

/* A route that is finished has no current destination. */
int flyer_point(int who){
  struct Pilot* p = pilot(who);
  return p && p->order == ORDER_ROUTE ? p->point : NONE;
}

/* Retain the current airspeed until the engine has had time to respond. */
void flyer_speed(int who, int mps){
  struct Pilot* p = pilot(who);
  if (p) p->pace = M(fx_clamp(mps,15,155))/60;
}

/* The name selects both the appearance and the temperament of an ace. */
void flyer_name(int who, int name){
  int t = flyer_target(who);
  if (t == NONE || (unsigned)name >= NAMES) return;
  g_target[t].name = name;
  if (name == NAME_PEWTER && g_target[t].kind == KIND_ACE) g_target[t].hull = g_target[t].hull_most = 412;
}

/* Replace an old destination immediately, without teleporting the plane. */
void flyer_order(int who, int order, int a, int b){
  struct Pilot* p = pilot(who);
  if (!p) return;
  if (order == ORDER_ROUTE && (a < 0 || a >= count || !b || b > count-a || b < a-count)) return;
  p->order = order;
  p->a = a;
  p->b = b;
  p->point = 0;
  p->state = SEEK;
  p->timer = p->trigger = p->stale = 0;
  p->enemy = NONE;
}

/* Stagger the members of the V both vertically and along the heading. */
int flyer_squad(int kind, int side, int n, int x, int y, int z, int yaw, int order, int a, int* out){
  int lead = NONE;
  int pattern = patterns++ % 3;
  for (int i = 0; i < n; ++i){
    int rank = (i+1)/2, right = (i & 1 ? 1 : -1)*rank*55, back = rank*47;
    int dx = (right*fx_sin(yaw)-back*fx_cos(yaw)) >> 14;
    int dy = (-right*fx_cos(yaw)-back*fx_sin(yaw)) >> 14;
    int who = flyer_new(kind,side,x+dx,y+dy,z+rank*11,yaw);
    if (who == NONE) return i;
    if (out) out[i] = who;
    struct Pilot* p = &plane[PLACE(who)];
    if (i == 0) lead = PLACE(who);
    else p->partner = lead;
    p->members = n;
    p->pattern = pattern;
    p->rank = i;
    flyer_order(who,order,a,order == ORDER_KEEP ? i : 0);
  }
  return fx_max(0,n);
}

/* Keep the current opponent unless another flies much closer to the nose.
 * A wingman protects the leader first and only pursues nearby threats. */
static int acquire(struct Pilot* p, int guard){
  struct Target* q = &g_target[p->slot];
  int chosen = NONE, best = q->side == SIDE_FOE ? 18000 : 3200;
  int cy = fx_cos(p->yaw), sy = fx_sin(p->yaw);
  for (int i = 0; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side == q->side || (t->bits & (TARGET_CLOSED | TARGET_HIDDEN | TARGET_GROUND))) continue;
    if (t->kind == KIND_BALLOON || t->kind == KIND_MINE || t->kind == KIND_GIANT) continue;
    if (guard != NONE && fx_near_hypot(t->x-g_target[guard].x,t->y-g_target[guard].y) > M(780)) continue;
    int dx = (t->x-q->x) >> 16, dy = (t->y-q->y) >> 16;
    int far = fx_near_hypot(dx,dy) + (fx_abs(t->z-q->z) >> 17);
    int ahead = (dx*cy+dy*sy) >> 14;
    int cost = far + ((far-ahead) >> 2);
    if (i == p->enemy) cost -= 145;
    if (i == TARGET_ME) cost -= 165;
    if (p->partner != NONE && plane[p->partner].enemy == i) cost += 120;
    if (cost < best){
      best = cost;
      chosen = i;
    }
  }
  return chosen;
}

/* Plan the pitch and heading together. Flying towards a point directly
 * above the plane should not make the rudder turn all the way east. */
static void aim_at(struct Pilot* p, int x, int y, int z, int speed){
  struct Target* q = &g_target[p->slot];
  int dx = x-q->x, dy = y-q->y, dz = z-q->z;
  int far = fx_near_hypot(dx,dy);
  if (far > M(3)) p->heading = fx_atan2(dy,dx);
  int pitch = fx_turn(0,fx_atan2(dz,fx_max(far,M(6))));
  p->climb = fx_clamp(pitch,-DEGREES(56),DEGREES(47));
  p->throttle = speed;
}

/* Lead the moving formation slot, then match speed on station. */
static void station(struct Pilot* p, int lead, int slot){
  struct Target* l = &g_target[lead];
  struct Target* q = &g_target[p->slot];
  int yaw = fx_atan2(l->vy,l->vx);
  int rank = slot/2+1, aside = M(50)*rank*(slot & 1 ? 1 : -1);
  int x = l->x - BYDIR(M(44)*rank,fx_cos(yaw)) + BYDIR(aside,fx_sin(yaw));
  int y = l->y - BYDIR(M(44)*rank,fx_sin(yaw)) - BYDIR(aside,fx_cos(yaw));
  int diff = BYDIR(x-q->x,fx_cos(yaw)) + BYDIR(y-q->y,fx_sin(yaw));
  int speed = fx_hypot3(l->vx,l->vy,l->vz);
  aim_at(p,x+l->vx*48,y+l->vy*48,l->z+M(12)*rank+l->vz*48,speed+fx_clamp(diff/80,-CM(45),CM(70)));
}

/* A short extension breaks a futile turning contest. Height buys a
 * quicker return pass for a plane that had to brake too hard. */
static void extend(struct Pilot* p){
  p->state = EXTEND;
  p->timer = 68 + fx_random(&g_seed,52);
  p->heading = p->yaw;
  p->climb = p->speed < CRUISE ? -DEGREES(12) : DEGREES(29);
  p->throttle = CRUISE + CM(30);
  p->stale = 0;
}

/* Keep a small error for a whole burst. Harder pilots correct sooner and
 * the twins deliberately split to opposite sides of the same opponent. */
static void pursue(struct Pilot* p, int pace){
  struct Target* q = &g_target[p->slot];
  struct Target* t = &g_target[p->enemy];
  int dx = t->x-q->x, dy = t->y-q->y;
  int far = fx_near_hypot(fx_near_hypot(dx,dy),t->z-q->z);
  int head = BYDIR(dx,fx_cos(p->yaw)) + BYDIR(dy,fx_sin(p->yaw));
  if ((far < M(68) && head < M(36) && q->name != NAME_RIVET) || p->stale > 390){
    extend(p);
    return;
  }
  int skill = g_keen;
  if (q->name == NAME_MAGPIE) skill = 176;
  else if (q->name == NAME_WREN) skill = fx_min(232,100 + st.stage*28);
  else if (q->kind == KIND_ACE) skill = fx_min(256,skill + (q->name == NAME_RIVET ? 14 : 76));
  if (p->slot == tail && steady >= 120) skill = 240;
  if (!p->burst && !p->rest){
    int spread = 16 - skill/18;
    p->error = fx_random(&g_seed,2*spread+1) - spread;
  }
  int from[3], at[3];
  from[0] = q->x;
  from[1] = q->y;
  from[2] = q->z;
  int lead = far < M(550) ? shot_lead(from,NULL,q->kind == KIND_DART ? M(8) : TRACER_SPEED,p->enemy,at) : 0;
  int when = (lead ? lead : 62) + p->error;
  if (q->name == NAME_RIVET && far < M(215)) when = far / fx_max(CM(85),p->speed + t->vx/5);
  int speed = far < M(160) ? pace - CM(30) : pace + CM(15);
  if (q->kind == KIND_DART || q->name == NAME_RIVET) speed = pace;
  aim_at(p,t->x+t->vx*when,t->y+t->vy*when,t->z+t->vz*when,speed);
  if (far < M(445) && fx_abs(fx_turn(p->yaw,p->heading)) < DEGREES(6) && fx_abs(p->climb-p->pitch) < DEGREES(6)){
    p->trigger = 1;
    p->stale = 0;
  } else p->stale += GLANCE;
}

/* Change course before a ridge. Lower ground beyond its lip does not
 * hide an obstacle immediately ahead. */
static void clear_ridge(struct Pilot* p){
  struct Target* q = &g_target[p->slot];
  int near = terrain(q->x+q->vx*32,q->y+q->vy*32)+M(23)-q->z;
  int far = terrain(q->x+q->vx*70,q->y+q->vy*70)+M(32)-q->z;
  int need = fx_max(near/32,far/70);
  if (need > BYDIR(p->speed,fx_sin(p->climb)) || q->vz < need)
    p->climb = fx_max(p->climb,fx_clamp(need/7+DEGREES(5),-DEGREES(42),DEGREES(53)));
}

/* The last ones of a wave do not let us look for them: from far off they come straight at us, faster than they fly otherwise,
 * and only near us they fight as ever. 1: that is what it does now. */
static int comes(struct Pilot* p, struct Target* q){
  if (!few || q->side != SIDE_FOE || (q->kind != KIND_SPARROW && q->kind != KIND_DART) || (p->order != ORDER_FREE && p->order != ORDER_ATTACK)) return 0;
  struct Bird* b = &me.bird;
  int far = fx_near_hypot(b->x-q->x,b->y-q->y);
  if (far < M(400)) return 0;
  int ahead = fx_min(far/3,M(220));
  p->broken = 1;
  p->enemy = TARGET_ME;
  aim_at(p,b->x+BYDIR(ahead,b->nose_x),b->y+BYDIR(ahead,b->nose_y),b->z+M(20),BOOST-CM(20));
  return 1;
}

/* Formation and guard duties resume automatically when combat ends.
 * Route and bombing orders retain their destination across evasions. */
static void decide(struct Pilot* p){
  struct Target* q = &g_target[p->slot];
  int pace = p->pace;
  p->trigger = 0;
  if (p->timer) return;
  p->state = SEEK;
  int a = p->a;
  if (p->order == ORDER_ROUTE){
    int k = p->point+p->a;
    int* v = points[k];
    if (fx_near_hypot(q->x-v[0],q->y-v[1]) < M(65)){
      if (++p->point >= fx_abs(p->b)){
        p->point = 0;
        if (p->b > 0) p->order = ORDER_LEAVE;
      }
    }
    aim_at(p,v[0],v[1],v[2],pace);
    return;
  }
  if (p->order == ORDER_FLEE || p->order == ORDER_LEAVE){
    if (p->order == ORDER_FLEE) p->heading = fx_atan2(q->y-me.bird.y,q->x-me.bird.x);
    p->climb = q->z > terrain(q->x,q->y)+M(55) ? -DEGREES(14) : 0;
    p->throttle = pace;
    return;
  }
  if (p->order == ORDER_BOMB){
    struct Target* t = (unsigned)a < TARGETS && g_target[a].hull ? &g_target[a] : NULL;
    int x = t ? t->x : M(mission.middle[0]), y = t ? t->y : M(mission.middle[1]);
    int z = t ? t->z : terrain(x,y);
    int height = p->b > 0 ? p->b : 126;
    int far = fx_hypot(q->x-x,q->y-y);
    int time = (int)fx_isqrt((unsigned)(fx_max(0,q->z-z)/SHOT_GRAVITY)*2);
    aim_at(p,x,y,z+M(height),pace);
    if (far <= p->speed*(time+40)) p->opening = 45;
    if (far <= p->speed*time && fx_abs(fx_turn(p->yaw,p->heading)) < DEGREES(18)){
      shot_new(SHOT_BOMB,p->slot,q->x,q->y,q->z,q->vx,q->vy,0,NONE);
      p->order = t ? ORDER_LEAVE : ORDER_FREE;
    }
    return;
  }
  if (comes(p,q)) return;
  /* Aim short of the player along our course. The shrinking distance
   * rolls the leading ring, twists two strings or unfolds a wall. */
  if (q->kind == KIND_SPARROW && !p->broken && q->side == SIDE_FOE && p->order != ORDER_ATTACK){
    struct Bird* b = &me.bird;
    int dx = b->x-q->x, dy = b->y-q->y;
    int far = fx_near_hypot(dx,dy);
    if (p->age < 720 && far > M(535) && !q->flash){
      int angle = p->age*63 + ANGLE_TURN*p->rank/p->members;
      int radius = M(40) + fx_clamp((M(960)-far)/4,0,M(91));
      if (p->pattern == 1) angle = p->age*94 + p->rank*DEGREES(154);
      int lateral = BYDIR(radius,fx_cos(angle));
      int high = BYDIR(radius,fx_sin(angle));
      if (p->pattern == 2){
        lateral = (2*p->rank-p->members+1)*radius/3;
        high = fx_abs(lateral)/3;
      }
      int cut = fx_min(M(350),far/2);
      int yaw = fx_atan2(dy,dx);
      aim_at(p,b->x-BYDIR(cut,fx_cos(yaw))+BYDIR(lateral,fx_sin(yaw)),
             b->y-BYDIR(cut,fx_sin(yaw))-BYDIR(lateral,fx_cos(yaw)),b->z+M(54)+high,pace);
      return;
    }
    p->broken = 1;
  }
  /* Keep the reserve in sight off the player's beam. The innermost
   * attacker can accelerate into the blind spot of a steady pilot. */
  if (q->kind == KIND_SPARROW && q->side == SIDE_FOE && p->order != ORDER_ATTACK){
    struct Bird* b = &me.bird;
    if (!p->turn){
      int arc = b->yaw+DEGREES(78)*p->hand+p->age*65;
      aim_at(p,b->x+BYDIR(M(265),fx_cos(arc)),b->y+BYDIR(M(265),fx_sin(arc)),b->z+M(90),CRUISE);
      return;
    }
    if (p->slot == tail && steady >= 120){
      int x = b->x-BYDIR(M(122),b->nose_x), y = b->y-BYDIR(M(122),b->nose_y);
      if (fx_near_hypot(x-q->x,y-q->y) > M(126)){
        aim_at(p,x,y,b->z+M(14),BOOST);
        return;
      }
      pace = CRUISE+CM(27);
      p->enemy = TARGET_ME;
    }
  }
  int guard = NONE;
  if (p->order == ORDER_KEEP) guard = a == NONE ? TARGET_ME : flyer_target(a);
  if (p->order == ORDER_GUARD && (unsigned)a < TARGETS && g_target[a].hull) guard = a;
  if (p->order == ORDER_ATTACK && (unsigned)a < TARGETS && g_target[a].hull) p->enemy = a;
  else if (p->enemy == NONE || !g_target[p->enemy].hull || (p->age/GLANCE)%9 == 0)
    p->enemy = acquire(p,guard);
  if (p->enemy != NONE && q->kind != KIND_AIRSHIP && q->kind != KIND_KETTLE) pursue(p,pace);
  else if (guard != NONE) station(p,guard,p->b);
  else {
    p->heading = p->yaw + DEGREES(14);
    p->climb = 0;
    p->throttle = pace;
  }
}

/* A hit makes a fighter break across the line of fire. Repeated hits
 * cannot keep it rolling for ever. */
static void dodge(struct Pilot* p, struct Target* q){
  p->broken = 1;
  p->state = q->kind == KIND_SPARROW && (p->age & 1) ? SLIP : PEEL;
  p->opening = p->burst = 0;
  p->timer = BREAK_BEATS;
  p->evade = 205;
  p->trigger = 0;
  p->hand = -p->hand;
  p->heading = (p->yaw + DEGREES(102)*p->hand) & ANGLE_MASK;
  p->climb = q->z-terrain(q->x,q->y) < M(95) ? DEGREES(30) : -DEGREES(32);
  p->throttle = CRUISE + CM(35);
}

/* Aces break before the first impact. On alternate escapes they run
 * low past cover or climb towards the sun to start another attack. */
static void escape(struct Pilot* p, struct Target* q){
  dodge(p,q);
  ++p->breaks;
  p->evade = 315 + fx_random(&g_seed,145);
  if (q->name == NAME_RIVET || (p->breaks & 1)) return;
  p->state = EXTEND;
  p->throttle = BOOST;
  p->timer = 98;
  if (p->breaks & 2){
    p->heading = sunward;
    p->climb = DEGREES(34);
  } else {
    p->climb = -DEGREES(39);
    p->heading = p->yaw+DEGREES(56)*p->hand;
  }
}

/* An ace does not let himself be followed for ever. After some seconds
 * with us behind him he flares white, stands on his tail and comes
 * back at us head on with a long burst: a moment to roll, or to win. */
static void whip(struct Pilot* p, struct Target* q){
  struct Bird* b = &me.bird;
  int dx = q->x-b->x, dy = q->y-b->y, dz = q->z-b->z;
  if (p->state == WHIP){
    int from[3], at[3];
    from[0] = q->x;
    from[1] = q->y;
    from[2] = q->z;
    p->evade = fx_max(p->evade,150);
    p->enemy = TARGET_ME;
    if (!shot_lead(from,NULL,TRACER_SPEED,TARGET_ME,at)) return;
    aim_at(p,at[0],at[1],at[2],CRUISE);
    int off = fx_turn(p->yaw,p->heading);
    p->yaw = (p->yaw+fx_clamp(off,-DEGREES(5),DEGREES(5))) & ANGLE_MASK;
    p->pitch = fx_toward(p->pitch,p->climb,DEGREES(2));
    p->trigger = fx_abs(off) < DEGREES(7) && fx_abs(p->climb-p->pitch) < DEGREES(8);
    if (p->trigger && !p->burst && p->rest > 8) p->rest = 8;
    return;
  }
  int far = fx_hypot3(dx,dy,dz);
  int behind = far < M(420) && far > M(60) && BYDIR(dx,b->nose_x)+BYDIR(dy,b->nose_y)+BYDIR(dz,b->nose_z) > far*7/8 &&
               BYDIR(dx,fx_cos(p->yaw))+BYDIR(dy,fx_sin(p->yaw)) > 0;
  p->tailed = behind ? p->tailed+1 : fx_max(0,p->tailed-2);
  if (p->tailed < TAILED_MOST-g_keen/4) return;
  p->tailed = p->burst = 0;
  p->state = WHIP;
  p->timer = WHIP_BEATS;
  p->opening = WHIP_BEATS;
  p->rest = 24;
  audio_shot(SFX_WARN_QUEEN,far >> 16,0);
}

/* Speed widens a turn, while climbing bleeds off speed. Every pilot
 * samples the same wind, staggered so the cost is spread over a glance. */
static void advance(struct Pilot* p, int id){
  struct Target* q = &g_target[p->slot];
  if (p->rest) --p->rest;
  if (p->opening) --p->opening;
  if (p->timer) --p->timer;
  if (p->evade) --p->evade;
  if (p->flash) --p->flash;
  if (p->decoy) --p->decoy;
  if (!p->evade && q->kind == KIND_ACE && p->order != ORDER_ROUTE){
    if (q->flash || (arms.target == p->slot && q->lock >= 168 && arms.aims)) escape(p,q);
  }
  if (q->kind == KIND_ACE && q->name != NAME_RIVET && !(q->bits & TARGET_CLOSED) && p->order != ORDER_ROUTE) whip(p,q);
  if (!p->evade && q->flash && (q->kind == KIND_SPARROW || q->kind == KIND_WING || q->kind == KIND_DART)) dodge(p,q);
  if ((tick+id)%GLANCE == 0){
    int wind[3];
    wind_at(q->x,q->y,q->z,wind);
    p->lift += (wind[2]/60-p->lift) >> 1;
    decide(p);
    clear_ridge(p);
  }
  int rate = fx_clamp(320-(p->speed >> 10),115,280);
  if (q->kind == KIND_KETTLE || q->kind == KIND_AIRSHIP) rate >>= 1;
  if (q->kind == KIND_ACE || q->kind == KIND_WASP) rate += 45;
  if (q->name == NAME_RIVET) rate += 48;
  /* The first ones that anybody meets turn wide: one learns to get behind somebody. So do the last ones of a wave, or a fight
   * that has been won would end in circling. */
  if (q->kind == KIND_SPARROW && q->side == SIDE_FOE && (few || (mission.number == 1 && mission.phase < 2))) rate = rate*5 >> 3;
  int bank = fx_clamp(-fx_turn(p->yaw,p->heading)*5,-BANK_MAX,BANK_MAX);
  if (p->state == SLIP) bank = 0;
  p->bank += (bank-p->bank)/7;
  p->yaw = (p->yaw-p->bank*rate/BANK_MAX) & ANGLE_MASK;
  p->pitch = fx_toward(p->pitch,p->climb,218);
  int sp = fx_sin(p->pitch), cp = fx_cos(p->pitch);
  p->speed += (p->throttle-p->speed)/92 - BYDIR(PER_BEAT(31),sp) - fx_abs(p->bank)/90;
  p->speed = fx_clamp(p->speed,q->kind == KIND_AIRSHIP ? CM(30) : CM(85),BOOST);
  int level = BYDIR(p->speed,cp);
  q->vx = BYDIR(level,fx_cos(p->yaw));
  q->vy = BYDIR(level,fx_sin(p->yaw));
  q->vz = BYDIR(p->speed,sp) + p->lift;
  if (p->state == SLIP){
    int slide = BYDIR(M(2)*p->hand,fx_sin(p->timer*32768/BREAK_BEATS));
    q->vx += BYDIR(slide,fx_sin(p->yaw));
    q->vy -= BYDIR(slide,fx_cos(p->yaw));
  }
  q->x += q->vx;
  q->y += q->vy;
  q->z += q->vz;
}

/* Deliberate gaps between bursts leave a way through a head-on pass. */
static void shoot(struct Pilot* p, struct Target* q){
  if (q->kind == KIND_DART && p->enemy == TARGET_ME && !p->burst && !p->opening && !needle_may()){
    p->rest = 8;
    return;
  }
  /* Opening the blades is a commitment. A dodge cancels the warning
   * and the next attack has to show the full warning all over again. */
  if ((q->kind == KIND_SPARROW || q->kind == KIND_DART || q->name == NAME_RIVET) && !p->burst && !p->opening){
    p->rest = q->kind == KIND_DART ? WARN_DART : WARN;
    p->opening = p->rest+24;
    return;
  }
  int error = p->error * (q->side == SIDE_US ? 18 : 45);
  int speed = q->kind == KIND_DART ? M(8) : TRACER_SPEED;
  int level = BYDIR(speed,fx_cos(p->pitch+error));
  int kind = q->kind == KIND_DART ? SHOT_ROCKET : SHOT_GUN;
  int at = NONE;
  if (q->kind == KIND_ACE && !p->burst && p->state != WHIP && fx_random(&g_seed,4) == 0){
    kind = SHOT_MISSILE;
    at = p->enemy;
  }
  shot_new(kind,p->slot,q->x,q->y,q->z,BYDIR(level,fx_cos(p->yaw+error)),BYDIR(level,fx_sin(p->yaw+error)),BYDIR(speed,fx_sin(p->pitch+error)),at);
  p->flash = 3;
  p->rest = p->state == WHIP ? 6 : 8;
  if (q->kind == KIND_DART) p->rest = 13;
  if (++p->burst >= (q->kind == KIND_SPARROW ? 3 : q->kind == KIND_DART ? 2 : p->state == WHIP ? 5 : BURST) || kind == SHOT_MISSILE){
    p->burst = 0;
    p->opening = 0;
    p->rest = 93 - g_keen/5 + fx_random(&g_seed,40);
  }
}

/* A lost plane tumbles along its old path, drawing smoke all the way
 * to the ground. It has already stopped accepting hits. */
static void fall(struct Pilot* p, struct Target* q){
  if (p->state != FALL){
    /* A swarm whose leader is gone scatters for exactly two seconds.
     * Unlink it now before a new pilot can reuse the leader's slot. */
    for (int i = 0; i < FLYERS; ++i){
      struct Pilot* tail = &plane[i];
      if (tail->slot <= 0 || tail->partner != q->owner) continue;
      tail->partner = NONE;
      if (q->kind == KIND_SPARROW && tail->state != FALL){
        tail->broken = 1;
        extend(tail);
        tail->timer = 120;
        tail->trigger = tail->opening = tail->burst = 0;
        tail->heading += DEGREES(68)*tail->hand;
      }
    }
    p->state = FALL;
    p->timer = 0;
    spark_burst(q->x,q->y,q->z,PER_BEAT(3300),13,60,150,q->side == SIDE_US ? 0x9BE : 0x837,SPARK_GRAIN);
    spark_burst(q->x,q->y,q->z,PER_BEAT(2200),9,56,125,0x8FF,SPARK_LIGHT);
    if (++wrecks % 5 == 0 && q->kind == KIND_SPARROW && !q->name){
      fx_burst(BLAST_LARGE | (q->side == SIDE_US ? 0 : BLAST_THORN),q->x,q->y,q->z,q->vx,q->vy,q->vz);
      dismiss(p);
      return;
    }
    if (p->vapour) trail_end(p->vapour);
    p->vapour = 0;
    fx_burst(BLAST_MEDIUM | (q->side == SIDE_US ? 0 : BLAST_THORN),q->x,q->y,q->z,q->vx,q->vy,q->vz);
    audio_shot(SFX_BLAST_MED,fx_near_hypot(q->x-me.bird.x,q->y-me.bird.y) >> 16,0);
  }
  ++p->timer;
  p->pitch = fx_toward(p->pitch,-DEGREES(69),160);
  p->bank += p->hand*(DEGREES(4) + (fx_sin(p->timer*900) >> 5));
  q->vz -= PER_BEAT(38);
  q->x += q->vx;
  q->y += q->vy;
  q->z += q->vz;
  if (!p->smoke) p->smoke = trail_new(TRAIL_SMOKE);
  trail_point(p->smoke,q->x,q->y,q->z);
  if (q->z < terrain(q->x,q->y)+M(3) || p->timer > 480){
    fx_burst(BLAST_LARGE | (q->side == SIDE_US ? 0 : BLAST_THORN),q->x,q->y,q->z,0,0,0);
    if ((q->kind == KIND_KETTLE || q->kind == KIND_AIRSHIP) && p->timer <= 480)
      forge_bowl(q->x,q->y,14,6);
    dismiss(p);
  }
}

/* The Bloom fires aft independently of the bombing run. Its gunner
 * checks the rear arc before every round of a three-shot burst. He
 * sits on top of the tail: whoever comes up from below he cannot see. */
static void rear_gun(struct Pilot* p, struct Target* q){
  if (p->rest || q->side != SIDE_FOE) return;
  int dx = me.bird.x-q->x, dy = me.bird.y-q->y;
  if (BYDIR(dx,fx_cos(p->yaw))+BYDIR(dy,fx_sin(p->yaw)) > -M(30)) return;
  int far = fx_near_hypot(dx,dy);
  if (far > M(510) || q->z-me.bird.z > far/4+M(8)) return;
  int from[3], hit[3];
  from[0] = q->x;
  from[1] = q->y;
  from[2] = q->z;
  if (!shot_lead(from,NULL,TRACER_SPEED,TARGET_ME,hit)) return;
  int x = hit[0]-q->x, y = hit[1]-q->y, z = hit[2]-q->z;
  int scale = fx_div(TRACER_SPEED,fx_max(M(1),fx_hypot3(x,y,z)));
  shot_new(SHOT_GUN,p->slot,q->x,q->y,q->z,FXMUL(x,scale),FXMUL(y,scale),FXMUL(z,scale),NONE);
  p->flash = 4;
  p->rest = 10;
  if (++p->burst == 3){
    p->burst = 0;
    p->rest = 215-g_keen*3/5;
  }
}

/* The runner leaves a finite trail. Old mines give back both slots
 * even if the player misses them all or flies away. */
static void mine(struct Pilot* p, struct Target* q, int far){
  if (p->age > 720 || far > M(1350)){
    dismiss(p);
    return;
  }
  if (p->age > 32 && far < M(27) && fx_abs(me.bird.z-q->z) < M(18)){
    shot_blast(q->x,q->y,q->z,M(37),23,p->slot,HOW_MISSILE);
    fx_burst(BLAST_MEDIUM | (q->side == SIDE_US ? 0 : BLAST_THORN),q->x,q->y,q->z,0,0,0);
    dismiss(p);
  }
}

/* Retract the blades and glide down to the clutch. As the last
 * metres close, the field catches the ship and holds it motionless.
 * Follow any change in the surface while the ship is docked. */
static void dock(struct Pilot* p, struct Target* q){
  int dx = M(p->a)-q->x, dy = M(p->b)-q->y;
  int far = fx_hypot(dx,dy);
  if (far > M(1)) p->yaw += fx_clamp(fx_turn(p->yaw,fx_atan2(dy,dx)),-510,510);
  p->bank = fx_toward(p->bank,0,300);
  int speed = fx_min(M(2),far);
  q->vx = fx_muldiv(dx,speed,fx_max(1,far));
  q->vy = fx_muldiv(dy,speed,fx_max(1,far));
  q->x += q->vx;
  q->y += q->vy;
  int floor = terrain(q->x,q->y)+M(6);
  int height = floor+fx_min(M(98),far/3);
  q->vz = fx_max(floor-q->z,fx_clamp(height-q->z,-M(2),M(2)));
  q->z += q->vz;
  p->pitch = fx_toward(p->pitch,fx_clamp(q->vz/40,-DEGREES(25),DEGREES(25)),180);
  p->speed = CM(100);
}

/* Rotate two or three attack slots through the living swarm. Check
 * the whole heading change over two seconds, including pitch. */
static void swarm_turn(void){
  struct Bird* b = &me.bird;
  if (fx_abs(fx_turn(bearing,b->yaw)) > DEGREES(12) || fx_abs(slope-b->climb) > DEGREES(10) || b->rolling || b->looping){
    bearing = b->yaw;
    slope = b->climb;
    steady = 0;
  } else if (steady < 240) ++steady;
  if (tick%60 != 1 && steady != 120) return;
  few = 0;
  for (int j = 0; j < FLYERS; ++j){
    int t = alive(j);
    if (t != NONE && g_target[t].side == SIDE_FOE && (g_target[t].kind == KIND_SPARROW || g_target[t].kind == KIND_DART)) ++few;
  }
  few = few && few <= 2;
  int next = (tick/240)*3%FLYERS;
  int n = 0, best = M(1350);
  tail = NONE;
  for (int j = 0; j < FLYERS; ++j){
    int i = (next+j)%FLYERS;
    int t = alive(i);
    if (t == NONE || g_target[t].kind != KIND_SPARROW || g_target[t].side != SIDE_FOE) continue;
    struct Pilot* p = &plane[i];
    if (p->order == ORDER_ATTACK || !p->broken) continue;
    p->turn = ++n <= 3;
    if (!p->turn) continue;
    struct Target* q = &g_target[t];
    int dx = q->x-b->x, dy = q->y-b->y;
    int d = fx_near_hypot(dx,dy) + (BYDIR(dx,b->nose_x)+BYDIR(dy,b->nose_y))/2;
    if (d < best){
      best = d;
      tail = t;
    }
  }
}

/* Follow orders, then test the new position against the land as it is
 * now. A recently erected wall can be too close for a pull-up. */
void air_beat(void){
  ++tick;
  swarm_turn();
  for (int i = 0; i < FLYERS; ++i){
    struct Pilot* p = &plane[i];
    if (p->slot <= 0) continue;
    struct Target* q = &g_target[p->slot];
    if (!q->hull){
      fall(p,q);
      continue;
    }
    ++p->age;
    int far = fx_near_hypot(q->x-me.bird.x,q->y-me.bird.y);
    if (p->order == ORDER_LEAVE && far > M(1800)){
      dismiss(p);
      continue;
    }
    if (q->kind == KIND_MINE){
      mine(p,q,far);
      continue;
    }
    if (q->kind == KIND_BALLOON) continue;
    if (q->kind == KIND_KETTLE) rear_gun(p,q);
    if (q->kind == KIND_MINER && p->age%115 == 0 && far < M(820))
      flyer_new(KIND_MINE,q->side,q->x >> 16,q->y >> 16,q->z >> 16,p->yaw);
    if (p->order == ORDER_DOCK) dock(p,q);
    else advance(p,i);
    if (q->name == NAME_RIVET && p->order != ORDER_DOCK && far < M(17) && fx_abs(q->z-me.bird.z) < M(12)){
      if (!p->evade && me_brushed(q->x,q->y,q->z)) dodge(p,q);
    }
    if (q->z < terrain(q->x,q->y)+M(3)){
      target_hurt(p->slot,q->hull,NONE,HOW_WALL);
      audio_shot(SFX_WALL_CRASH,far >> 16,0);
      continue;
    }
    if (p->trigger && !p->rest && p->enemy != NONE && g_target[p->enemy].hull) shoot(p,q);
    if (q->kind == KIND_DART && p->opening && p->rest && p->enemy == TARGET_ME && far < M(460))
      arms.threat = p->rest + far/M(8);
    if (far > M(950)) continue;
    fx_engine(q->x-q->vx*5,q->y-q->vy*5,q->z-q->vz*5,170,q->side == SIDE_US ? 0 : TRACER_THORN);
    if (q->hull*3 <= q->hull_most || q->flash){
      if (!p->smoke) p->smoke = trail_new(TRAIL_SMOKE);
      if (!trail_point(p->smoke,q->x,q->y,q->z)) p->smoke = 0;
    } else if (p->smoke){
      trail_end(p->smoke);
      p->smoke = 0;
    }
    if (fx_abs(p->bank) > DEGREES(54)){
      if (!p->vapour) p->vapour = trail_new(TRAIL_VAPOUR);
      if (!trail_point(p->vapour,q->x,q->y,q->z)) p->vapour = 0;
    } else if (p->vapour){
      trail_end(p->vapour);
      p->vapour = 0;
    }
  }
}

/* Apply damage, the roll and muzzle flashes to the current moving pose. */
void air_draw(struct Frame* f){
  for (int i = 0; i < FLYERS; ++i){
    struct Pilot* p = &plane[i];
    if (p->slot <= 0) continue;
    struct Target* q = &g_target[p->slot];
    int far;
    if (!in_sight(f,q->x,q->y,q->z,q->reach+M(10),&far) || far > M(2100)) continue;
    int fig = q->kind == KIND_DART ? FIG_DART : q->kind == KIND_KETTLE ? FIG_KETTLE :
              q->kind == KIND_WASP ? FIG_STRIPED : q->kind == KIND_WING ? (q->name == NAME_WREN ? FIG_WING_B : FIG_WING_A) : FIG_SPARROW;
    if (q->kind == KIND_MINE) fig = FIG_MINE;
    if (q->kind == KIND_BALLOON) fig = FIG_BALLOON;
    if (q->kind == KIND_AIRSHIP) fig = FIG_AIRSHIP;
    if (q->name == NAME_COG || q->name == NAME_CRANK) fig = FIG_ACE_TWIN;
    if (q->name == NAME_PEWTER) fig = FIG_ACE_PEWTER;
    if (q->name == NAME_KING) fig = FIG_ACE_KING;
    int pose = p->opening && (fig == FIG_SPARROW || fig == FIG_KETTLE) ? OPEN_POSE : 0;
    struct FigureDraw* d = figure_add(f,fig,figure_wave(fig,pose,g_beats/3+i),q->x,q->y,q->z);
    int shade = q->bits & TARGET_SHADE && (g_beats+i*23)%46 < 17;
    int roll = p->state == PEEL ? p->hand*(BREAK_BEATS-p->timer)*ANGLE_TURN/BREAK_BEATS : 0;
    figure_turn(d,p->yaw,p->pitch,p->bank+roll);
    d->casts = far < M(510);
    if (p->joined){
      int dx = BYDIR(M(8),d->right[0]), dy = BYDIR(M(8),d->right[1]), dz = BYDIR(M(8),d->right[2]);
      d->x -= dx;
      d->y -= dy;
      d->z -= dz;
      struct FigureDraw* half = figure_add(f,fig,d->pose,q->x+dx,q->y+dy,q->z+dz);
      figure_turn(half,p->yaw,p->pitch,p->bank+roll+DEGREES(180));
      half->lamps = ACE_TWIN_LAMP_ENGINE;
    }
    if (pose || p->state == WHIP || (p->opening && fig == FIG_DART)) glow_add(f,q->x,q->y,q->z,2900,0xFEF,GLOW_ROUND);
    /* Black on a black sky: by night the light inside of them is seen from outside. */
    else if (g_time > DUSK && q->side == SIDE_FOE && !(q->bits & TARGET_HIDDEN)) glow_add(f,q->x,q->y,q->z,fx_min(1500+(far >> 16)*3,3400),0xB2A,GLOW_ROUND);
    if (shade){
      d->look = LOOK_GHOST;
      d->tint = 0xF8F;
      d->much = 150;
      d->casts = 0;
    }
    if (fig == FIG_MINE && (p->age/8 & 1)) d->lamps = MINE_LAMP_BEACON;
    if (fig == FIG_BALLOON) d->lamps = BALLOON_LAMP_BEACON;
    if (fig == FIG_SPARROW || fig == FIG_DART || fig == FIG_KETTLE || q->kind == KIND_WING || q->kind == KIND_ACE){
      d->lamps = fig == FIG_KETTLE ? KETTLE_LAMP_ENGINE_L | KETTLE_LAMP_ENGINE_R : SPARROW_LAMP_ENGINE;
      if (p->flash) d->lamps |= SPARROW_LAMP_MUZZLE_L | SPARROW_LAMP_MUZZLE_R;
      if (q->hull*2 < q->hull_most) d->parts |= SPARROW_PART_DMG;
      if (q->name == NAME_RIVET){
        d->paint = 0x42F;
        if (q->hull*6 < q->hull_most) d->parts = FIG_PARTS_EXPLICIT | SPARROW_PART_DMG;
      }
    }
    if (q->flash){
      d->look = LOOK_TINTED;
      d->tint = 0xFFF;
      d->much = q->flash*30;
    }
  }
}
