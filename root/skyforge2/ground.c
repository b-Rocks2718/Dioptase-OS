/* Each moving formation owns a short road copied from the land file. The
 * target is the authoritative position. Sample the same patch before driving
 * off it so a change in terrain is distinct from driving up a steep hill.
 * All state belongs to the game process, and lasts at most one mission. */
#include "ground.h"
#include "land_load.h"
#include "plat.h"
#include "spark.h"
#include "figures.h"
#include "blast.h"
#include "water.h"

#define DROWN_BEATS 45
#define ROLL_BEATS_GROUND 65
#define ADRIFT_BEATS 165
#define CROSSING_M 32
#define LIGHT_LOW 34                 /* metres: whoever flies lower is not in the beam */
#define ROAD_WORDS (2*ROUTE_POINTS)

/* A disabled vehicle stays in its own slot until its last tumble is drawn. */
struct Unit {
  int slot;
  int generation;                   /* a withdrawn target slot may be reused */
  int kind;
  int camp;
  int member;
  int variant;
  int yaw;
  int pitch;
  int gun;
  int flash;
  int charge;                        /* freeze aim at the warning flash */
  int fuse;
  int salvo[3];
  int mounts;
  int bank;
  int floor;
  int centre;
  int height;
  int speed;
  int next;
  int step_x;                       /* constant on one straight segment */
  int step_y;
  int heading;
  int distance;
  int count;
  int round;
  int ahead;
  int fire;
  int reload;
  int alert;
  int wet;
  int dry;
  int fall;
  int toss;
  int drift_x;                      /* a wreck that the water carries along, 16.16 m a beat; 0: it lies there */
  int drift_y;
  int age;
  int *road;
  int number;                       /* what it goes by outside of this file */
};
static struct Unit units[UNITS];
/* As with the fliers: the place in the list and, above that, how many had been made before it. The place of a wreck is given
 * again, a number never. */
#define PLACE_BITS 6
#define PLACE(u) ((u) & (1 << PLACE_BITS)-1)
static int made;                    /* units since the program began */
static int* roads;
static int rail_live;


/* Hull, horizontal reach, height endangered by flood and score, in KIND order. */
static short hulls[11] = {10,4,9,6,12,18,45,25,25,40,4};
static short radius[11] = {10,11,10,13,12,21,41,19,32,24,8};
static short heights[11] = {4,4,6,8,6,8,12,10,6,14,9};
static short awards[11] = {100,60,150,180,220,200,550,240,200,400,90};

/* A wreck still owns its target while it tumbles. Withdrawal, even if
 * another object immediately reuses the number, ends ownership at once. */
static int attached(int i){
  struct Unit* p = &units[i];
  if (p->slot <= 0) return 0;
  struct Target* b = &g_target[p->slot];
  return b->kind == p->kind && b->owner == i && b->generation == p->generation;
}

/* A fresh order may follow either a full target reset or an active phase. */
void ground_open(void){
  rail_live = 0;
  if (!roads) roads = (int*)plat_alloc(UNITS*ROAD_WORDS*4);
  for (int i = 0; i < UNITS; ++i){
    struct Unit* p = &units[i];
    if (p->kind && attached(i)) target_gone(p->slot);
    p->kind = 0;
    p->slot = NONE;
  }
}

/* A departing wreck no longer counts towards a goal. */
static int alive(int i){ return attached(i) && g_target[units[i].slot].hull ? units[i].slot : NONE; }

/* The unit that goes by this number, if it is still whole. */
static struct Unit* unit(int u){
  int i = PLACE(u);
  return u > 0 && i < UNITS && units[i].number == u && alive(i) != NONE ? &units[i] : NULL;
}
int unit_target(int u){
  struct Unit* p = unit(u);
  return p ? p->slot : NONE;
}

/* File ordinal stays stable even when an earlier member has disappeared. */
int camp_unit(int camp, int kind, int index){
  for (int i = 0; i < UNITS; ++i){
    struct Unit* p = &units[i];
    if (p->camp == camp && p->kind == kind && p->member == index && alive(i) != NONE) return p->number;
  }
  return NONE;
}

/* A ship needs water under its keel to move or fire. */
int unit_stranded(int u){
  struct Unit* p = unit(u);
  return p && p->dry;
}

/* The detector keeps a contact briefly when we go behind cover. */
int unit_alert(int u){
  struct Unit* p = unit(u);
  return p && p->alert > 0;
}

