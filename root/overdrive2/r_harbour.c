/* At the harbour two spreaders work opposite shifts. Their actual
 * clearance drives the barriers, so a flash can call the hook back
 * without ever dropping a load on a car. Dock time also moves the
 * ferry and the freight train, independently of the camera. */
#include "../crt/string.h"
#include "region.h"
#include "night.h"
#include "figures.h"

static int bridge_edge, flight_edge, rails_edge, quay_edge, quay_start;
static int mole, keel, landing, hoist, deck, alley;
static int ride, initial_yaw, old_view, returning, shift, sweep, on_mole, first_flash;
static int elapsed, horn, points, siding, lost, wall, white;
static int lift[2], called[2], anchor[2];
static char* hooks[2] = {"lift0", "lift1"};

/* Lay the two loads down in opposite phases each time the port opens. */
void harbour_open(void){
  /* The first view of a loaded train can request every wagon at
   * once. Warm these figures before the clock starts on the quay. */
  figure_file(FIG_HAUL);
  figure_file(FIG_TRAILER_BOX);
  figure_file(FIG_TRAILER_FLAT);
  figure_file(FIG_TRAILER_TANK);
  figure_file(FIG_TRAILER_RAMP);
  figure_file(FIG_CONTAINER);
  bridge_edge = region_edge("Bridge");
  flight_edge = region_edge("Flight");
  rails_edge = region_edge("Rails");
  quay_edge = region_edge("Quay.6");
  quay_start = region_edge("Quay.5");
  mole = region_edge("Keel.0");
  keel = region_edge("Keel.1");
  landing = region_edge("Keel.2");
  hoist = region_edge("Hoist");
  deck = region_edge("Deck");
  alley = region_edge("Mesh");
  ride = returning = on_mole = first_flash = 0;
  shift = thing_open("people.harbour") ? 140 : 0;
  sweep = thing_open("beacon") ? 120 : 0;
  elapsed = horn = points = siding = lost = wall = white = 0;
  for (int i = 0; i < 2; ++i){
    anchor[i] = region_thing(hooks[i]);
    lift[i] = i * M(18);
    called[i] = 0;
    thing_tell(hooks[i], i);
  }
  thing_tell("freight_wall", (st.rivals >> RIVAL_HAUL) & 1);
}

/* Allow time to recognise a closing crossing from either side. */
static void crane_beat(int i){
  if (anchor[i] < 0) return;
  struct Thing* t = &g_region.things[anchor[i]];
  int range = t->edge == me.car.at.edge ? fx_abs(me.car.at.along - FROM_UNITS(t->along)) : ROAD_FAR;
  if (range < M(140) && me.flash == 26){
    called[i] = 320;
    audio_effect(SFX_CRANE_CLANK, 210);
  }
  if (called[i]) called[i]--;
  int going = (elapsed + i * 300) % 600 >= 300 || called[i];
  if (!going && range < M(50) && lift[i] >= M(3)) return;
  lift[i] = fx_toward(lift[i], going ? M(18) : 0, CM(15));
  thing_tell(hooks[i], lift[i] >= M(3));
}

/* The two runways leave an open slot. A lateral jump clears it, as
 * does staying on either rail. The high gap has a lip at either end. */
static void crossings(struct Car* c){
  int s = c->at.along;
  int x = c->at.across;
  int open = fx_abs(x) < CM(70) || (s < M(445) && x > 0) || (s >= M(580) && x < 0);
  if (c->at.edge == rails_edge && s > M(388) && s < M(644) &&
      open && !c->shunt && !c->air && !c->fall){
    if (++lost > 9){
      c->fall = 1;
      int back = fx_cos(c->course) < 0;
      me.safe = c->at;
      me.safe.along = back ? M(688) : M(344);
      me.safe.across = back ? M(2) : -M(2);
    }
  } else lost = 0;
  /* The launch begins on the first unsupported sample. On the last
   * supported sample the magnets would pull us straight down again. */
  if (c->at.edge == flight_edge && c->wing && c->air == 1 && !c->fall &&
      c->lie.sample->ground == GROUND_NOTHING && c->v > SPEED(31)){
    c->climb = SPEED(14);
  }
}

