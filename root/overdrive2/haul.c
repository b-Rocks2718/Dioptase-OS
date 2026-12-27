/* Ines goes steadily round the quay. Work forward along her train as
 * the tail link goes slack under braking. The player can take either
 * side. After the last drawbar goes, the tractor can turn on a dime. */
#include "rival.h"
#include "traffic.h"
#include "figures.h"

#define PITCH 12                     /* nine-metre boxes and three metres of drawbar */
#define SLACK 60
#define SWING_AT 60                  /* one second from indicator to motion */
#define SIDE_LIGHT 22                /* beats after the blinker, while the load is still straight */
#define REVERSE 1
#define CHARGE 2

static int trailers[5] = {0, FIG_TRAILER_BOX, FIG_TRAILER_TANK, FIG_TRAILER_FLAT, FIG_TRAILER_RAMP};

/* Walk back along the centre line first, so even a skidding tractor
 * cannot leave its last trailer on the wrong arm of a junction. */
static void behind(struct Car* c, struct Rival* r, int metres){
  struct Spot s = r->car.at;
  s.along -= M(metres);
  s.across = 0;
  while (road_cross(&s) > 0);        /* over more than one short road, if need be */
  car_place(c,s.edge,s.along,r->car.at.across,0);
  c->v = r->car.v;
}

/* One loose vehicle at a time. Its resting place and yaw survive
 * until the next release. The tractor's memory resets with the duel. */
static void loose(struct Rival* r, struct Car* c){
  car_place(c,r->memory[0],r->memory[1],r->memory[2],0);
  c->at.yaw = r->memory[3];
  c->v = r->memory[4];
}

/* The old tail coasts to a stop with its nose against the kerb. */
static void coast(struct Rival* r){
  if (!r->memory[5]) return;
  struct Car c;
  loose(r,&c);
  if (c.v){
    int side = r->memory[6];
    c.at.along += c.v;
    c.at.across = fx_toward(c.at.across,side*M(6),CM(8));
    road_cross(&c.at);
    r->memory[0] = c.at.edge;
    r->memory[1] = c.at.along;
    r->memory[2] = c.at.across;
    r->memory[3] = fx_toward(c.at.yaw,side*DEGREES(28),DEGREES(1));
    r->memory[4] = fx_max(c.v - PULL(28),0);
  }
  if (r->hurt < 78){
    int hit = cars_meet(&me.car,&c,M(4));
    if (hit != HIT_SHUNT && hit > SPEED(18)) me_hurt();
  }
}

/* Climb the lowering carrier from its stern. Steel attracts the car
 * to the tank as it rolls over the crown and down the other side. */
static int ride(struct Rival* r, int n, int offset){
  struct Car* c = &me.car;
  if (fx_abs(offset) > M(5) || fx_abs(r->aside) > CM(260) || c->fall) return 0;
  if (n == 4 && fx_abs(r->aside) < CM(155)){
    int h = (offset+M(5))/4;
    if (h >= c->at.over){
      c->at.over = h;
      c->air = 1;
      c->climb = offset > M(3) ? SPEED(10) : 0;
    }
    return 1;
  }
  if (n == 2 && c->magnets){
    int h = CM(335) - fx_mul(r->aside,r->aside)/2;
    c->lean = fx_clamp(r->aside/3,-DEGREES(70),DEGREES(70));
    c->at.over = fx_max(c->at.over,h);
    c->air = 1;
    c->climb = 0;
    return 1;
  }
  return 0;
}

/* The lighter the train, the sooner its brakes bite again. The
 * warning before the gap opens is always a whole second. */
static int tight(int n){
  if (n == 1) return 110;
  if (n == 2) return 124;
  return 170;
}

/* On the middle pair a second pair of lamps keeps flashing red.
 * That coupling is still under tension and throws the car back. */
static int trap(int n, int i){
  return (n == 2 || n == 3) && i == n-1;
}

/* Lights first, then the load swings wide. Keeping away from the
 * sides of the last trailer lets one wait out a missed opening. */
static void load(struct Rival* r, int n){
  int offset = r->gap + M(PITCH*n);
  int side = fx_abs(r->aside);
  if (r->warned == tight(n) && fx_abs(offset) < M(11) && side < M(5)){
    me.car.push = r->aside > 0 ? CM(35) : -CM(35);
    me_hurt();
  }
  if (n == 3 && r->warned >= tight(n) && r->warned < tight(n)+80){
    int back = M(4)+(r->warned-tight(n))*CM(41);
    if (fx_abs(offset+back) < M(2) && side < M(4) && me.car.at.over < CM(60)) me_hurt();
  }
}

