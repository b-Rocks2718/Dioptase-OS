/* The motorway at low tide. On the surface a skirt carries a fast car.
 * Once the wheels cut the water the car belongs to the lower road, even
 * while its headlights are still in air. Road coordinates are unchanged.
 */
#include "region.h"
#include "night.h"
#include "radio.h"
#include "figures.h"

static int sea_start;
static int deep_start;
static int span;
static int reef;
static int depth;
static int mill;
static int lamp;
static int gates[2];
static int swell;
static int beam;
static int approach[5];
static int crossing[6];
static int sunken[7];
static int afloat;
static int rings, salute, riding;
static int burning, called, remembered;
static int wash;
#define OLD_WINDOWS 20 /* Village signs and spills in tide.py. */

/* A flash has only a horizontal range in things_flash. Remove the
 * anchored boat while submerged so the keeper can answer alone. On
 * leaving the duel, wait for the moving boat to sail out of sight. */
static void anchorage(void){
  int here = (st.rivals >> RIVAL_SAL & 1) && g_rival.who != RIVAL_SAL && !depth;
  if (here == afloat) return;
  afloat = here;
  thing_tell("sal.anchor", here);
}

/* The two runs of edges are adjacent and have identical cuts in tide.py. */
void tide_open(void){
  sea_start = region_edge("Sea.0");
  deep_start = region_edge("Deep.0");
  span = region_edge("Span");
  reef = region_edge("Reef");
  mill = region_edge("Mill");
  approach[0] = region_edge("Spur");
  approach[1] = region_edge("Village.0");
  approach[2] = region_edge("Village.1");
  approach[3] = region_edge("RingPier");
  approach[4] = region_edge("PortPier");
  crossing[0] = region_thing("attendant.waiting");
  crossing[1] = region_thing("phone_box.crossing");
  crossing[2] = region_thing("attendant.crossing");
  crossing[3] = region_thing("saloon.crossing");
  crossing[4] = region_thing("attendant.door");
  crossing[5] = region_thing("couple.door");
  sunken[0] = region_thing("estate.sub0");
  sunken[1] = region_thing("hatch.sub1");
  sunken[2] = region_thing("saloon.sub2");
  sunken[3] = region_thing("van.sub3");
  sunken[4] = region_thing("estate.sub4");
  sunken[5] = region_thing("pickup.sub5");
  sunken[6] = region_thing("van.sunk");
  burning = thing_open("keeper_sign");
  called = thing_open("bells");
  remembered = thing_open("doorsteps");
  rings = salute = riding = 0;
  lamp = region_thing("attendant.diver");
  gates[0] = region_thing("sluice_0");
  gates[1] = region_thing("sluice_1");
  swell = beam = depth = wash = 0;
  if (g_rival.who == RIVAL_SAL) g_rival.car.skirt = 1;
  afloat = -1;
  anchorage();
}

/* Keep world height and heading. A short plunge carries us through the
 * foam even with the wing extended. Save a place on the bottom on landing. */
static void plunge(struct Car* c, int edge, int drop){
  c->at.edge = edge;
  c->at.over += drop;
  c->air = 1;
  c->fall = 0;
  c->climb = -SPEED(6);
  road_lie(&c->lie, &c->at);
  wash = 26;
  audio_effect(SFX_WATER_SPLASH, 240);
}

/* Open windows are staggered by the running time between the gates at
 * 34 m/s. Hold a gate up until the entire car has gone through. */
static void sluices(void){
  for (int i = 0; i < 2; i++){
    struct Thing* gate = &g_region.things[gates[i]];
    int next = (swell + 360 - i * 185) % 360;
    int clear = next < 236 || fx_abs(me.car.at.along - FROM_UNITS(gate->along)) < M(4);
    char* name = region_name(gate->name);
    if (thing_open(name) != clear) thing_tell(name, clear);
  }
}

/* The same flash seen from directly above must not reach the lower road.
 * A first visit is saved in the appropriate light circuit. A return visit
 * can still ring the bell, and the fish remember the route. */