/* A passing train takes the siding if signalled from the approach. */
static int train_x(void){
  return M(844) - elapsed % 2520 * SPEED(24);
}

/* A half turn of the winch eases both the rise and the landings.
 * Return a fraction in 2.14, also used to swing the eye in time. */
static int ease(int t, int span){
  return (DIR_ONE - fx_cos(fx_clamp(t,0,span)*ANGLE_HALF/span))/2;
}

/* Only the disc spans the gap between the quay and the ship. Its road
 * supplies the visibility lists, while the winch sets the height. */
static void trolley(struct Car* c){
  if (ride){
    ++ride;
    int travel = ease(ride-77,310);
    int rise = ease(ride-13,164);
    int down = ease(ride-330,150);
    c->at.along = BYDIR(M(338),travel);
    c->at.over = BYDIR(M(104),rise)-BYDIR(M(58)-CM(20),down);
    c->at.yaw = c->course = BYDIR(initial_yaw,DIR_ONE-ease(ride-35,245));
    road_lie(&c->lie,&c->at);
    if (ride >= 480){
      car_place(c,deck,M(8),0,0);
      me.safe = c->at;
      me.view = old_view;
      me.scene = ride = 0;
      returning = 300;
      audio_effect(SFX_MAGNET_DROP,245);
      thing_tell("trolley",1);
      g_keep = 1;
    } else if (!(ride & 7)) audio_hum(HUM_CRANE,230);
    return;
  }
  if (returning) --returning;
  if (c->at.edge == mole && c->at.across >= M(4) && fx_abs(c->at.along-M(89)) < M(3)
      && hoist >= 0 && deck >= 0 && !returning && c->magnets && !c->air && !c->fall
      && !me.scene && !me.dark && !rival_duel()){
    old_view = me.view;
    me.view = CAMERA_BEHIND;
    me.flash = me.old = 0;
    me.scene = 2;
    ride = 1;
    /* The hoist heads west, a quarter turn right of the mole. */
    initial_yaw = fx_turn(ANGLE_QUARTER,c->at.yaw);
    car_place(c,hoist,0,0,0);
    c->at.yaw = c->course = initial_yaw;
    audio_effect(SFX_MAGNET_GRAB,245);
  }
  /* Drop from the lip onto Keel with the speed and steering we had
   * on the ramp. No junction below can take us back onto the ship. */
  if (c->at.edge == deck && c->at.along > edge_length(deck)-M(2)){
    c->at.edge = landing;
    c->at.along = edge_length(landing)-M(45)+c->at.along-edge_length(deck);
    c->at.over = CM(480);
    c->air = 1;
    road_lie(&c->lie,&c->at);
  }
}

/* The greeting is the ship's. The first flash can come at any time
 * along the mole, and the second must follow before the echo dies. */
static void dockside(struct Car* c){
  int here = (c->at.edge == mole && c->at.along > M(165)) || c->at.edge == keel;
  if (here && !on_mole && !rival_duel()){
    audio_effect(SFX_SHIP_HELLO,225);
    first_flash = 0;
  }
  on_mole = here;
  if (first_flash) --first_flash;
  if (here && !sweep && me.flash == 26){
    if (first_flash){
      audio_effect(SFX_SHIP_ANSWER,224);
      sweep = 1;
    } else first_flash = 360;
  }
  if (sweep && sweep < 120 && ++sweep == 120){
    thing_tell("beacon",1);
    g_keep = 1;
  }
  if (!shift && thing_open("people.harbour")){
    shift = 1;
    g_keep = 1;
    audio_effect(SFX_SWITCH,236);
  }
  if (shift && shift < 140){
    ++shift;
    if (shift == 8) audio_effect(SFX_TUBES,228);
    if (shift == 72) audio_effect(SFX_LAUGH_FAR,175);
  }
}