/* The driver sees the high beam first. Dodge her pass, then get
 * alongside while the reversing light is still white. */
static void tractor(struct Rival* r){
  r->speed = rival_keep(-9);
  r->across = 0;
  if (r->gap == ROAD_FAR) return;
  if (r->rest){
    /* A pair of passes before the run-up to the charge. */
    int pass = r->rest > 500 || r->rest < 220;
    r->speed = rival_keep(pass ? -9 : 14);
    r->across = pass ? -M(2) : M(1);
    return;
  }
  if (!r->act){
    r->act = CHARGE;
    r->act_beats = 0;
  }
  r->act_beats++;
  if (r->act == CHARGE){
    if (rival_warn(WARN_RAM,65)){
      r->speed = SPEED(78);
      r->across = fx_clamp(me.car.at.across,-M(5),M(5));
      if (r->act_beats > 160 || r->gap < -M(12)){
        r->act = REVERSE;
        r->act_beats = 0;
      }
    }
  } else {
    r->speed = rival_keep(7);
    if (rival_warn(WARN_REVERSE,65)){
      r->speed = 0;
      if (r->car.v < SPEED(8)) r->car.v = -SPEED(9);
      if (fx_abs(r->gap) < M(9) && fx_abs(r->aside) < M(3) && me.car.shunt){
        rival_lose();
        return;
      }
      if (r->act_beats > 190){
        r->rest = 135;
        r->act = r->warn = 0;
      }
    }
  }
}

/* A loose load can yaw out over the passing lane. The direction
 * indicator leads the swing by a full second. */
static int sweep(struct Rival* r){
  if (r->warn != WARN_LEFT && r->warn != WARN_RIGHT) return 0;
  int swing = fx_clamp(35-fx_abs(r->warned-(SWING_AT+35)),0,35);
  return r->memory[7]*swing*CM(9);
}

/* Only the exposed pipe and tank drawbars carry a work light. The
 * beam reaches into the passing lane, then goes out as the load moves. */
static int side_light(struct Rival* r){
  int n = r->lamps-1;
  return (n == 2 || n == 3) && (r->warn == WARN_LEFT || r->warn == WARN_RIGHT) &&
         r->warned >= SIDE_LIGHT && r->warned < SWING_AT;
}

/* The driver can drop back or leave a clear lane beside the tail. */
static void fishtail(struct Rival* r, int n){
  int t = r->rest % 207;
  if (r->rest <= 30 || t < 31 || t > 182){
    if (r->warn == WARN_LEFT || r->warn == WARN_RIGHT) r->warn = WARN_NONE;
    return;
  }
  if (!r->warn) r->memory[7] = r->aside > 0 ? 1 : -1;
  int side = r->memory[7];
  if (rival_warn(side > 0 ? WARN_RIGHT : WARN_LEFT,SWING_AT) && r->warned >= 78 && r->warned <= 110 &&
      fx_abs(r->gap+M(PITCH*n)) < M(11) && fx_abs(r->aside-sweep(r)) < CM(250) && me.car.at.over < M(2)){
    me.car.push = side*CM(26);
    me_hurt();
  }
}

/* Stay within sight without chasing. A transverse hit on the lit
 * coupling releases the tail before any trailer collisions are tried. */
void haul_beat(struct Rival* r){
  int n = r->lamps-1;
  coast(r);
  if (!n){
    tractor(r);
    return;
  }
  r->speed = fx_clamp(rival_keep(PITCH*n-6),SPEED(32),SPEED(54));
  r->across = 0;
  if (r->gap == ROAD_FAR) return;
  fishtail(r,n);
  int link = r->gap + M(PITCH*n-6);
  if (!r->rest && (r->warn || fx_abs(link) < M(22))){
    if (rival_warn(WARN_DROP,SLACK)){
      r->speed = fx_min(r->speed,SPEED(43));
      if (r->warned < tight(n) && fx_abs(link) < M(9)) rival_key(link, M(5));
      if (r->warned < tight(n) && fx_abs(link) < CM(440) && me.car.shunt &&
          fx_abs(r->aside) < CM(235) && (me.car.shunt > 0) == (r->aside < 0)){
        r->act = n;
        rival_lose();
        return;
      }
      if (trap(n,n-1) && r->warned < tight(n) && fx_abs(link-M(PITCH)) < M(4) &&
          me.car.shunt && fx_abs(r->aside) < CM(250) && (me.car.shunt > 0) == (r->aside < 0)){
        me.car.push = r->aside > 0 ? CM(38) : -CM(38);
        me.car.shunt = 0;
        me_hurt();
      }
      load(r,n);
      if (r->warned >= tight(n)+80){
        r->rest = 185;
        r->warn = 0;
      }
    }
  }
  for (int i = 1; i <= n; ++i){
    int offset = r->gap + M(PITCH*i);
    if (fx_abs(offset) > M(7) || ride(r,i,offset)) continue;
    if (i == 1 && n == 1 && r->warn == WARN_DROP && r->warned >= SLACK &&
        offset < -M(3) && fx_abs(r->aside) < CM(320)){
      me.car.push = r->aside > 0 ? CM(24) : -CM(24);
      if (fx_abs(me.car.v-r->car.v) > SPEED(13)) me_hurt();
    }
    struct Car c;
    behind(&c,r,PITCH*i);
    c.at.across += i == n ? sweep(r) : 0;
    int hit = cars_meet(&me.car,&c,CM(440));
    if (hit > SPEED(19) && hit != HIT_SHUNT) me_hurt();
  }
}