static void meetings(struct Car* c){
  int e = c->at.edge;
  if (rings) rings -= 1;
  if (salute) salute -= 1;
  if (e == approach[1] && me.old > 5 && c->at.along > M(182)){
    if (!remembered){
      remembered = g_keep = 1;
      thing_tell("doorsteps", 1);
      radio_tell("tide_old");
    }
    /* Start about two seconds ahead of the car, even on a slow pass. */
    int ahead = M(300) - c->at.along;
    if (!riding && ahead > 0 && ahead < fx_max(M(20), c->v * 110)) riding = 1;
  }
  if (riding){
    if (e != approach[1]) riding = 0;
    else if (riding < 246) riding += 1;
  }
  /* The game latches a fresh flash after the region's beat. Read it
   * here before its first decrement, regardless of the driver's speed. */
  if (me.flash != 26 || c->lie.z > -M(5)) return;
  if (e == deep_start + 5 && fx_abs(c->at.along - M(576)) < M(110) && !rings){
    if (!called){
      called = g_keep = 1;
      thing_tell("bells", 1);
    }
    audio_effect(SFX_BELL_UNDER, 235);
    rings = 152;
  }
  if (e == deep_start + 4 && fx_abs(c->at.along - M(112)) < M(60) && !salute){
    if (!burning){
      burning = g_keep = 1;
      thing_tell("keeper_sign", 1);
    }
    salute = 126;
    audio_effect(SFX_STATION_WAKE, 204);
  }
}

/* The first bridge teaches the lamps over a submerged slip. On higher
 * spans game.c keeps the last solid approach for a tow if the old lamps go out. */
void tide_beat(void){
  struct Car* c = &me.car;
  int e = c->at.edge;
  swell = (swell + 1) % 360;
  beam = (beam + 157) & ANGLE_MASK;
  if (wash) wash--;
  if (e == mill) sluices();
  meetings(c);
  if (e >= sea_start && e < deep_start && c->at.over < 0){
    int change = deep_start - sea_start;
    plunge(c, e + change, M(9));
    if (rival_duel() && g_rival.car.at.edge >= sea_start && g_rival.car.at.edge < deep_start){
      struct Car* boat = &g_rival.car;
      boat->at.edge += change;
      boat->at.over = 0;
      boat->air = boat->climb = boat->fall = 0;
      road_lie(&boat->lie, &boat->at);
    }
  } else if (e == span && c->at.over < 0) plunge(c, reef, M(10));

  /* The three runs of reflectors on solid ground charge the bar in
   * either direction, and faster than the old lamps drain it: holding
   * them early costs nothing. On the crossings themselves it only drains. */
  if (st.parts & PART_OLD_LAMPS){
    for (int i = 0; i < 5; i++)
      if (e == approach[i]) c->bar = fx_min(c->bar + (me.old ? 330 : 135), FIX_ONE);
  }
  if (c->lie.sample->ground == GROUND_WATER && !c->air && c->v > SPEED(38)){
    int side = g_ticks & 1 ? 1 : -1;
    struct Lie* l = &c->lie;
    int x = BYDIR(CM(96) * side, l->right[0]);
    int y = BYDIR(CM(96) * side, l->right[1]);
    spark_new(l->x+x, l->y+y, l->z+CM(10), x/8, y/8, CM(4), 10, 16, 0x975, SPARK_FLOAT);
  }
  depth = fx_clamp((-c->lie.z / 1024), 0, 256);
  /* The station fades down here; it says so after a while. */
  static int below;
  below = depth > 160 && !rival_duel() ? below + 1 : 0;
  if (below == 100) radio_tell("tide_deep");
  anchorage();
  if (depth){
    if (c->air) c->climb += GRAVITY * 2 / 3;
    c->v = fx_min(c->v, SPEED(34));
    if (g_ticks % 3 == 0){
      int side = g_ticks & 1 ? CM(95) : -CM(95);
      spark_new(c->lie.x + BYDIR(side, c->lie.right[0]), c->lie.y + BYDIR(side, c->lie.right[1]),
                c->lie.z + CM(48), 0, 0, CM(7), 45, 4, 0xFDA, SPARK_FLOAT);
    }
  }
}

/* A shoal seen in silhouette. Tails beat across the course of the fish.
 * Each school crosses at a fixed point on the road, independent of the car. */