/* Filter just the ground roster. KIND_NONE includes ships and emplacements. */
int units_left(int kind, int side){
  int n = 0;
  for (int i = 0; i < UNITS; ++i){
    int t = alive(i);
    if (t != NONE && (!kind || kind == units[i].kind) && g_target[t].side == side) ++n;
  }
  return n;
}

/* The same draft is used when a ship starts dry and when it runs aground. */
static int footing(struct Unit* p, int at){
  int g = g_ground[at];
  if (p->kind == KIND_BRIDGE && p->variant) return M(p->variant);
  if (p->kind == KIND_TRAIN && p->camp == CAMP_RAIL){
    struct Target* car = &g_target[p->slot];
    int y = car->y >> 16;
    if (fx_abs((car->x >> 16)-1340) < 58 && (y == 1640 || y == 2410)){
      int bridge = camp_unit(CAMP_RAIL,KIND_BRIDGE,y == 1640 ? 0 : 1);
      if (bridge != NONE) return units[PLACE(bridge)].floor;
      /* Removal of the deck derails even a wagon over the shallow bank. */
      target_hurt(p->slot,car->hull,TARGET_ME,HOW_WALL);
    }
  }
  if (p->kind == KIND_SHIP){
    int draft = HEIGHT(3+2*p->variant);
    int depth = g_from[at] == FROM_SEA ? g_sea-g : g_water[at];
    p->dry = depth < draft;
    return HEIGHT_TO_FIX(g+fx_max(depth,draft));
  }
  return HEIGHT_TO_FIX(g);
}

/* Reserve both slots or neither. Slots containing wrecks are freed after a second. */
int unit_new(int kind, int side, int variant, int x, int y, int yaw){
  if (kind < KIND_TANK || kind > KIND_LIGHT || !roads) return NONE;
  int k = kind-KIND_TANK;
  for (int i = 0; i < UNITS; ++i){
    struct Unit* p = &units[i];
    if (p->kind) continue;
    int hp = hulls[k], reach = radius[k];
    if (kind == KIND_SHIP){
      variant = fx_clamp(variant,0,2);
      hp += variant*38;
      reach += variant*25;
    }
    int t = target_new(kind,side,i,hp,M(reach),awards[k]);
    if (t == NONE) return NONE;
    p->kind = kind;
    p->slot = t;
    p->number = i | ++made << PLACE_BITS;
    p->generation = g_target[t].generation;
    p->camp = p->member = p->pitch = p->bank = p->wet = p->dry = p->fall = p->toss = p->age = p->drift_x = p->drift_y = 0;
    p->variant = variant;
    p->gun = p->yaw = yaw;
    p->charge = p->flash = 0;
    p->mounts = 7;
    p->height = M(heights[k]);
    p->centre = p->height/2;
    p->fire = 1;
    p->reload = 30 + i*13%90;
    p->alert = p->count = p->speed = p->next = p->round = p->distance = 0;
    p->ahead = NONE;
    p->road = roads+i*ROAD_WORDS;
    struct Target* b = &g_target[t];
    b->bits |= TARGET_GROUND;
    b->x = x;
    b->y = y;
    p->floor = footing(p,land_at(x >> CELL_SHIFT,y >> CELL_SHIFT));
    b->z = p->floor + p->centre;
    return p->number;
  }
  return NONE;
}

/* A zero speed or empty path orders a halt. Positions are copied, never borrowed. */
void unit_route(int u, int* points, int n, int speed, int round){
  struct Unit* p = unit(u);
  if (!p) return;
  p->count = points ? fx_clamp(n,0,ROUTE_POINTS) : 0;
  p->round = round;
  p->speed = M(fx_clamp(speed,0,320))/60;
  p->next = p->distance = 0;
  for (int j = 0; j < p->count*2; ++j) p->road[j] = points[j];
}

/* Zero silences a gun until it gets fresh orders. */
void unit_fire(int u, int how){
  struct Unit* p = unit(u);
  if (p) p->fire = how;
}

/* A wave takes it along: it is lost with the next beat, when whoever counts will see it, and its wreck tumbles in the water
 * for some seconds. */
void unit_sweep(int u, int vx, int vy){
  struct Unit* p = unit(u);
  if (!p) return;
  p->drift_x = vx;
  p->drift_y = vy;
}