/* The wall is already out of the road on subsequent visits. */
void harbour_beat(void){
  struct Car* c = &me.car;
  elapsed++;
  trolley(c);
  dockside(c);
  crossings(c);
  /* A welding arc on the downhill truss spits in short bursts. */
  if (c->at.edge == bridge_edge && fx_abs(c->at.along - M(755)) < M(180) &&
      (elapsed % 53) < 38){
    int phase = (elapsed & 65535) * 1781;
    spark_new(M(-275),M(-152),M(57),BYDIR(CM(12),fx_sin(phase)),
              -CM(7) + BYDIR(CM(5),fx_cos(phase)),CM(6),26,9,0x7DF,SPARK_LIGHT);
  }
  for (int i = 0; i < 2; ++i) crane_beat(i);
  if (!ride && (g_beats & 3) == 0){
    int best = M(220);
    for (int i = 0; i < 2; ++i){
      if (anchor[i] < 0) continue;
      struct Thing* t = &g_region.things[anchor[i]];
      int d = fx_near_hypot(c->lie.x - FROM_UNITS(t->x), c->lie.y - FROM_UNITS(t->y));
      if (d < best) best = d;
    }
    audio_hum(HUM_CRANE, best < M(220) ? fx_clamp(190 - best * 190 / M(220), 0, 190) : 0);
  }
  if (g_beats % 16 == 0 && night_hour() == HOUR_DAY){
    int open = c->lie.sample->room != ROOM_TUNNEL && c->lie.sample->room != ROOM_HALL ? 1 : 0;
    audio_hum(HUM_GULLS, open * 85);
    audio_hum(HUM_CHILDREN, open * (c->v < SPEED(30) ? 75 : 25));
    audio_hum(HUM_WIND_DAY, open * 70);
  }
  if (horn) horn--;
  if (!horn && c->at.edge == bridge_edge && c->at.along < M(620) &&
      (me.flash == 26 || elapsed == 160)){
    audio_effect(SFX_SHIP_HORN, 230);
    horn = 120;
  }
  if (points) points--;
  if (me.flash == 26 && (c->at.edge == quay_start || c->at.edge == quay_edge)){
    points = 1800;
    audio_effect(SFX_CRANE_CLANK, 180);
  }
  siding = fx_toward(siding,points ? M(7) : 0,CM(8));
  if (c->at.edge == quay_edge && !rival_duel()){
    int ahead = c->lie.x - train_x();
    if (ahead > -M(7) && ahead < M(49) && fx_abs(c->lie.y - M(606) - siding) < CM(240)){
      c->push = -CM(42);
      if (fx_abs(c->v - SPEED(24)) > SPEED(13)) me_hurt();
    }
  }
  if (!thing_open("screen_box") && film_runs() == 3 && film_how_far() > 246){
    thing_tell("screen_box", 1);
    white = 180;
    audio_effect(SFX_CRANE_CLANK, 180);
  }
  if (white) white--;
  if (g_rival.who == RIVAL_HAUL && g_rival.phase == PHASE_BEATEN && g_rival.beats == 1 && st.stage < 9){
    st.lamps = fx_min(st.lamps + 1, LAMPS_MOST);
    me_mend();
    g_keep = 1;
    thing_tell("freight_wall", 1);
    /* The tractor waits at the turn-off until its shove can be seen. */
    wall = -1;
  }
  if (wall == -1 && fx_near_hypot(c->lie.x-M(1338),c->lie.y-M(475)) < M(175)){
    wall = 174;
    audio_effect(SFX_HORN_HAUL,210);
  }
  if (wall > 0) wall--;
}

/* Fixed world axes suit the long straight wharf and the cross-channel
 * ferry. Rotation is clockwise from east in the horizontal plane. */