static void shoal(struct Frame* f, int edge, int along){
  struct Spot at;
  struct Lie l;
  at.edge = edge;
  at.along = M(along);
  at.across = at.over = at.yaw = 0;
  road_lie(&l, &at);
  if (fx_abs(l.x - me.car.lie.x) + fx_abs(l.y - me.car.lie.y) > M(92)) return;
  for (int i = 0; i < 11; i++){
    int a[3];
    int b[3];
    int tail[3];
    int across = (int)(((unsigned)g_ticks * 4891 + i * 115123) & (M(32) - 1)) - M(16);
    int offset = M((i * 7) % 12);
    a[0] = l.x + BYDIR(across, l.right[0]) + BYDIR(offset, l.ahead[0]);
    a[1] = l.y + BYDIR(across, l.right[1]) + BYDIR(offset, l.ahead[1]);
    a[2] = l.z + M(3) + CM(44) * (i % 5) + fx_sin((g_beats & ANGLE_MASK) * 335 + i * 7713);
    for (int j = 0; j < 3; j++){
      b[j] = a[j] - BYDIR(CM(72), l.right[j]);
      tail[j] = b[j] - BYDIR(CM(35), l.right[j]);
    }
    tail[2] += fx_sin((g_beats & ANGLE_MASK) * 2048 + i * 7307);
    stroke_add(f, a, b, 61, STROKE_COVERS | 0x231);
    tail[2] += CM(36);
    stroke_add(f, b, tail, 22, STROKE_COVERS | 0x342);
    tail[2] -= CM(72);
    stroke_add(f, b, tail, 22, STROKE_COVERS | 0x342);
    a[2] -= CM(16);
    b[2] -= CM(10);
    stroke_add(f, a, b, 22, STROKE_COVERS | 0x9B7);
    glow_add(f, a[0], a[1], a[2]+CM(19), 17, 0x6AC, GLOW_SPARK, 0);
  }
}

/* Far south of the shipping channel a sweep crosses the mist once
 * in ten seconds. Hang it on the horizon, behind the rigs and towers.
 * The lamp brightens briefly when the beam points straight at us. */
static void south_light(struct Frame* f){
  struct Camera* eye = &f->scene.cam;
  if (depth || eye->ahead[1] >= 0 || !met(MET_LIGHTHOUSE)) return;
  if (me.car.lie.sample->ground != GROUND_WATER || night_hour() == HOUR_DAY) return;
  int phase = g_ticks % 600 - 300;
  int left = 48 - fx_abs(phase);
  if (left <= 0) return;
  int lamp[3], tip[3];
  lamp[0] = eye->x;
  lamp[1] = eye->y - M(1240);
  lamp[2] = eye->z + M(96);
  tip[0] = eye->x + phase * M(12);
  tip[1] = eye->y - M(730);
  tip[2] = eye->z + M(69);
  int strength = fx_min(16, left);
  stroke_add(f, lamp, tip, 3000, dimmed(0x234, strength));
  glow_add(f, lamp[0], lamp[1], lamp[2], 5200 + fx_max(0, left - 36) * 1100,
           dimmed(0x9EF, strength), GLOW_ROUND, 0);
}

/* The beam shows the crossing for a moment. Only the old lamps can
 * carry a car across it. The glass of the beacon is below the waterline. */
static void beacon(struct Frame* f){
  int a[3];
  int b[3];
  a[0] = M(478);
  a[1] = -M(86);
  a[2] = -CM(238);
  if (fx_abs(me.car.lie.x - a[0]) + fx_abs(me.car.lie.y - a[1]) > M(202)) return;
  int x = fx_cos(beam);
  int y = fx_sin(beam);
  b[0] = a[0] + BYDIR(M(88), x);
  b[1] = a[1] + BYDIR(M(88), y);
  b[2] = CM(270);
  glow_add(f, a[0], a[1], a[2], 450, 0x8FE, GLOW_ROUND, 1);
  stroke_add(f, a, b, 76, 0x365);
  if (y > DIR_ONE / 2) f->scene.old = (unsigned char)fx_max(f->scene.old, (y - DIR_ONE / 2) / 512);
}

/* Three ripples leave the belfry at different times. Stop drawing the
 * rings as the car passes under them, before they fill the windscreen. */
static void chime(struct Frame* f){
  int gap = M(576) - me.car.at.along;
  if (me.car.at.edge != deep_start + 5 || fx_abs(gap) > M(104)) return;
  int x = M(419), y = M(1100), z = -CM(368);
  int k = called ? 16 : 9 + (fx_sin((g_beats & ANGLE_MASK) * 684) >> 12);
  glow_add(f, x, y, z, 104, dimmed(0x4DF, k), GLOW_ROUND, 0);
  if (!rings || fx_abs(gap) < M(6)) return;
  for (int i = 0; i < 3; i++){
    int age = 152 - rings - i * 32;
    if (age >= 0 && age < 88)
      glow_add(f, x, y, z, 100 + age * 28, dimmed(0x9CA, 14 - age / 7), GLOW_RING, 0);
  }
}