/* The wreck in the water: it turns over and over at the surface until it goes under. */
static void adrift(struct Unit* p, struct Target* b){
  if (!p->fall) spark_burst(b->x,b->y,b->z+M(3),PER_BEAT(1700),14,70,520,0xFFF,SPARK_SPRAY);
  b->x += p->drift_x;
  b->y += p->drift_y;
  p->drift_x -= p->drift_x >> 7;
  p->bank += 760;
  p->yaw += 290;
  int at = land_at(b->x >> CELL_SHIFT,b->y >> CELL_SHIFT);
  int top = HEIGHT_TO_FIX(g_ground[at]+g_water[at])-CM(150)-fx_max(0,p->fall-100)*CM(9);
  p->floor += (top-p->floor) >> 3;
  b->z = p->floor+p->centre;
  if (!(p->fall&7)) spark_new(b->x,b->y,p->floor+M(3),p->drift_x/2,0,PER_BEAT(300),50,900,0xFFE,SPARK_PUFF);
}

/* Join at the first waypoint beyond the nearest road segment. This keeps
 * long formations spaced at their initial intervals on a common loop. */
static void join(struct Unit* p){
  struct Target* b = &g_target[p->slot];
  int best = 0x7fffffff;
  for (int j = 0; j < p->count; ++j){
    int k = j+1;
    if (k == p->count){
      if (!p->round) break;
      k = 0;
    }
    int x = p->road[2*j] >> 16, y = p->road[2*j+1] >> 16;
    int dx = (p->road[2*k] >> 16)-x, dy = (p->road[2*k+1] >> 16)-y;
    int a = (b->x >> 16)-x, c = (b->y >> 16)-y;
    int d = dx*dx+dy*dy;
    if (!d) continue;
    int w = fx_clamp(fx_muldiv(a*dx+c*dy,1024,d),0,1024);
    a -= w*dx/1024;
    c -= w*dy/1024;
    if (a*a+c*c < best){
      best = a*a+c*c;
      p->next = k;
      p->yaw = fx_atan2(dy,dx);
    }
  }
}

/* Checkpoints place the entire formation back on a surveyed straight.
 * Forget the old heading and height before the first collision test. */
void unit_rejoin(int u, int x, int y){
  struct Unit* p = unit(u);
  if (!p) return;
  struct Target* b = &g_target[p->slot];
  b->x = x;
  b->y = y;
  p->distance = 0;
  join(p);
  p->floor = footing(p,land_at(x >> CELL_SHIFT,y >> CELL_SHIFT));
  b->z = p->floor+p->centre;
}

/* Read a route only at deployment. A formation has no per-beat land-table scan. */
static int deploy(int camp, int side, int kind, int member){
  int n = 0, prev = NONE, last_route = 0;
  int order[11];
  for (int k = 0; k < 11; ++k) order[k] = 0;
  for (int i = 0; g_land && i < g_land->nthing; ++i){
    struct LandThing* t = &g_things[i];
    if (t->kind != THING_CAMP || t->p[0] != camp || !t->p[1]) continue;
    if (t->p[1] < KIND_TANK || t->p[1] > KIND_LIGHT) continue;
    int no = order[t->p[1]-KIND_TANK]++;
    if (kind && (t->p[1] != kind || no != member)) continue;
    int u = unit_new(t->p[1],side,t->p[2],t->x,t->y,t->yaw);
    if (u == NONE) continue;
    struct Unit* p = &units[PLACE(u)];
    p->camp = camp;
    if (camp == CAMP_RAIL) rail_live = 1;
    p->member = no;
    p->fire = t->p[5];
    int route = t->p[3];
    if (route){
      for (int j = 0; j < g_land->nthing && p->count < ROUTE_POINTS; ++j){
        struct LandThing* q = &g_things[j];
        if (q->kind != THING_CAMP || q->p[0] != camp || q->p[1] || q->p[3] != route) continue;
        p->road[2*p->count] = q->x;
        p->road[2*p->count+1] = q->y;
        ++p->count;
      }
      p->round = t->p[4] < 0;
      p->speed = M(fx_abs(t->p[4]))/60;
      if (route == last_route) p->ahead = prev;
      join(p);
      prev = u;
      last_route = route;
    }
    ++n;
  }
  return n;
}

/* Bring in the entire formation in file order. */
int camp_open(int camp, int side){ return deploy(camp,side,0,0); }

/* A delayed reinforcement can still follow the patrol stored in the land. */
int camp_call(int camp, int side, int kind, int member){
  if (!deploy(camp,side,kind,member)) return NONE;
  return camp_unit(camp,kind,member);
}