/* Only a coupling releases a trailer. A wall hit stuns the loaded
 * tractor, while the last lamp on the tractor can break normally. */
void haul_hit(struct Rival* r){
  if (r->lamps && !r->act){
    r->lamps++;
    r->hurt = 20;
    return;
  }
  r->rest = r->lamps == 2 || r->lamps == 3 ? 920 : 710;
  if (r->lamps){
    struct Car c;
    behind(&c,r,r->lamps*PITCH);
    r->memory[0] = c.at.edge;
    r->memory[1] = c.at.along;
    r->memory[2] = c.at.across;
    r->memory[3] = 0;
    r->memory[4] = c.v;
    r->memory[5] = trailers[r->lamps];
    r->memory[6] = r->aside > 0 ? 1 : -1;
    audio_effect(SFX_CRANE_CLANK,220);
  }
  r->act = 0;
}

/* A bar draws a hinge, a drawbar or the cylinder rolling astern. */
static void bar(struct Frame* f, struct Car* c, int x, int y, int z, int dx, int dy, int width, int colour){
  int a[3],b[3];
  struct Lie* l = &c->lie;
  a[0] = l->x + BYDIR(M(x),l->ahead[0]) + BYDIR(y,l->right[0]);
  a[1] = l->y + BYDIR(M(x),l->ahead[1]) + BYDIR(y,l->right[1]);
  a[2] = l->z + z;
  for (int i = 0; i < 3; ++i) b[i] = a[i]+BYDIR(dx,l->ahead[i])+BYDIR(dy,l->right[i]);
  stroke_add(f,a,b,width,colour);
}

/* Cull a load between the chase camera and the roof of the car.
 * A translucent shell here would blend almost the entire screen. */
static void trailer_draw(struct Frame* f, struct Car* c, int fig, int lamps){
  int dx = c->lie.x-f->scene.cam.x;
  int dy = c->lie.y-f->scene.cam.y;
  int far = fx_near_hypot(dx,dy);
  if (far > M(250)) return;
  int side = BYDIR(dx,c->lie.right[0])+BYDIR(dy,c->lie.right[1]);
  if (far < M(10) && fx_abs(side) < CM(240)) return;
  if (far > M(10) && !in_sight(f,c->lie.x,c->lie.y,far)) return;
  car_draw(f,c,fig,lamps,-1);
}

/* The drawbar lights up where the car must hit. The high beacon can
 * still be seen when the body of the trailer hides its own lamps. */