/* A school swims just in front of the windscreen, peeling off on the
 * left as the rising slip road widens. Use one road sample for the whole
 * shoal. Tail flick and vertical motion are out of phase for each fish. */
static void guide(struct Frame* f){
  struct Spot at = me.car.at;
  if (!called || at.edge != deep_start + 5 || at.along < M(516) || fx_cos(me.car.course) < 0) return;
  struct Lie l;
  int end = edge_length(at.edge);
  at.along = fx_min(end, at.along + M(21));
  at.across = -M(2) - fx_clamp((at.along - (end - M(112))) / 8, 0, M(14));
  at.over = M(2);
  road_lie(&l, &at);
  for (int i = 0; i < 7; i++){
    int a[3], b[3], t[3];
    int phase = (g_beats & ANGLE_MASK) * 480 + i * 10430;
    int side = CM(82) * (i - 3) + fx_sin(phase) * 3;
    int ahead = -CM(127) * (i % 3) + fx_cos(phase) * 4;
    a[0] = l.x + BYDIR(side, l.right[0]) + BYDIR(ahead, l.ahead[0]);
    a[1] = l.y + BYDIR(side, l.right[1]) + BYDIR(ahead, l.ahead[1]);
    a[2] = l.z + CM(34) * (i % 4) + fx_sin(phase);
    for (int k = 0; k < 3; k++){
      b[k] = a[k] - BYDIR(CM(96), l.ahead[k]) + BYDIR(fx_sin(phase * 4), l.right[k]);
      t[k] = b[k] - BYDIR(CM(40), l.ahead[k]) + BYDIR(fx_sin(phase * 4) * 2, l.right[k]);
    }
    stroke_add(f, a, b, 42, 0x6D9);
    t[2] += CM(28);
    stroke_add(f, b, t, 16, 0x498);
    t[2] -= CM(56);
    stroke_add(f, b, t, 16, 0x498);
    glow_add(f, a[0], a[1], a[2], 42, 0x4AC, GLOW_ROUND, 0);
  }
}

/* The weeds grow over the bent signposts. Their roots stay fixed, but
 * the two tips respond to different phases of the current. */
static void fronds(struct Frame* f, int edge, int along, int side){
  if (me.car.at.edge != edge || fx_abs(me.car.at.along - M(along)) > M(70)) return;
  struct Spot at = me.car.at;
  struct Lie l;
  at.along = M(along);
  at.across = CM(1260) * side;
  at.over = 0;
  road_lie(&l, &at);
  for (int i = 0; i < 5; i++){
    int a[3], b[3];
    a[0] = l.x + i * CM(21);
    a[1] = l.y - i * CM(32);
    a[2] = l.z;
    for (int j = 0; j < 4; j++){
      int wave = fx_sin((g_beats & ANGLE_MASK) * 284 + i * 4330 - j * 7142);
      b[0] = a[0] + wave * (1 + j) / 2;
      b[1] = a[1] + wave;
      b[2] = a[2] + CM(69) + i * CM(8);
      stroke_add(f, a, b, 43 - j * 9, STROKE_COVERS | (i & 1 ? 0x462 : 0x342));
      for (int k = 0; k < 3; k++) a[k] = b[k];
    }
  }
}

/* A cluster of small fish waits under the shelter, weaving between
 * the bench and the roof instead of spanning the full carriageway. */
static void shelter(struct Frame* f){
  if (me.car.at.edge != deep_start + 5 || fx_abs(me.car.at.along - M(304)) > M(78)) return;
  struct Spot at = me.car.at;
  struct Lie l;
  at.along = M(304);
  at.across = M(13);
  at.over = CM(140);
  road_lie(&l, &at);
  for (int i = 0; i < 8; i++){
    int a[3], b[3];
    int phase = (g_beats & ANGLE_MASK) * 365 + 7919 * i;
    int side = fx_cos(phase) * 5 - CM(56);
    int ahead = fx_sin(phase) * 10;
    a[0] = l.x + BYDIR(side, l.right[0]) + BYDIR(ahead, l.ahead[0]);
    a[1] = l.y + BYDIR(side, l.right[1]) + BYDIR(ahead, l.ahead[1]);
    a[2] = l.z + CM(28) * (i % 5) + fx_sin(phase * 2);
    b[0] = a[0] - 2 * fx_cos(phase);
    b[1] = a[1] - 2 * fx_sin(phase);
    b[2] = a[2] + fx_sin(phase * 6) / 2;
    stroke_add(f, a, b, 36, 0x8FA);
    glow_add(f, a[0], a[1], a[2], 30, 0x7EF, GLOW_SPARK, 0);
  }
}