/* Return a deck attachment point in the ship's moving frame. Zero gun
 * bits remove the corresponding turrets from the model. */
void unit_deck(int u, int guns, int ahead, int* at){
  struct Unit* p = unit(u);
  if (!p) return;
  struct Target* b = &g_target[p->slot];
  p->mounts = guns;
  if (!at) return;
  at[0] = b->x+BYDIR(ahead,fx_cos(p->yaw));
  at[1] = b->y+BYDIR(ahead,fx_sin(p->yaw));
  at[2] = p->floor+M(17);
}

/* A convoy queues behind its leader. A cut in the railway leaves a gap
 * for the next wagon to fall into rather than towing it over the gap. */
static void travel(struct Unit* p, struct Target* b){
  if (p->next >= p->count || p->dry || !p->speed) return;
  int a = unit_target(p->ahead);
  if (a != NONE && p->kind != KIND_TRAIN){
    struct Target* lead = &g_target[a];
    if (fx_near_hypot(lead->x-b->x,lead->y-b->y) < M(CROSSING_M)) return;
  }
  if (!p->distance){
    int dx = p->road[2*p->next]-b->x, dy = p->road[2*p->next+1]-b->y;
    p->distance = fx_hypot(dx >> 5,dy >> 5) << 5;
    p->heading = fx_atan2(dy,dx);
    if (p->distance > p->speed){
      p->step_x = fx_muldiv(dx,p->speed,p->distance);
      p->step_y = fx_muldiv(dy,p->speed,p->distance);
    }
  }
  if (p->distance <= p->speed){
    b->vx = p->road[2*p->next]-b->x;
    b->vy = p->road[2*p->next+1]-b->y;
    p->distance = 0;
    if (++p->next == p->count && p->round) p->next = 0;
  } else {
    b->vx = p->step_x;
    b->vy = p->step_y;
    p->distance -= p->speed;
    p->yaw += fx_clamp(fx_turn(p->yaw,p->heading),-1050,1050);
  }
  b->x += b->vx;
  b->y += b->vy;
}

/* Recheck the old footprint before moving. Flooding has a short grace
 * period for splashes. Uplift and sudden subsidence disable a hull at once. */
static void drive(struct Unit* p, struct Target* b){
  int at = land_at(b->x >> CELL_SHIFT,b->y >> CELL_SHIFT);
  int floor = footing(p,at), change = floor-p->floor;
  int how = NONE;
  if (!b->hull) return;
  if ((g_lava && g_water[at]) || p->drift_x | p->drift_y) how = HOW_FLOOD;
  else if (p->kind != KIND_SHIP){
    if (change < -M(5) || change > M(4) || (change > CM(25) && (g_rising[at]&RISING))) how = HOW_WALL;
    /* On a road vehicle the engine floods at the hull roof, below the turret. */
    else if (HEIGHT_TO_FIX(g_water[at]) >= (p->kind == KIND_TANK || p->kind == KIND_TRUCK ? p->centre : p->height)){
      if (++p->wet >= DROWN_BEATS) how = HOW_FLOOD;
    } else p->wet = 0;
  }
  if (how != NONE){
    p->toss = how == HOW_WALL && change > 0;
    target_hurt(p->slot,b->hull,TARGET_ME,how);
    return;
  }
  b->vx = b->vy = 0;
  travel(p,b);
  at = land_at(b->x >> CELL_SHIFT,b->y >> CELL_SHIFT);
  p->floor = footing(p,at);
  /* A graded rail can climb hills but a freshly excavated face breaks it. */
  int step = p->kind == KIND_TRAIN && (g_cover[at] == COVER_DAMP || g_cover[at] == COVER_SAND) ? M(2) : M(7);
  if (p->kind != KIND_SHIP && fx_abs(p->floor-floor) > step){
    target_hurt(p->slot,b->hull,TARGET_ME,HOW_WALL);
    return;
  }
  b->vz = p->floor+p->centre-b->z;
  b->z += b->vz;
  if (p->kind == KIND_SHIP){
    int roll = p->dry ? DEGREES(29) : 0;
    if (p->camp == CAMP_FLEET && p->mounts != 7){
      /* Smoke rises off the damaged deck. One surviving mount means
       * the far wing is taking water. Losing it rolls the hull over. */
      if (!p->mounts) roll = DEGREES(180);
      else if (!(p->mounts & (p->mounts-1))) roll = DEGREES(21);
      if (!(p->age&7) && p->bank < DEGREES(100))
        spark_new(b->x,b->y,p->floor+M(18),0,0,CM(105),96,2700,0x423,SPARK_PUFF);
    }
    p->bank = fx_toward(p->bank,roll,245);
  }
}