static void cargo(struct Frame* f, int fig, int x, int y, int z, int turn, int size, int paint){
  int far = fx_near_hypot(x-f->scene.cam.x,y-f->scene.cam.y);
  if (far > M(390) || !in_sight(f,x,y,far) || f->figures >= DRAWN_FIGURES) return;
  struct FigureDraw* d = &f->figure[f->figures++];
  memset(d,0,sizeof *d);
  d->fig = (short)fig;
  d->x = x;
  d->y = y;
  d->z = z;
  d->ahead[0] = (short)fx_cos(turn);
  d->ahead[1] = (short)-fx_sin(turn);
  d->right[0] = d->ahead[1];
  d->right[1] = (short)-d->ahead[0];
  d->up[2] = DIR_ONE;
  d->scale = (short)size;
  d->paint = (short)paint;
  d->shine = 110;
  light_of_hour(&d->light,180);
  d->lamps = 0xFFFFFFFF;
}

/* Lamps and cables descend with the hook, even if it stops midway. */
static void crane_draw(struct Frame* f, int i){
  if (anchor[i] < 0) return;
  struct Thing* t = &g_region.things[anchor[i]];
  int x = FROM_UNITS(t->x);
  int y = FROM_UNITS(t->y);
  if (fx_near_hypot(x-f->scene.cam.x,y-f->scene.cam.y) > M(310)) return;
  int z = FROM_UNITS(t->z) + lift[i];
  cargo(f,FIG_CONTAINER,x,y,z,ANGLE_QUARTER,500,i ? 0x384 : 0x24B);
  cargo(f,FIG_CRANE_HOOK,x,y,z + M(5),0,360,-1);
  for (int side = -1; side <= 1; side += 2){
    int a[3], b[3];
    a[0] = b[0] = x;
    a[1] = b[1] = y + side*M(4);
    a[2] = z + M(5);
    b[2] = M(40);
    stroke_add(f,a,b,28,0x235);
    glow_add(f,x,a[1],z + M(3),g_ticks & 8 ? 170 : 95,called[i] ? 0xAF3 : 0x15F,GLOW_ROUND,1);
  }
}

/* The two hoists above the descending deck move out of phase.
 * The ropes follow the trolley, with a little pendulum lag below. */
static void crossing_load(struct Frame* f, int x, int y, int z, int phase, int colour){
  if (fx_near_hypot(x-f->scene.cam.x,y-f->scene.cam.y) > M(225)) return;
  int head = y + BYDIR(M(5),fx_sin(phase));
  int load = head - BYDIR(M(2),fx_cos(phase));
  int base = z + M(8) + BYDIR(M(2),fx_sin(phase*2));
  cargo(f,FIG_CONTAINER,x,load,base,ANGLE_QUARTER,440,colour);
  for (int side = -1; side <= 1; side += 2){
    int a[3], b[3];
    a[0] = b[0] = x;
    a[1] = load + M(4)*side;
    b[1] = head + M(4)*side;
    a[2] = base + M(4);
    b[2] = z + M(21);
    stroke_add(f,a,b,24,0x234);
    glow_add(f,x,a[1],base,96,0x27F,GLOW_ROUND,1);
  }
}

/* From this height the small quay bulbs merge to pinpoints. Pick out
 * the main wharf and two sides of the ship, beyond the near road mesh. */
static void shoreline(struct Frame* f, int x, int y, int z, int dx, int dy, int count, int size, int colour){
  for (int i = 0; i < count; ++i){
    glow_add(f,M(x),M(y),M(z),size,colour,GLOW_ROUND,0);
    x += dx;
    y += dy;
  }
}

/* Swing out to the seaward side and look inland as the car crosses
 * the water. The last quarter turn lines up with the road on the ship. */