/* This straight part of the remembered street runs north. A small
 * bicycle crosses east in the light. Its wheels and pedals turn at the
 * speed of its passage, and the coat lifts as the rider leans forward. */
static void bicycle(struct Frame* f){
  if (!riding || riding >= 246 || !me.old || me.car.at.edge != approach[1]) return;
  int x = M(257) + riding * CM(7);
  int y = M(103), z = CM(178);
  int phase = riding * 2396;
  int pale = dimmed(0x9AA, me.old);
  int warm = dimmed(0x58E, me.old);
  int seat[3], bars[3], pedal[3], neck[3];
  seat[0] = x - CM(19); seat[1] = y; seat[2] = z + CM(42);
  bars[0] = x + CM(43); bars[1] = y; bars[2] = z + CM(51);
  pedal[0] = x + BYDIR(CM(14), fx_sin(phase / 2));
  pedal[1] = y;
  pedal[2] = z + BYDIR(CM(14), fx_cos(phase / 2));
  neck[0] = x + CM(6); neck[1] = y; neck[2] = z + CM(85) + fx_cos(phase) / 8;
  for (int side = -1; side <= 1; side += 2){
    int cx = x + side * CM(47);
    glow_add(f, cx, y, z, 86, pale, GLOW_RING, 0);
    int axle[3], rim[3];
    axle[0] = cx; axle[1] = y; axle[2] = z;
    rim[0] = cx + BYDIR(CM(29), fx_sin(phase));
    rim[1] = y;
    rim[2] = z + BYDIR(CM(29), fx_cos(phase));
    stroke_add(f, axle, rim, 7, pale);
    stroke_add(f, axle, seat, 12, warm);
    if (side > 0) stroke_add(f, axle, bars, 11, pale);
  }
  stroke_add(f, seat, pedal, 22, pale);
  stroke_add(f, seat, neck, 40, warm);
  stroke_add(f, neck, bars, 14, pale);
  glow_add(f, neck[0], y, neck[2] + CM(14), 51, warm, GLOW_ROUND, 0);
  glow_add(f, bars[0], y, bars[2], 30, pale, GLOW_SPARK, 0);
}

/* The visor surrounds the waving attendant's head. A red light on each
 * lintel warns of a closing gate half a second before it comes down. */
static void signals(struct Frame* f){
  if (me.car.at.edge == mill){
    for (int i = 0; i < 2; i++){
      struct Thing* t = &g_region.things[gates[i]];
      int green = (swell + 360 - i * 185) % 360 < 202;
      glow_add(f, FROM_UNITS(t->x), FROM_UNITS(t->y), FROM_UNITS(t->z)+M(4),
               288, green ? 0x3F6 : 0x14F, GLOW_ROUND, 1);
    }
  }
  if (depth && lamp >= 0){
    struct Thing* t = &g_region.things[lamp];
    int lens = salute ? 110 : 48 + (fx_sin((g_beats & ANGLE_MASK) * 632) >> 10);
    glow_add(f, FROM_UNITS(t->x), FROM_UNITS(t->y), FROM_UNITS(t->z)+CM(166), lens, 0x7BF, GLOW_RING, 0);
  }
  if (burning && (me.car.at.edge == sea_start + 4 || me.car.at.edge == deep_start + 4)){
    /* Separate the two lamp images at the opaque waterline. */
    int z = depth ? -M(4) : CM(720);
    glow_add(f, M(15), M(689), z, 490, 0x4AF, GLOW_ROUND, 0);
    if (salute) glow_add(f, M(15), M(689), z, 60 + (126 - salute) * 8, 0x385, GLOW_RING, 0);
  }
}

/* These are the stationary figure's lamp bits, already blinked by
 * things_draw. Keep just the port headlamp and let the bow ride on
 * the swell while the end of the chain stays at the waterline. */