/* Sensor and gun directors share a terrain test. Look only along the line
 * of flight, including raised banks. The shot still tests intervening cells. */
static int visible(struct Target* a, struct Target* b, int range){
  int dist = fx_near_hypot(a->x-b->x,a->y-b->y);
  if (dist > M(range) || fx_abs(b->z-a->z) > M(range)) return 0;
  int n = 2 + (dist >> 21);
  int x = a->x, y = a->y, z = a->z+M(6);
  int dx = (b->x-x)/n, dy = (b->y-y)/n, dz = (b->z-z)/n;
  for (int j = 1; j < n; ++j){
    x += dx; y += dy; z += dz;
    if (g_ground[land_at(x >> CELL_SHIFT,y >> CELL_SHIFT)] >= FIX_TO_HEIGHT(z)) return 0;
  }
  return 1;
}

/* Security lights sweep slowly until a flyer crosses the cone and follow it
 * no faster than hands can turn them. They see neither whoever hugs the
 * ground nor whoever rolls. Dishes lose a low target even when the sky
 * above the canyon is clear. */
static void watch(struct Unit* p, struct Target* b){
  int dx = me.bird.x-b->x, dy = me.bird.y-b->y;
  if (b->side == SIDE_US || !g_target[TARGET_ME].hull) return;
  if (p->kind == KIND_DISH){
    if (me.bird.above >= M(45) && visible(b,g_target,1340)) p->alert = 24;
  } else {
    if (!p->alert) p->gun = p->yaw+p->age*65;
    int off = fx_turn(p->gun,fx_atan2(dy,dx));
    if (fx_abs(off) < DEGREES(19) && me.bird.above > M(LIGHT_LOW) && !me.bird.rolling && visible(b,g_target,500)){
      p->gun += fx_clamp(off,-DEGREES(9),DEGREES(9));
      p->alert = 22;
    }
  }
}

/* A local director can be silenced without destroying all the guns. */
static int cued(struct Unit* p, struct Target* b){
  if (p->camp != CAMP_RADAR && p->camp != CAMP_SUPPLY) return 1;
  for (int i = 0; i < UNITS; ++i){
    struct Unit* q = &units[i];
    if (!q->kind || q->camp != p->camp || !q->alert || alive(i) == NONE) continue;
    struct Target* t = &g_target[q->slot];
    if (p->camp == CAMP_SUPPLY || fx_near_hypot(t->x-b->x,t->y-b->y) < M(130)) return 1;
  }
  return 0;
}

/* Only one director scans the roster on a beat. Prefer the pilot when
 * ordered, otherwise choose the closest visible hostile without a blind arc. */
static int choose(struct Unit* p, struct Target* b, int range){
  if (p->fire == 2 && b->side != SIDE_US && g_target[0].hull && visible(b,g_target,range)) return 0;
  int found = NONE, least = M(range);
  for (int i = 0; i < TARGETS; ++i){
    struct Target* t = &g_target[i];
    if (!t->hull || t->side == b->side || (t->bits & TARGET_HIDDEN)) continue;
    int d = fx_near_hypot(b->x-t->x,b->y-t->y) + (fx_abs(b->z-t->z) >> 1);
    if (d < least){
      least = d;
      found = i;
    }
  }
  if (found != NONE && !visible(b,g_target+found,range)) return NONE;
  return found;
}

/* Aim ahead of the target. Shells fall by gravity times the triangular
 * number of flight beats. Flak bursts at the predicted height of the pass. */