void haul_draw(struct Rival* r, struct Frame* f){
  struct Car c;
  int n = r->lamps-1;
  if (!n && r->warn == WARN_REVERSE){
    /* There is no separate reverse lens on this cab. Twin white
     * work lamps flank the hitch when reverse is selected. */
    behind(&c,r,3);
    for (int side = -1; side <= 1; side += 2)
      glow_add(f,c.lie.x+BYDIR(side*CM(120),c.lie.right[0]),
               c.lie.y+BYDIR(side*CM(120),c.lie.right[1]),c.lie.z+M(1),250,0xFFF,GLOW_ROUND,1);
  }
  if (r->memory[5]){
    loose(r,&c);
    int side;
    int gap = road_gap(&me.car.at,&c.at,&side);
    if (gap != ROAD_FAR && fx_abs(gap) < M(130)){
      trailer_draw(f,&c,r->memory[5],15);
      if (r->memory[5] == FIG_TRAILER_FLAT && r->hurt){
        int age = 100-r->hurt;
        for (int j = 0; j < 3; ++j){
          int out = r->memory[6] * (age*CM(4)+j*CM(40));
          bar(f,&c,-4,out,fx_max(CM(27),M(2)-age*CM(6)),M(8),0,100,0x58A);
        }
      }
    }
  }
  for (int i = 1; i <= n; ++i){
    behind(&c,r,PITCH*i);
    if (i == n && (r->warn == WARN_LEFT || r->warn == WARN_RIGHT)){
      c.at.across += sweep(r);
      c.at.yaw = -sweep(r)/18;
      road_lie(&c.lie,&c.at);
      int side = r->memory[7];
      if (side_light(r)){
        int reach = fx_min(36,r->warned-SIDE_LIGHT+8);
        int out = side*(CM(150)+CM(13)*reach);
        bar(f,&c,4,side*CM(150),CM(48),M(2),out-side*CM(150),76,0x18F);
        glow_add(f,c.lie.x+BYDIR(M(6),c.lie.ahead[0])+BYDIR(out,c.lie.right[0]),
                 c.lie.y+BYDIR(M(6),c.lie.ahead[1])+BYDIR(out,c.lie.right[1]),
                 c.lie.z+CM(48),330,0x2CF,GLOW_ROUND,1);
      }
      if (!(r->warned & 8)){
        glow_add(f,c.lie.x+BYDIR(side*M(2),c.lie.right[0]),
                 c.lie.y+BYDIR(side*M(2),c.lie.right[1]),c.lie.z+M(3),230,0x18F,GLOW_ROUND,1);
      }
    }
    int red = trap(n,i) && r->warn == WARN_DROP && r->warned < tight(n);
    int warn = (i == n || red) && r->warn == WARN_DROP;
    int lit = warn && !red && r->warned >= SLACK && r->warned < tight(n);
    int flash = warn && !(r->warned & 8);
    trailer_draw(f,&c,trailers[i],3 | (flash || lit ? 12 : 0) | (lit ? 16 : 0));
    bar(f,&c,4,0,CM(90),M(4),0,46,lit ? 0x3EF : red ? 0x12F : 0x456);
    if (warn){
      struct Car link;
      behind(&link,r,PITCH*i-6);
      if (lit || flash){
        for (int k = -1; k <= 1; k += 2)
          glow_add(f,link.lie.x+BYDIR(k*CM(145),link.lie.right[0]),
                   link.lie.y+BYDIR(k*CM(145),link.lie.right[1]),link.lie.z+CM(155),260,
                   lit ? 0xAFF : 0x15F,GLOW_ROUND,1);
      }
      if (i == 1 && lit){
        for (int j = 1; j <= 5; ++j)
          for (int side = -1; side <= 1; side += 2)
            bar(f,&c,-4,side*CM(130),CM(55*j),-M(1),side*CM(135),80,0x479);
      }
      if (i == 3 && r->warned >= tight(n)){
        behind(&c,r,PITCH*i+4+(r->warned-tight(n))*41/100);
        bar(f,&c,0,-M(4),CM(30),0,M(8),120,0x68B);
      }
    }
  }
}

#ifdef HOST_BUILD
#include "tools/host/bot.h"

/* Give the test driver one look at the start of the flare. Its usual
 * reaction delay and its chance of overlooking that light apply. */
int haul_flare(struct Rival* r){
  return side_light(r) && r->warned == SIDE_LIGHT;
}

/* A driver judges the distance to the last coupling and waits on
 * its outside. Only the delayed lamp report calls for a shunt. */
void haul_bot(struct Input* in, int believed, int believed_for){
  struct Rival* r = &g_rival;
  struct Car* c = &me.car;
  struct Drive d;
  int n = r->lamps-1;
  int link = n ? n*PITCH-6 : believed == WARN_REVERSE ? 7 : -9;
  if (!n && !believed) link = fx_clamp(-r->gap/M(1),-12,16);
  int gap = r->gap + M(link);
  int speed = fx_clamp(r->car.v-gap/26,SPEED(15),SPEED(68));
  int most = drive_most(c,PULL(44))*g_bot.pace/100;
  int across = rival_way(c,believed == WARN_RIGHT ? M(7) : r->car.at.across+CM(360));
  drive_follow(c,&d,across,fx_min(speed,most));
  if (d.gas) in->held |= IN_GAS;
  if (d.brake) in->held |= IN_BRAKE;
  in->turn = d.steer ? d.steer : 1;
  if ((believed == WARN_DROP || believed == WARN_REVERSE) && believed_for >= SLACK &&
      fx_abs(gap) < M(4) && !c->shunt_wait && r->aside > M(2)) in->pressed |= IN_SHUNT_L;
}
#endif