static void at_anchor(struct Frame* f, struct FigureDraw* d){
  d->lamps &= SAL_LAMP_HEAD_L;
  light_of_hour(&d->light, d->lamps ? 170 : 70);
  d->z += fx_sin((g_beats & ANGLE_MASK) * 320) / 4;
  /* The marine lamp is high on the port side of the flared bow.
   * Its reflection on the water blinks in step with the lens. */
  if (d->lamps){
    int x = d->x + BYDIR(CM(192), d->ahead[0]) - BYDIR(CM(54), d->right[0]);
    int y = d->y + BYDIR(CM(192), d->ahead[1]) - BYDIR(CM(54), d->right[1]);
    glow_add(f, x, y, d->z + CM(94), 220, 0x8CE, GLOW_ROUND, 1);
  }
  int bow[3], buoy[3];
  bow[0] = d->x + BYDIR(CM(234), d->ahead[0]);
  bow[1] = d->y + BYDIR(CM(234), d->ahead[1]);
  bow[2] = d->z + CM(70);
  buoy[0] = d->x;
  buoy[1] = d->y - M(4);
  buoy[2] = -CM(6);
  stroke_add(f, bow, buoy, 8, STROKE_COVERS | 0x346);
}

/* Only the people in this street belong to the old light. Their
 * standing places identify them even when a second attendant is waving. */
static void street_lights(struct Frame* f){
  f->scene.style[OLD_WINDOWS] = f->scene.old;
  f->scene.style[9] = remembered ? f->scene.old : 0;
  for (int k = f->figures - 1; k >= 0; k--){
    struct FigureDraw* d = &f->figure[k];
    if (afloat && d->fig == FIG_SAL) at_anchor(f, d);
    /* One broken headlamp still burns. Identify the parked models by
     * their anchors, so this never takes lamps away from a passing car. */
    if (d->z < -M(7)){
      for (int i = 0; i < 7; i++){
        if (sunken[i] < 0) continue;
        struct Thing* t = &g_region.things[sunken[i]];
        if (d->x == FROM_UNITS(t->x) && d->y == FROM_UNITS(t->y)) d->lamps = 1;
      }
    }
    if (d->x < M(248) || d->x > M(282)) continue;
    for (int i = 0; i < 6; i++){
      if (crossing[i] < 0) continue;
      struct Thing* t = &g_region.things[crossing[i]];
      if (d->x != FROM_UNITS(t->x) || d->y != FROM_UNITS(t->y)) continue;
      if (!f->scene.old){
        f->figures--;
        *d = f->figure[f->figures];
      } else {
        d->look = LOOK_GHOST;
        d->much = (unsigned char)(255 - f->scene.old * 10);
      }
      break;
    }
  }
}

/* Mix the overhead light with the depth of the car as it passes the skin
 * of the water. The headlamps keep their own colour. */
void tide_draw(struct Frame* f){
  south_light(f);
  beacon(f);
  street_lights(f);
  signals(f);
  bicycle(f);
  if (depth){
    struct Hour below;
    chime(f);
    guide(f);
    shelter(f);
    fronds(f, deep_start + 1, 52, -1);
    fronds(f, deep_start + 6, 110, 1);
    fronds(f, deep_start + 10, 255, -1);
    fronds(f, deep_start + 11, 300, 1);
    shoal(f, deep_start + 4, 80);
    shoal(f, deep_start + 5, 542);
    shoal(f, deep_start + 7, 170);
    shoal(f, deep_start + 10, 388);
    shoal(f, reef, 110);
    if (wash){
      f->tint = 0xCEA;
      f->tint_by = wash / 2;
    }
    /* Scattered light below the water remains even by day. */
    if (rival_duel()) f->scene.style[0] = 14;
    below = f->scene.hour;
    below.lamp.r = below.lamp.g = below.lamp.b = 255;
    below.sky.r = 40;
    below.sky.g = 156;
    below.sky.b = 119;
    below.haze_near = 2;
    below.haze_far = 88;
    below.haze = below.sky_low = 0x15524E;
    below.sky_middle = 0x26766A;
    below.sky_top = 0x479384;
    below.stars = below.clouds = below.rain = below.wet = 0;
    below.sun_up = below.moon_up = -ANGLE_QUARTER;
    /* Changing the hour rebuilds the panorama and all sixteen haze
     * tables. Cross four one-metre bands under the smooth wash. */
    hour_between(&f->scene.hour, &f->scene.hour, &below, (depth+32) & ~63);
  }
}