static void engage(struct Unit* p, struct Target* b){
  int k = p->kind;
  if (p->reload) --p->reload;
  if (p->flash) --p->flash;
  if (p->alert) --p->alert;
  if (k == KIND_DISH || k == KIND_LIGHT){
    if (!((g_ticks+p->slot)&7)) watch(p,b);
    return;
  }
  if (!p->fire || p->dry || (b->bits & TARGET_HIDDEN)){
    p->charge = 0;
    return;
  }
  if (p->charge){
    if (--p->charge) return;
    /* Keep the old bearing through the warning. A break turn or a dive
     * during the flash spoils even a close-range shot. */
    int muzzle = b->z+p->centre+M(2);
    if (shot_new(SHOT_FLAK,p->slot,b->x,b->y,muzzle,p->salvo[0],p->salvo[1],p->salvo[2],p->fuse) != NONE){
      spark_burst(b->x,b->y,muzzle,PER_BEAT(1600),6,15,270,0xF8F,SPARK_LIGHT);
      p->flash = 8;
    }
    p->reload = k == KIND_TRAIN ? 249 : 170;
    return;
  }
  if (p->reload || g_ticks%UNITS != b->owner ||
      k == KIND_TRUCK || k == KIND_DEPOT || k == KIND_BRIDGE ||
      (k == KIND_TRAIN && p->variant != 1)) return;
  int type = k == KIND_SITE ? SHOT_MISSILE : k == KIND_FLAK || k == KIND_TRAIN ? SHOT_FLAK : SHOT_SHELL;
  if ((type == SHOT_MISSILE || type == SHOT_FLAK) && !cued(p,b)) return;
  int target = choose(p,b,k == KIND_TANK ? 450 : k == KIND_TRAIN ? 570 : k == KIND_SITE ? 1350 : k == KIND_SHIP && b->side == SIDE_FOE ? 650 : 960);
  if (target == NONE || (type == SHOT_MISSILE && target == TARGET_ME && !seeker_may())) return;
  int start[3], aim[3];
  start[0] = b->x; start[1] = b->y; start[2] = b->z+p->centre+M(2);
  struct Target* q = &g_target[target];
  int slow = b->side == SIDE_FOE && type != SHOT_MISSILE;
  int time = shot_lead(start,NULL,slow ? PER_BEAT(18000) : PER_BEAT(26000),target,aim);
  if (!time) return;
  if (slow){
    /* Under-lead crossing shots. The closer a pilot flies to a direct
     * attack, the less this error changes the bearing. */
    int lag = type == SHOT_FLAK ? 24-time/9 : -time/4;
    aim[0] += q->vx*lag;
    aim[1] += q->vy*lag;
    aim[2] += q->vz*lag;
    /* A short barrel scatters the rounds across the target lane. Keep
     * the offset transverse so an attack along the shot still has gaps. */
    if (k == KIND_TANK || k == KIND_TRAIN){
      int drift = ((p->age/UNITS+3*b->owner)%7-3)*(k == KIND_TRAIN ? 14 : 10);
      int bearing = fx_atan2(aim[1]-b->y,aim[0]-b->x);
      aim[0] -= BYDIR(M(drift),fx_sin(bearing));
      aim[1] += BYDIR(M(drift),fx_cos(bearing));
    }
    time = fx_max(1,fx_hypot3(aim[0]-start[0],aim[1]-start[1],aim[2]-start[2])/M(3));
    if (type == SHOT_FLAK){
      aim[0] -= b->vx*24;
      aim[1] -= b->vy*24;
    }
  }
  int dx = aim[0]-start[0], dy = aim[1]-start[1], dz = aim[2]-start[2];
  p->gun = fx_atan2(dy,dx);
  p->pitch = fx_atan2(dz,fx_near_hypot(dx,dy));
  int vz = dz/time;
  if (type == SHOT_SHELL) vz += SHOT_GRAVITY*(time+1)/2;
  if (type == SHOT_FLAK){
    if (dz < M(2)) return;
    p->charge = 24;
    p->salvo[0] = dx/time;
    p->salvo[1] = dy/time;
    p->salvo[2] = vz;
    p->fuse = aim[2];
    spark_burst(b->x,b->y,start[2],PER_BEAT(420),12,24,540,0xFFF,SPARK_LIGHT);
    return;
  }
  /* The broadside walks across the projected line, giving a moving
   * pilot a chance to evade between the leading and trailing shells. */
  if (k == KIND_SHIP && b->side == SIDE_FOE){
    int spread = ((p->age/UNITS+b->owner)%5-2)*9;
    vz += M(spread)/time;
  }
  int at = type == SHOT_MISSILE ? target : NONE;
  if (shot_new(type,p->slot,b->x,b->y,start[2],dx/time,dy/time,vz,at) == NONE) return;
  p->flash = 11;
  p->reload = type == SHOT_MISSILE ? 330 : k == KIND_SHIP ? (b->side == SIDE_US ? 68 : 214) : k == KIND_TANK ? 155 : 108;
  spark_burst(b->x,b->y,start[2],PER_BEAT(1600),6,15,270,0x9DF,SPARK_LIGHT);
}

/* Keep the event and target intact for the beat that reported the loss.
 * A zero-hull wreck cannot be aimed at while it tumbles out of sight. */