static void from_above(struct Frame* f){
  struct Camera* a = &f->scene.cam;
  struct Lie* l = &me.car.lie;
  int high = ease(ride,150)-ease(ride-335,145);
  int angle = -ANGLE_QUARTER+3*ease(ride,480);
  int pitch = DEGREES(10)+BYDIR(DEGREES(32),high);
  int radius = M(6)+BYDIR(M(8),high);
  int x = fx_cos(angle), y = fx_sin(angle);
  int down = fx_sin(pitch), forward = fx_cos(pitch);
  a->right[0] = (short)y;
  a->right[1] = (short)-x;
  a->right[2] = 0;
  a->ahead[0] = (short)(x*forward >> 14);
  a->ahead[1] = (short)(y*forward >> 14);
  a->ahead[2] = (short)-down;
  a->up[0] = (short)(x*down >> 14);
  a->up[1] = (short)(y*down >> 14);
  a->up[2] = (short)forward;
  a->x = l->x-BYDIR(radius,a->ahead[0]);
  a->y = l->y-BYDIR(radius,a->ahead[1]);
  a->z = l->z+CM(155)+BYDIR(radius,down);
  a->focal = (short)(FOCAL-BYDIR(37,high));
  f->scene.hour.haze_near += BYDIR(70,high);
  f->scene.hour.haze_far += BYDIR(328,high);
  int size = BYDIR(1120,high);
  if (size > 32){
    shoreline(f,0,106,14,0,16,25,size,0x28F);
    shoreline(f,120,0,14,21,0,30,size*2,0x28F);
    shoreline(f,120,600,14,21,0,30,size*2,0x28F);
    shoreline(f,840,106,14,0,28,15,size*3,0x8DF);
    shoreline(f,-335,164,34,-14,0,22,size,0xEB4);
    shoreline(f,-335,396,34,-14,0,22,size,0xEB4);
    shoreline(f,-645,425,12,19,0,24,size,0x3AF);
    shoreline(f,-635,145,9,19,0,21,size,0x3AF);
  }
}

/* On release the empty hook climbs first, then comes home over the water. */
static void disc(struct Frame* f){
  int x = M(-20)-BYDIR(M(338),ease(returning-70,180));
  int y = M(239);
  int z = M(10)+BYDIR(M(103),ease(returning,70))-BYDIR(M(57),ease(returning-250,50));
  if (ride){
    struct Lie* l = &me.car.lie;
    x = l->x;
    y = l->y;
    z = l->z+CM(134)+BYDIR(CM(66),DIR_ONE-ease(ride,12));
  }
  if (fx_near_hypot(x-f->scene.cam.x,y-f->scene.cam.y) > M(225)) return;
  int n = f->figures;
  cargo(f,FIG_MAGNET,x,y,z,0,256,-1);
  if (n < f->figures)
    f->figure[n].pose = (short)figure_wave(FIG_MAGNET,ride ? MAGNET_HOLD : MAGNET_SWAY,elapsed/6);
  int a[3], b[3];
  a[0] = b[0] = x;
  a[1] = b[1] = y;
  a[2] = z+CM(230);
  b[2] = ride ? z+M(10) : M(145);
  stroke_add(f,a,b,3,0x235);
  int turn = (elapsed & 65535)*930;
  glow_add(f,x+BYDIR(M(1),fx_cos(turn)),y+BYDIR(M(1),fx_sin(turn)),z+CM(64),
           140+BYDIR(70,fx_cos(turn)),0x3DF,GLOW_ROUND,1);
}

/* The narrow beam rolls across the plates of the hull, overshoots,
 * then picks out the shelf at the water's edge. */