void ground_beat(void){
  for (int i = 0; i < UNITS; ++i){
    struct Unit* p = &units[i];
    if (!p->kind) continue;
    /* Checkpoint omissions have no death event, blast or wreck. Never
     * move or free the target that took a withdrawn vehicle's place. */
    if (!attached(i)){
      p->kind = 0;
      p->slot = NONE;
      continue;
    }
    struct Target* b = &g_target[p->slot];
    ++p->age;
    if (b->hull) drive(p,b);
    if (p->kind == KIND_TRAIN && p->camp == CAMP_RAIL){
      int covered = fx_abs(b->x-M(2050)) < M(104) && fx_abs(b->y-M(1640)) < M(16) && me.bird.z > M(242);
      if (covered) b->bits |= TARGET_HIDDEN | TARGET_CLOSED;
      else b->bits &= ~(TARGET_HIDDEN | TARGET_CLOSED);
    }
    if (b->hull){
      engage(p,b);
      continue;
    }
    if (p->drift_x | p->drift_y){
      adrift(p,b);
      if (++p->fall < ADRIFT_BEATS) continue;
      target_gone(p->slot);
      p->kind = 0;
      p->slot = NONE;
      continue;
    }
    if (!p->fall){
      int size = p->kind == KIND_SHIP ? BLAST_LARGE : BLAST_MEDIUM;
      fx_burst(size | (b->side == SIDE_FOE ? BLAST_THORN : 0),b->x,b->y,b->z,b->vx,b->vy,0);
      if (p->kind == KIND_TRAIN && p->variant == 2)
        shot_blast(b->x,b->y,b->z,M(74),45,TARGET_ME,HOW_BOMB);
    }
    if (!p->fall) spark_burst(b->x,b->y,b->z,PER_BEAT(1200),16,46,230,0x6BF,SPARK_LIGHT);
    p->bank += p->toss ? 870 : 265;
    p->floor += p->toss ? (28-p->fall)*CM(7) : -CM(26);
    if (++p->fall >= ROLL_BEATS_GROUND){
      target_gone(p->slot);
      p->kind = 0;
      p->slot = NONE;
    }
  }
}

/* Every member shares its side's enamel. Hits flash white for only a few beats. */
static struct FigureDraw* model(struct Frame* f, struct Unit* p, int fig, int act, int x, int y, int z, int yaw){
  struct Target* b = &g_target[p->slot];
  int step = p->age/6;
  struct FigureDraw* d = figure_add(f,fig,figure_wave(fig,act,step),x,y,z);
  d->pose2 = (short)figure_wave(fig,act,step+1);
  d->mix = (short)(p->age%6*42);
  d->paint = b->side == SIDE_US ? 0xFA4 : 0xA39;
  if (b->flash || p->charge){ d->look = LOOK_TINTED; d->tint = 0xFFF; d->much = 210; }
  figure_turn(d,yaw,0,p->bank);
  return d;
}

/* Thick transverse beams leave clear air beneath the gallery. Trestles
 * have a deck at axle height. A broken span falls with its target. */
static void span(struct Frame* f, int x, int y, int z, int roof){
  int a[3], b[3];
  int r = roof ? M(108) : M(60);
  a[0] = x-r; b[0] = x+r;
  a[2] = b[2] = z;
  for (int j = -1; j <= 1; ++j){
    a[1] = b[1] = y+j*M(roof ? 13 : 7);
    int width = roof ? 1950 : 1030;
    stroke_add(f,a,b,width,width,j ? 0x357 : 0x899,STROKE_LIT);
  }
  for (int j = -2; j <= 2; ++j){
    a[0] = b[0] = x+j*(r/2);
    for (int side = -1; side <= 1; side += 2){
      a[1] = b[1] = y+side*M(roof ? 18 : 9);
      a[2] = z;
      b[2] = land_ground(a[0],a[1]);
      stroke_add(f,a,b,630,790,0x246,STROKE_LIT);
    }
  }
}

/* Separate rings let the turrets keep tracking through a bend. */
static void turret(struct Frame* f, struct Unit* p, struct Target* b, int fig, int ahead, int rise){
  int x = b->x+BYDIR(ahead,fx_cos(p->yaw)), y = b->y+BYDIR(ahead,fx_sin(p->yaw));
  int z = p->floor+rise;
  int fire = p->flash > 0;
  struct FigureDraw* d = model(f,p,fig,fig == FIG_FLAK_GUN ? !fire : fire,x,y,z,p->gun);
  figure_turn(d,p->gun,p->dry ? DEGREES(65) : fx_clamp(p->pitch,0,DEGREES(68)),p->bank);
  d->lamps = fire;
}

/* The head of a lamp tracks the same contact that cues the anti-aircraft guns. */
static void beam(struct Frame* f, struct Unit* p, struct Target* b){
  int x = b->x + BYDIR(M(430),fx_cos(p->gun)), y = b->y + BYDIR(M(430),fx_sin(p->gun));
  if (p->alert) sky_searchlight(f,b->x,b->y,b->z,me.bird.x,me.bird.y,me.bird.z);
  else sky_searchlight(f,b->x,b->y,b->z,x,y,b->z+M(126));
}

/* Draw an intact hull or its rolling wreck. The inert ship pose already
 * lists to port. Leave the turrets pointing up once it is aground. */
static void vehicle(struct Frame* f, struct Unit* p, struct Target* b){
  int k = p->kind, fig = NONE, act = 0;
  if (k == KIND_BRIDGE){
    span(f,b->x,b->y,p->floor,0);
    return;
  }
  if (k == KIND_TANK) fig = FIG_TANK;
  if (k == KIND_TRUCK) fig = FIG_TRUCK;
  if (k == KIND_FLAK) fig = FIG_FLAK;
  if (k == KIND_DISH) fig = FIG_DISH;
  if (k == KIND_SITE){ fig = FIG_SITE; act = p->flash > 0; }
  if (k == KIND_BUNKER) fig = FIG_TURRET;
  if (k == KIND_LIGHT){
    if (!p->fall) beam(f,p,b);
    fig = FIG_LIGHT;
  }
  if (k == KIND_DEPOT) fig = FIG_DEPOT;
  if (k == KIND_DEPOT && p->variant == 1) fig = FIG_HANGAR;
  if (k == KIND_DEPOT && p->variant == 2) fig = FIG_RADIO_MAST;
  if (k == KIND_TRAIN) fig = FIG_ENGINE+fx_clamp(p->variant,0,3);
  if (k == KIND_SHIP){ fig = FIG_SHIP_A+p->variant; act = p->dry; }
  if (fig == NONE) return;
  if (k == KIND_TANK || k == KIND_TRUCK || k == KIND_TRAIN) act = !b->vx && !b->vy;
  int yaw = k == KIND_BUNKER || k == KIND_LIGHT ? p->gun : p->yaw;
  struct FigureDraw* d = model(f,p,fig,act,b->x,b->y,p->floor,yaw);
  if (k == KIND_DISH) d->lamps = 1;
  if (k == KIND_TANK || k == KIND_TRUCK || k == KIND_TRAIN) d->lamps = 3;
  if (p->fall) return;
  if (k == KIND_TANK) turret(f,p,b,FIG_TANK_TOWER,CM(40),CM(450));
  if (k == KIND_FLAK) turret(f,p,b,FIG_FLAK_GUN,0,M(5));
  if (k == KIND_TRAIN && p->variant == 1) turret(f,p,b,FIG_TURRET,0,CM(860));
  if (k == KIND_SHIP){
    if (!p->variant) turret(f,p,b,FIG_TURRET,M(18),CM(860));
    else if (p->variant == 1){
      if (p->mounts & 2) turret(f,p,b,FIG_TURRET,M(46),CM(1120));
      if (p->mounts & 1) turret(f,p,b,FIG_TURRET,-M(46),CM(1060));
    } else {
      if (p->mounts & 1) turret(f,p,b,FIG_TURRET,M(76),CM(1450));
      if (p->mounts & 2) turret(f,p,b,FIG_TURRET,M(46),CM(1920));
      if (p->mounts & 4) turret(f,p,b,FIG_TURRET,-M(68),CM(1380));
    }
  }
}

/* Omit units entirely behind the eye and beyond the visible battle. */
void ground_draw(struct Frame* f){
  if (rail_live && in_sight(f,M(2050),M(1640),M(246),M(132),NULL)) span(f,M(2050),M(1640),M(248),1);
  for (int i = 0; i < UNITS; ++i){
    struct Unit* p = &units[i];
    if (!p->kind || !attached(i)) continue;
    struct Target* b = &g_target[p->slot];
    int far;
    if (in_sight(f,b->x,b->y,p->floor,b->reach,&far) && far < M(2100)) vehicle(f,p,b);
  }
}