static void searchlight(struct Frame* f){
  if (!sweep || fx_abs(f->scene.cam.x+M(341)) > M(300) || fx_abs(f->scene.cam.y-M(151)) > M(240)) return;
  int a[3], b[3];
  a[0] = M(-370);
  a[1] = M(231);
  a[2] = M(55);
  b[0] = M(-468)+BYDIR(M(214),ease(sweep,79))-BYDIR(M(40),ease(sweep-79,41));
  b[1] = M(163)-BYDIR(M(12),ease(sweep-44,70));
  b[2] = M(24)-BYDIR(M(16),ease(sweep,119));
  stroke_add(f,a,b,65,0x998);
  glow_add(f,a[0],a[1],a[2],268,0xBFF,GLOW_ROUND,0);
  glow_add(f,b[0],b[1],b[2],360,0xCFF,GLOW_ROUND,1);
}

/* The glass is almost edge-on from the road. Put a narrow line of
 * light beneath each housing, bright enough to see round the corner. */
static void tubes(struct Frame* f){
  struct Spot s;
  struct Lie l;
  int a[3], b[3];
  s.edge = alley;
  s.yaw = s.across = 0;
  s.over = M(5);
  for (int i = 0; i < 12; ++i){
    int age = shift-8-i*10;
    int lit = age >= 0 && age != 3 && age != 5;
    f->scene.style[30+i] = lit ? 16 : 0;
    if (!lit || alley < 0 || fx_abs(f->scene.cam.x-M(445)) > M(230) ||
        fx_abs(f->scene.cam.y-M(775)) > M(230)) continue;
    s.along = M(13+20*i);
    road_lie(&l,&s);
    a[0] = l.x-BYDIR(CM(350),l.right[0]);
    b[0] = l.x+BYDIR(CM(350),l.right[0]);
    a[1] = l.y-BYDIR(CM(350),l.right[1]);
    b[1] = l.y+BYDIR(CM(350),l.right[1]);
    a[2] = b[2] = l.z;
    stroke_add(f,a,b,55,0xE93);
  }
}

/* A long row of cabin windows sweeps underneath the inverted road. */
void harbour_draw(struct Frame* f){
  if (ride) from_above(f);
  disc(f);
  searchlight(f);
  tubes(f);
  int y = M(-287) + elapsed % 3000 * SPEED(13);
  crossing_load(f,M(-338),M(-160),M(60),(elapsed & 65535)*151,0x26D);
  crossing_load(f,M(-158),M(-157),M(38),(elapsed & 65535)*173+ANGLE_HALF,0xB82);
  if ((elapsed % 53) < 38 && fx_abs(f->scene.cam.x-M(-275)) < M(175))
    glow_add(f,M(-275),M(-152),M(57),elapsed & 2 ? 240 : 130,0xFDB,GLOW_ROUND,1);
  cargo(f,FIG_FERRY,M(-581),y,0,-ANGLE_QUARTER,1500,-1);
  for (int i = 0; i < 2; ++i) crane_draw(f,i);
  cargo(f,FIG_FERRY,M(-680),M(738),0,DEGREES(17),1080,0x279);
  if (!rival_duel()){
    if (fx_near_hypot(f->scene.cam.x-M(703),f->scene.cam.y-M(619)) < M(220))
      glow_add(f,M(704),M(617),M(17),220,points ? 0x5E4 : 0x14F,GLOW_ROUND,1);
    for (int j = 0; j < 4; ++j)
      cargo(f,j ? FIG_COACH : FIG_LOCO,train_x()+M(14*j),M(606)+siding,M(8),ANGLE_HALF,256,-1);
  }
  if (white){
    int z = M(24) + (180-white)*CM(7);
    cargo(f,FIG_CONTAINER,M(9),M(35),z,0,508,0xEEE);
    cargo(f,FIG_CRANE_HOOK,M(9),M(35),z+M(5),0,300,-1);
  }
  if (wall > 0){
    int x = M(1338) - (174-wall)*CM(5);
    int dy = M(475) + (174-wall)*CM(11);
    cargo(f,FIG_HAUL,x+M(4),dy-M(9),M(14),DEGREES(-113),256,-1);
    cargo(f,FIG_CONTAINER,x,dy,M(14),DEGREES(-23),512,0x249);
  }
}
