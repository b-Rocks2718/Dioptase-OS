/* The course of things: a beat of the game, the eye behind the car, what stands in a frame. */
#include "../crt/string.h"
#include "game.h"
#include "traffic.h"
#include "thing.h"
#include "rival.h"
#include "radio.h"
#include "film.h"
#include "region.h"
#include "stretch.h"
#include "night.h"
#include "ending.h"
#include "hud.h"
#include "photo.h"
#include "map.h"
#include "save.h"
#include "gp.h"
#include "gp_page.h"
#include "plat.h"
#include "things.h"
#include "figures.h"
#include "figure_format.h"
#include "icons.h"

int g_ticks;
int g_beats;
unsigned g_seed = 1;
struct State st;
struct Me me;
struct Hour g_hour;
unsigned char g_style[256];
unsigned char g_hidden[128];
char* g_region_file[REGIONS];
int g_keep;
int g_shakes = 1;

/* ---- The eye ---- */

struct Eye {
  int across;                        /* where it follows, 16.16 m */
  int away;                          /* how far behind the car */
  int height;
  int swing;                         /* how much it looks into the bend, angle */
  int focal;
  int up[3];                         /* 2.14 */
  int edge;                          /* the car's, when it was set last */
};
static struct Eye eye;

/* How far behind, how high, how far ahead it looks, by camera. */
static short aways[CAMERAS] = {600, 470, -40};
static short heights[CAMERAS] = {215, 125, 105};
static short aims[CAMERAS] = {95, 80, 100};

static void unit(int* v, short* to){
  int n = fx_hypot3(v[0], v[1], v[2]);
  if (n < 1) n = 1;
  for (int k = 0; k < 3; ++k) to[k] = (short)fx_muldiv(v[k], DIR_ONE, n);
}

static void cross(short* to, short* a, short* b){
  to[0] = (short)((a[1] * b[2] - a[2] * b[1]) >> 14);
  to[1] = (short)((a[2] * b[0] - a[0] * b[2]) >> 14);
  to[2] = (short)((a[0] * b[1] - a[1] * b[0]) >> 14);
}

/* Set the eye down where it belongs, without following. */
static void eye_settle(void){
  eye.across = me.car.at.across;
  eye.away = CM(aways[me.view]);
  eye.height = CM(heights[me.view]);
  eye.swing = 0;
  eye.focal = FOCAL * 256;
  for (int k = 0; k < 3; ++k) eye.up[k] = me.car.lie.up[k];
  eye.edge = me.car.at.edge;
}

/* Beats left of its flight from the title to the car. */
static int flight;

/* The eye follows in the road's coordinates, so it goes round bends, through tunnels and loops
 * where the road goes, a little later than the car does. */
static void eye_beat(void){
  struct Car* c = &me.car;
  if (flight) flight -= 1;
  int fast = fx_min(c->v, RUSH);
  if (eye.edge != c->at.edge){
    /* Another road has another middle. */
    if (c->did & DID_CROSS) eye.across = c->at.across;
    eye.edge = c->at.edge;
  }
  eye.across += (c->at.across - eye.across) / 7;
  int away = CM(aways[me.view]);
  if (me.view != CAMERA_BONNET) away += fx_mul(CM(70), fast) + (c->rushing ? CM(40) : 0);
  eye.away += (away - eye.away) / 16;
  /* It looks over whoever sits on our tail. */
  int high = CM(heights[me.view]) + (gp_runs() && me.view == CAMERA_BEHIND ? CM(80) / 256 * gp_tailed() : 0);
  eye.height += (high - eye.height) / 16;
  eye.swing += (fx_turn(c->at.yaw, c->course) / 3 - eye.swing) / 12;
  int focal = FOCAL * 256 - fx_mul(fast, c->rushing ? 9200 : 5200);
  eye.focal += (focal - eye.focal) / (c->rushing ? 10 : 24);
  for (int k = 0; k < 3; ++k) eye.up[k] += (c->lie.up[k] - eye.up[k]) / 6;
}

/* `anew`: it stands where it belongs at once instead of gliding there. */
void game_eye(int anew){
  if (anew) eye_settle();
  else eye_beat();
}

/* Round the car, slowly, a little above its waistline: behind the title. */
static void eye_round(struct Camera* cam){
  struct Lie* l = &me.car.lie;
  int a = g_beats * 24 + 9000;
  /* Longer cars are looked at from farther away. */
  int who = prix_shows() >= 0 ? prix_shows() : gp_runs() ? g_racers[0].who : 0;
  int away = CM(620) + CM(g_drivers[who].half - 220) * 3;
  int v[3];
  short up[3];
  cam->x = l->x + BYDIR(away, fx_cos(a));
  cam->y = l->y + BYDIR(away, fx_sin(a));
  cam->z = l->z + CM(150) + BYDIR(CM(40), fx_sin(g_beats * 61));
  v[0] = l->x - cam->x + BYDIR(CM(150), fx_sin(a));
  v[1] = l->y - cam->y - BYDIR(CM(150), fx_cos(a));
  v[2] = l->z + CM(95 - prix_aims()) - cam->z;
  unit(v, cam->ahead);
  up[0] = up[1] = 0;
  up[2] = DIR_ONE;
  cross(cam->right, cam->ahead, up);
  v[0] = cam->right[0] * 16;
  v[1] = cam->right[1] * 16;
  v[2] = cam->right[2] * 16;
  unit(v, cam->right);
  cross(cam->up, cam->right, cam->ahead);
  cam->focal = 210;
  cam->edge = me.car.at.edge;
  cam->along = me.car.at.along;
}

/* From the slow round of the title the eye flies to its place behind the car. */
#define FLIGHT 100
static struct Camera left_from;

static void eye_fly(struct Camera* cam){
  int k = 256 - flight * 256 / FLIGHT;
  k = k * k * (768 - 2 * k) >> 16;   /* softly at both ends */
  int v[3];
  short up[3];
  cam->x = left_from.x + (cam->x - left_from.x) / 256 * k;
  cam->y = left_from.y + (cam->y - left_from.y) / 256 * k;
  cam->z = left_from.z + (cam->z - left_from.z) / 256 * k + BYDIR(CM(90), fx_sin(k * 128));
  for (int i = 0; i < 3; ++i) v[i] = (left_from.ahead[i] * (256 - k) + cam->ahead[i] * k) >> 4;
  unit(v, cam->ahead);
  up[0] = up[1] = 0;
  up[2] = DIR_ONE;
  cross(cam->right, cam->ahead, up);
  for (int i = 0; i < 3; ++i) v[i] = cam->right[i] * 16;
  unit(v, cam->right);
  cross(cam->up, cam->right, cam->ahead);
  cam->focal = (short)((left_from.focal * (256 - k) + cam->focal * k) >> 8);
}

static void eye_place(struct Camera* cam){
  struct Car* c = &me.car;
  if (me.scene == 3){
    eye_round(cam);
    left_from = *cam;
    flight = FLIGHT;
    return;
  }
  struct Spot from = c->at;
  struct Spot to = c->at;
  struct Lie a;
  struct Lie b;
  int back = fx_cos(c->course) < 0;
  int side = me.back > 128 ? -1 : 1;
  int away = eye.away * side;
  from.across = eye.across;
  from.along += back ? away : -away;
  from.over = c->at.over * 3 / 4 + eye.height;
  road_cross(&from);
  road_lie(&a, &from);
  to.along += back == (side > 0) ? -M(6) : M(6);
  to.across += BYDIR(M(6), fx_sin(c->course + eye.swing)) * side;
  to.over = c->at.over + CM(aims[me.view]);
  road_cross(&to);
  road_lie(&b, &to);
  int v[3];
  short up[3];
  v[0] = b.x - a.x;
  v[1] = b.y - a.y;
  v[2] = b.z - a.z;
  unit(v, cam->ahead);
  unit(eye.up, up);
  cross(cam->right, cam->ahead, up);
  v[0] = cam->right[0] * 16;
  v[1] = cam->right[1] * 16;
  v[2] = cam->right[2] * 16;
  unit(v, cam->right);
  cross(cam->up, cam->right, cam->ahead);
  cam->x = a.x;
  cam->y = a.y;
  cam->z = a.z;
  /* The eye does not follow a car into the depth: below the sea and below a road there is nothing to see. */
  static int brink;
  if (!c->fall) brink = a.z;
  else cam->z = fx_max(a.z, brink - M(3));
  if (me.shake && g_shakes){
    int k = me.shake * 90;
    cam->x += fx_sin(g_beats * 17000) * k >> 14;
    cam->z += fx_sin(g_beats * 23000 + 9000) * k >> 14;
  }
  if (ending_driven() && ending_runs() && st.photos){
    /* Aside, so that there is room for what the photographer has seen. */
    cam->x += BYDIR(CM(150), cam->right[0]);
    cam->y += BYDIR(CM(150), cam->right[1]);
  }
  cam->focal = (short)(eye.focal >> 8);
  cam->edge = from.edge;
  cam->along = from.along;
  if (flight) eye_fly(cam);
}

/* ---- Lamps ---- */

int me_lamps(void){
  int n = 0;
  for (int i = 0; i < LAMPS_MOST; ++i) n += me.burning >> i & 1;
  return n;
}

void me_mend(void){
  int before = me.burning;
  me.burning = (1 << st.lamps) - 1;
  if (me.burning != before) audio_effect(SFX_LAMP_BACK, 220);
  me.dark = 0;
}

/* Where the last blow has met us, 16.16 m: `struck` is the side from which we have been pushed, or 0; `behind`, that
 * somebody has run into us from there. */
static int struck;
static int behind;
static void struck_at(int* at){
  struct Lie* l = &me.car.lie;
  int out = struck * CM(110);
  int on = struck ? CM(60) : behind ? -CM(230) : CM(230);
  if (fx_cos(me.car.at.yaw) < 0) on = -on;
  at[0] = l->x + BYDIR(out, l->right[0]) + BYDIR(on, l->ahead[0]);
  at[1] = l->y + BYDIR(out, l->right[1]) + BYDIR(on, l->ahead[1]);
  at[2] = l->z + BYDIR(out, l->right[2]) + BYDIR(on, l->ahead[2]) + CM(75);
}

int me_hurt(void){
  if (me.hurt || me.dark) return 0;
  me.hurt = HURT_BEATS;
  int at[3];
  struck = me.car.push > CM(2) ? -1 : me.car.push < -CM(2) ? 1 : 0;
  behind = rival_duel() && rival_behind_us(9);
  struck_at(at);
  burst_new(at, &me.car, 0);
  me.shake = 14;
  /* From the edges inward. */
  int lo = 0;
  int hi = LAMPS_MOST - 1;
  while (lo < LAMPS_MOST && !(me.burning >> lo & 1)) ++lo;
  while (hi > lo && !(me.burning >> hi & 1)) --hi;
  int left = lo;                     /* how many are out on either side */
  int right = st.lamps - 1 - hi;
  me.burning &= ~(1 << (left <= right ? lo : hi));
  audio_effect(SFX_LAMP_BREAK, 240);
  if (!me.burning) me.dark = 1;
  return 1;
}

void me_close(void){
  me.car.bar = fx_min(me.car.bar + 4200, FIX_ONE);
  me.shake = fx_max(me.shake, 4);
}

void me_draught(void){
  me.draught = fx_min(me.draught + 3, 90);
}

/* ---- A beat ---- */

#define JUMP_PATIENCE 16             /* beats for which a wish to jump aside holds */
/* The keys as a hand on the wheel. */
void game_hands(struct Drive* d, struct Input* in){
  d->steer = in->turn ? in->turn : ((in->held & IN_RIGHT) != 0) * 256 - ((in->held & IN_LEFT) != 0) * 256;
  d->gas = in->held & IN_GAS ? 256 : 0;
  d->brake = in->held & IN_BRAKE ? 256 : 0;
  d->drift = (in->held & IN_DRIFT) != 0;
  d->rush = (in->held & IN_RUSH) != 0;
  /* Whoever wants to jump aside a moment before the car can do so again has not pressed in vain. */
  if (in->pressed & (IN_SHUNT_L | IN_SHUNT_R)){
    me.jump = in->pressed & IN_SHUNT_L ? -1 : 1;
    me.jump_left = JUMP_PATIENCE;
  }
  if (me.jump_left) me.jump_left -= 1;
  else me.jump = 0;
  d->shunt = st.parts & PART_SHUNT ? me.jump : 0;
}

/* What the hind wheels throw up from loose ground: now the one, now the other, no two grains alike, in the
 * light of the hour; it stays behind before it reaches the eye. */
static void powder(struct Car* c, int ground, int* back, int* right, int vx, int vy){
  static unsigned dust = 4711;
  int pale = ground == GROUND_SNOW;
  if (!pale && ground != GROUND_SAND && ground != GROUND_GRAVEL) return;
  struct Lie* l = &c->lie;
  struct Tint t;
  light_of_hour(&t, l->sample->light);
  int r = fx_min((pale ? 11 : 8) * (t.r + 60) >> 8, 13);
  int g = fx_min((pale ? 11 : 7) * (t.g + 44) >> 8, 13);
  int b = fx_min((pale ? 13 : 5) * (t.b + 44) >> 8, 14);
  int side = (g_beats & 1 ? CM(70) : -CM(70)) + fx_random(&dust, CM(50)) - CM(25);
  int behind = CM(110) + fx_random(&dust, CM(90));
  int out = fx_random(&dust, 2400) - 1200;
  spark_new(l->x - BYDIR(behind, back[0]) + BYDIR(side, right[0]), l->y - BYDIR(behind, back[1]) + BYDIR(side, right[1]), l->z + CM(6) + fx_random(&dust, CM(16)),
            vx * 3 / 2 + BYDIR(out, right[0]), vy * 3 / 2 + BYDIR(out, right[1]), 300 + fx_random(&dust, 700), 9 + fx_random(&dust, 9), 12 + fx_random(&dust, 26), b << 8 | g << 4 | r, SPARK_SMOKE);
}

/* Sparks, smoke, dust and noises of what the car has just done. */
void game_noises(struct Car* c, struct Drive* d){
  struct Lie* l = &c->lie;
  int back[3];
  int right[3];
  int up[3];
  car_axes(c, back, right, up);
  int vx = BYDIR(c->v, back[0]) / 2, vy = BYDIR(c->v, back[1]) / 2, vz = BYDIR(c->v, back[2]) / 2;
  if (c->did & DID_KICK) audio_effect(SFX_DRIFT_BOOST, 220);
  if (c->did & DID_STAGE && car_stage(c)) audio_effect(SFX_DRIFT_CHARGE_1 + car_stage(c) - 1, 190);
  if (c->did & DID_SHUNT) audio_effect(SFX_SHUNT, 210);
  if (c->did & DID_JUMP && c->v > SPEED(25)) audio_effect(SFX_JUMP, 130);
  if (c->did & DID_LAND){
    audio_effect(SFX_LAND, fx_min(90 + c->sink / -90, 255));
    me.shake = fx_max(me.shake, fx_min(c->sink / -900, 10));
  }
  static int wing;
  if (!wing != !c->glides){
    wing = !wing;
    audio_effect(wing ? SFX_WING_OPEN : SFX_WING_FOLD, 210);
  }
  if (c->did & DID_HIT){
    audio_effect(SFX_HIT, 220);
    me.shake = 9;
  }
  if (c->did & (DID_SCRAPE | DID_HIT)){
    int side = c->at.across > 0 ? 1 : -1;
    for (int i = 0; i < (c->did & DID_HIT ? 12 : 2); ++i){
      int out = side * CM(98);
      spark_new(l->x + BYDIR(out, l->right[0]), l->y + BYDIR(out, l->right[1]), l->z + BYDIR(out, l->right[2]) + CM(45), vx - side * (g_beats * 7919 & 2047), vy + (g_beats * 104729 >> 3 & 2047) - 1024,
                vz + 1200 + (g_beats * 611953 >> 2 & 2047), 16 + (g_beats + i) % 9, 5, 0x5CF, SPARK_LIGHT);
    }
  }
  if (c->slide && !c->air){
    /* Sparks from the hind wheels in the colour of the charge, and smoke. */
    static short colours[4] = {0x8AB, 0xF94, 0x3CF, 0xF5C};
    int colour = colours[car_stage(c)];
    for (int side = -1; side <= 1; side += 2){
      int x = l->x - BYDIR(CM(135), back[0]) + BYDIR(CM(78) * side, right[0]);
      int y = l->y - BYDIR(CM(135), back[1]) + BYDIR(CM(78) * side, right[1]);
      int z = l->z - BYDIR(CM(135), back[2]) + BYDIR(CM(78) * side, right[2]) + CM(8);
      if ((g_beats + side) % 2 && car_stage(c)) spark_new(x, y, z, vx + (g_beats * 7919 & 1023) - 512, vy + (g_beats * 6151 & 1023) - 512, 700 + (g_beats * 911 & 1023), 14, 4, colour, SPARK_LIGHT);
      if (g_beats % 3 == 0) spark_new(x, y, z, vx / 2, vy / 2, 260, 26, 60, 0x443, SPARK_SMOKE);
    }
  }
  int ground = l->sample->ground;
  if (!c->air && c->v > SPEED(12)) powder(c, ground, back, right, vx, vy);
  static int steel;
  if (c->magnets && !c->air && (ground == GROUND_STEEL) != steel){
    steel = !steel;
    audio_effect(steel ? SFX_MAGNET_LOCK : SFX_MAGNET_RELEASE, 200);
  }
  /* The engine: five gears, each to its own speed. */
  static short tops[6] = {0, 15, 27, 39, 52, 200};
  int fast = c->v / (65536 / 60);
  me.shifted += 1;
  if (me.gear < 5 && fast > tops[me.gear]){ me.gear += 1; me.shifted = 0; }
  if (me.gear > 1 && fast < tops[me.gear - 1] - 4){ me.gear -= 1; me.shifted = 0; }
  int flags = ENG_RUNNING | (c->rushing ? ENG_OVERDRIVE : 0) | (c->slide ? ENG_DRIFT : 0) | (c->air ? ENG_AIRBORNE : 0) | (d->brake ? ENG_BRAKE : 0);
  int speed = c->v / 656 * 60 / 1;   /* centimetres a second */
  audio_engine(speed, me.gear, d->gas ? 255 : 0, flags);
  audio_road(speed, (c->at.along >> 4) % (M(30) >> 4) * 4096 / (M(30) >> 4));
  audio_surface(c->air ? 0 : ground, fx_abs(c->slip) * 360 / 65536, car_stage(c), c->did & DID_SCRAPE ? 200 : 0);
  /* Hysteresis on underwater room in Tide so skimming waves never chatters. */
  static int sub;
  int depth = st.region == REGION_TIDE && l->z < 0 ? -l->z / 1024 : 0;
  if (st.region != REGION_TIDE) sub = 0;
  else if (depth > 84) sub = 1;
  else if (depth < 52) sub = 0;
  audio_room(sub ? ROOM_UNDERWATER : l->sample->room);
  /* Rain and wipers for all regions (silenced under roofs/tunnels; roof drums louder when standing). */
  if (g_beats % 4 == 0){
    int under = l->sample->room == ROOM_TUNNEL || l->sample->room == ROOM_HALL;
    int r = under ? 0 : g_hour.rain;
    audio_hum(HUM_RAIN, r ? fx_clamp(r * 11 + (c->v < SPEED(6) ? 40 : 0), 0, 220) : 0);
    audio_hum(HUM_WIPERS, r ? fx_clamp(55 + r * 6, 0, 165) : 0);
  }
}

#define FALL_LONG 70                 /* beats of a fall until one is set down again, */
#define FALL_DARK 42                 /* and until it begins to go dark */
#define SOON 720                     /* beats: a second fall within them is no new try any more */
#define SWINGS 46                    /* beats for turning round on the spot */
static struct Spot firm;             /* the last place with real ground under it and before it */
static int fetched;                  /* the beat of the last fall */
static int unlit;                    /* it was off a road that only the old lamps show */
static int planked = NONE;           /* the road here with planks across its gap */

static void fetch(void){
  /* Whoever has fallen gets something to burn for the next try: most gaps want overdrive or the old lamps, and
   * there is no room to gather any on the way to them. */
  me.car.bar = fx_max(me.car.bar, FIX_ONE * 7 / 8);
  /* Water that does not carry us yet will not do so at the next try, and whoever is too slow for it sinks
   * again and again: with the back to it. */
  int again = fetched && g_ticks - fetched < SOON;
  int water = me.car.lie.sample->ground == GROUND_WATER;
  int sank = water && (!me.car.skirt || again);
  struct Spot* to = water && again ? &firm : &me.safe;
  fetched = g_ticks;
  car_place(&me.car, to->edge, to->along, to->across, (fx_cos(to->yaw) < 0) != sank);
  me.car.v = SPEED(42);
  eye_settle();
}

/* Where a road simply ends the car swings round by itself. */
static int left;                     /* beats of it that are left */
static void swing_round(struct Car* c){
  if (me.leave || me.dark || c->fall) left = 0;
  else if (c->did & DID_END && !left) left = SWINGS;
  if (!left) return;
  left -= 1;
  c->v = c->slide = c->push = c->slip = 0;
  c->course = (c->course + ANGLE_HALF / SWINGS) & ANGLE_MASK;
  if (!left){
    c->course = fx_cos(c->course) < 0 ? ANGLE_HALF : 0;
    c->v = SPEED(14);
  }
  c->at.yaw = c->course;
}

/* Whether the road before a place is whole for a while: somebody who is set down there after a fall has
 * room to get fast again before the gap comes that he has fallen into, or time to light the old lamps. */
static int whole_before_us(void){
  struct Spot s = me.car.at;
  int back = fx_cos(me.car.course) < 0;
  for (int k = 0; k < 18; ++k){
    s.along += back ? -M(9) : M(9);
    if (road_cross(&s) < 0) return 1;
    back = fx_cos(s.yaw) < 0;
    struct Edge* e = &g_region.edges[s.edge];
    int ground = g_region.samples[e->first + fx_clamp(s.along / M(SAMPLE_M), 0, e->count - 1)].ground;
    if (ground == GROUND_NOTHING || (ground == GROUND_WATER && !me.car.skirt) || e->flags & EDGE_OLD) return 0;
  }
  return 1;
}

/* Whether our road leads within a hundred and sixty metres to one that is only there in the light of the old
 * lamps, and we are not on that yet. */
static int old_before_us(void){
  struct Spot s = me.car.at;
  if (g_region.edges[s.edge].flags & EDGE_OLD) return 0;
  int back = fx_cos(me.car.course) < 0;
  for (int k = 0; k < 18; ++k){
    s.along += back ? -M(9) : M(9);
    if (road_cross(&s) < 0) return 0;
    back = fx_cos(s.yaw) < 0;
    if (g_region.edges[s.edge].flags & EDGE_OLD) return 1;
  }
  return 0;
}

/* ---- The dark, and standing still ---- */

#define DARK_FALLS 80                /* beats from the last lamp until nothing is to be seen */
#define DARK_LONG 116                /* and until one stands under a roof again */
#define STILL_HEARD 150              /* beats of standing after which the radio goes to pieces, */
#define STILL_WORDS 420              /* somebody says something, */
#define STILL_COSTS 900              /* and a lamp goes out */

/* Under the roof of the last station, all lamps burning; or once more against whoever has beaten us. */
static void again(void){
  if (!rival_again()){
    int home = st.station ? st.station_region : REGION_COAST;
    if (st.region != home || station_thing(st.station) < 0) game_enter(home, st.station ? -1 : 0);
    else {
      struct Spot s;
      thing_spot(station_thing(st.station), &s);
      car_place(&me.car, s.edge, s.along, s.across, fx_cos(s.yaw) < 0);
      traffic_clear(-1);
    }
  }
  me.safe = firm = me.car.at;
  me.burning = (1 << st.lamps) - 1;
  me.dark = me.still = me.hurt = me.shake = me.thrown = me.leave = 0;
  me.arrive = 30;
  me.gear = 1;
  sparks_clear();
  eye_settle();
  audio_effect(SFX_STARTER, 200);
}

/* Whoever stands gets no peace: not a word is written about it. */
static void still(void){
  struct Car* c = &me.car;
  if (fx_abs(c->v) > SPEED(5) || !g_station_ago || me.scene || c->fall){
    me.still = fx_max(me.still - 6, 0);
    return;
  }
  me.still += 1;
  if (me.still == STILL_WORDS) audio_say(WHO_CLOSE, "keep driving", MOOD_QUIET);
  if (me.still == STILL_COSTS){
    me_hurt();
    me.still = STILL_WORDS + 10;
  }
}

static int leave_to;
static int leave_start;
static int leave_speed;

void game_idle(void){ g_beats += 1; }

void game_leave(int region, int start){
  if (me.leave || me.dark) return;
  rival_left();
  leave_to = region;
  leave_start = start;
  leave_speed = me.car.v;
  me.leave = 1;
}

void game_beat(struct Input* in){
  struct Drive d;
  struct Car* c = &me.car;
  if (gp_runs()){
    gp_beat(in);
    return;
  }
  if (photo_runs()){
    g_beats += 1;
    photo_beat();
    return;
  }
  g_ticks += 1;
  g_beats += 1;
  c->did = 0;
  if (ending_runs()){
    /* The last minutes run by themselves; after them it is day. */
    if (ending_beat(in)){
      me.car.v = 0;
      game_enter(REGION_COAST, 0);
    }
    radio_beat();
    eye_beat();
    sparks_tick();
    return;
  }
  /* On the crane, only the trolley may place the car. Keep the world
   * running without spending boost or moving the last safe position. */
  if (me.scene == 2 && st.region == REGION_HARBOUR){
    traffic_beat();
    night_beat();
    region_beat();
    eye_beat();
    sparks_tick();
    return;
  }
  if (me.leave){
    /* On our way out: the picture goes dark while we drive on. */
    if (++me.leave > 26){
      int region = leave_to;
      me.leave = 0;
      me.arrive = 40;
      me.car.v = leave_speed;        /* the road has ended meanwhile, but nobody has seen that */
      game_enter(region, leave_start);
      return;
    }
  }
  if (me.arrive) me.arrive -= 1;
  game_hands(&d, in);
  if (me.dark){
    d.steer = d.gas = d.brake = d.drift = d.rush = d.shunt = 0;
    if (++me.dark > DARK_LONG){
      again();
      return;
    }
  }
  if (in->pressed & IN_CAMERA) me.view = (me.view + 1) % CAMERAS;
  me.back = fx_toward(me.back, in->held & IN_BACK ? 256 : 0, 256);
  c->top = CRUISE + SPEED(6) / 90 * me.draught;
  c->skirt = (st.parts & PART_SKIRT) != 0;
  c->wing = (st.parts & PART_WING) != 0;
  c->valves = st.valves;
  if (!c->magnets != !(st.parts & PART_MAGNETS)) c->magnets = !c->magnets;
  /* Whoever creeps over a gap may take the planks that are there for ordinary cars, on the two bridges that have
   * them. */
  int off = fx_abs(c->at.across);
  c->planks = c->at.edge == planked && c->v < SPEED(42) && off > CM(230) && off < CM(570);
  /* The old lamps burn while the key is held, as long as there is overdrive for them. */
  int old = st.parts & PART_OLD_LAMPS && in->held & IN_FLASH && c->bar > 0 && !me.dark;
  me.old = fx_toward(me.old, old ? 16 : 0, 2);
  c->old = me.old > 5;
  if (c->wing && c->air > 8 && c->climb < 0 && !c->glides && !c->fall && c->lie.sample->ground == GROUND_NOTHING) hud_remind(KEY_GLIDE, 0);
  if (st.parts & PART_OLD_LAMPS){
    static int comes;                /* such a road, looked for every eighth beat */
    if (g_ticks % 8 == 0) comes = old_before_us();
    /* On the way to it they burn for nothing and what they need gathers: everybody arrives with a full arc. */
    if (comes) c->bar = fx_min(c->bar + 800, FIX_ONE);
    if (comes && (unlit || !(st.met & MET_OLD))) hud_remind(KEY_OLD, 0);
    if (g_region.edges[c->at.edge].flags & EDGE_OLD){
      st.met |= MET_OLD;
      if (c->fall) unlit = 1;
      else if (c->old) unlit = 0;
    }
  }
  if (old) c->bar = fx_max(c->bar - 210 * (14 - st.valves) / 14, 0);
  if (me.draught){
    me.draught -= 1;
    c->bar = fx_min(c->bar + 110, FIX_ONE);
  }
  car_tick(c, &d);
  if (c->did & DID_SHUNT) me.jump = me.jump_left = 0;
  swing_round(c);
  game_noises(c, &d);
  traffic_beat();
  rival_beat();
  c->did |= blocks_meet(c, 1);
  road_lie(&c->lie, &c->at);
  if (me.thrown){
    me.thrown -= 1;
    if (c->did & DID_SLAM) c->did |= DID_HIT;
  }
  if (c->did & DID_HIT) me_hurt();
  things_beat();
  night_beat();
  region_beat();
  film_beat();
  still();
  if (c->fall > FALL_LONG){
    me_hurt();
    fetch();
  }
  /* Where one is set down again: a while ago, on solid ground. */
  int here = c->lie.sample->ground;
  if (!c->fall && !c->air && g_ticks % 32 == 0 && here != GROUND_NOTHING && !(g_region.edges[c->at.edge].flags & EDGE_OLD) && whole_before_us()){
    if (here != GROUND_WATER) firm = c->at;
    if (here != GROUND_WATER || c->v > SPEED(46)) me.safe = c->at;
  }
  if (me.hurt) me.hurt -= 1;
  if (me.shake) me.shake -= 1;
  if (me.flash) me.flash -= 1;
  if (in->pressed & IN_FLASH && me.flash < 8 && !me.dark){
    me.flash = 26;
    audio_effect(SFX_FLASH, 200);
    things_flash();
  }
  if (in->pressed & IN_RADIO) radio_next();
  /* By day somebody learns to drift, and somebody listens to it. */
  if (st.stage >= 9 && g_ticks % 16 == 0 && c->slide && car_stage(c)) radio_tell("day_2");
  radio_beat();
  hud_beat(in);
  map_beat();
  eye_beat();
  sparks_tick();
}

/* ---- A picture ---- */

void light_of_hour(struct Tint* t, int lamps){
  lamps = lamps * (16 - me.gloom) / 16;
  t->r = (short)fx_min(g_hour.sky.r + g_hour.dusk.r / 2 + g_hour.dawn.r / 2 + lamps, 400);
  t->g = (short)fx_min(g_hour.sky.g + g_hour.dusk.g / 2 + g_hour.dawn.g / 2 + lamps * 4 / 5, 400);
  t->b = (short)fx_min(g_hour.sky.b + g_hour.dusk.b / 2 + g_hour.dawn.b / 2 + lamps * 3 / 5, 400);
}

int in_sight(struct Frame* f, int x, int y, int far){
  struct Camera* c = &f->scene.cam;
  int dx = x - c->x;
  int dy = y - c->y;
  return far < M(12) || BYDIR(dx, c->ahead[0]) + BYDIR(dy, c->ahead[1]) > far / 3;
}

int figure_pose(int fig, int anim){
  struct FigAnim* a = figure_anim(fig, anim);
  return a ? a->frame : 0;
}

int figure_wave(int fig, int anim, int step){
  struct FigAnim* a = figure_anim(fig, anim);
  return a ? a->frame + step % fx_max(a->count, 1) : 0;
}

struct FigureDraw* car_draw(struct Frame* f, struct Car* c, int fig, unsigned lamps, int paint){
  int a[3];
  int r[3];
  int u[3];
  if (f->figures >= DRAWN_FIGURES) return NULL;
  struct FigureDraw* d = &f->figure[f->figures++];
  car_axes(c, a, r, u);
  d->fig = (short)fig;
  d->pose = d->pose2 = 0;
  d->mix = 0;
  d->x = c->lie.x + BYDIR(c->sink, u[0]);
  d->y = c->lie.y + BYDIR(c->sink, u[1]);
  d->z = c->lie.z + BYDIR(c->sink, u[2]);
  for (int k = 0; k < 3; ++k){
    d->ahead[k] = (short)a[k];
    d->right[k] = (short)r[k];
    d->up[k] = (short)u[k];
  }
  d->scale = 256;
  light_of_hour(&d->light, c->lie.sample->light);
  /* However dark it is, one can still make out a car. */
  d->light.r = (short)fx_max((int)d->light.r, 92 - me.gloom * 4);
  d->light.g = (short)fx_max((int)d->light.g, 88 - me.gloom * 4);
  d->light.b = (short)fx_max((int)d->light.b, 96 - me.gloom * 4);
  d->paint = (short)paint;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 200;
  d->lamps = lamps;
  d->parts = 0;
  return d;
}

struct FigureDraw* road_draw(struct Frame* f, int fig, int pose, struct Spot* at, unsigned lamps){
  struct Lie lie;
  int a[3];
  int r[3];
  if (f->figures >= DRAWN_FIGURES) return NULL;
  struct FigureDraw* d = &f->figure[f->figures++];
  road_lie(&lie, at);
  lie_axes(&lie, at->yaw, a, r);
  d->fig = (short)fig;
  d->pose = d->pose2 = (short)pose;
  d->mix = 0;
  d->x = lie.x;
  d->y = lie.y;
  d->z = lie.z;
  for (int k = 0; k < 3; ++k){
    d->ahead[k] = (short)a[k];
    d->right[k] = (short)r[k];
    d->up[k] = (short)lie.up[k];
  }
  d->scale = 256;
  light_of_hour(&d->light, lie.sample->light);
  d->paint = -1;
  d->look = LOOK_PLAIN;
  d->much = 0;
  d->tint = 0;
  d->shine = 60;
  d->lamps = lamps;
  d->parts = 0;
  return d;
}

/* The colour that has been put on: tins are found on the road, the first is as it always was. */
int paint_colour(int tin){
  static short paints[9] = {-1, 0xB52, 0x3BE, 0x5A3, 0xEEE, 0x333, 0x84C, 0xDB4, 0x26F};
  return paints[fx_clamp(tin, 0, 8)];
}

/* Our own car: poses by what it does, lamps by what burns, parts that have been won. */
struct FigureDraw* game_draw_us(struct Frame* f){
  struct Car* c = &me.car;
  unsigned lamps = me.burning & 255;
  if (c->dive > 100) lamps |= SEVEN_LAMP_BRAKE_L | SEVEN_LAMP_BRAKE_R;
  lamps |= SEVEN_LAMP_TAIL_L | SEVEN_LAMP_TAIL_R;
  struct FigureDraw* d = car_draw(f, c, FIG_SEVEN, lamps, paint_colour(st.paint));
  if (!d) return NULL;
  int steer = c->slide ? 0 : c->wheel;
  if (c->sink < -CM(3)){ d->pose2 = SEVEN_LAND; d->mix = (short)fx_min(-c->sink / 60, 256); }
  else if (c->slide){ d->pose2 = c->slide < 0 ? SEVEN_DRIFT_L : SEVEN_DRIFT_R; d->mix = (short)fx_min(fx_abs(c->slip) / 24, 256); }
  else if (steer){ d->pose2 = steer < 0 ? SEVEN_STEER_L : SEVEN_STEER_R; d->mix = (short)fx_abs(steer); }
  d->parts = FIG_PARTS_EXPLICIT | (c->v > SPEED(14) ? SEVEN_PART_WHEEL_SPIN : SEVEN_PART_WHEEL_STILL);
  if (ending_driven() || st.stage >= 9) d->parts |= SEVEN_PART_DRIVEN;
  if (st.lamps > 4) d->parts |= SEVEN_PART_ROOF_BAR;
  if (st.parts & PART_WING && (c->glides || c->air > 6)){
    d->parts |= SEVEN_PART_WING;
    d->pose = SEVEN_WING_FOLD;
    d->pose2 = SEVEN_WING_GLIDE;
    d->mix = (short)fx_min(c->glides * 24, 256);
  }
  if (st.parts & PART_MAGNETS) d->parts |= SEVEN_PART_MAGNETS;
  if (st.parts & PART_SKIRT && c->lie.sample->ground == GROUND_WATER) d->parts |= SEVEN_PART_SKIRT;
  /* Exhaust: the colour of the charge, or blue in overdrive. */
  static short flames[4] = {0, 0xF83, 0x3AF, 0xF4B};
  int colour = c->rushing ? 0xFB5 : c->kick ? 0x4CF : flames[car_stage(c)];
  if (colour) for (int side = 0; side < 2; ++side){
    int spot[3];
    int dir[3];
    int from[3];
    int to[3];
    figure_spot(FIG_SEVEN, 0, SEVEN_TAG_EXHAUST_L + side, spot, dir);
    int length = CM(40) + (g_beats * 7919 + side * 5000 & 0x7FFF) + (c->rushing ? CM(70) : 0);
    for (int k = 0; k < 3; ++k){
      int p = ((d->ahead[k] * spot[0] - d->right[k] * spot[1] + d->up[k] * spot[2]) >> 6);
      from[k] = p + (k == 0 ? d->x : k == 1 ? d->y : d->z);
      to[k] = from[k] - BYDIR(length, d->ahead[k]);
    }
    stroke_add(f, from, to, 20, dimmed(colour, 12));
    stroke_add(f, from, to, 8, 0xFFF);
    glow_add(f, from[0], from[1], from[2], 70, dimmed(colour, 10), GLOW_ROUND, 1);
  }
  return d;
}

void beam_add(struct Frame* f, struct Car* c, int lamps, int out, int reach, unsigned colour){
  if (f->scene.nbeam >= BEAMS_MAX || !lamps) return;
  struct Beam* b = &f->scene.beam[f->scene.nbeam++];
  int back = fx_cos(c->at.yaw) < 0;
  b->edge = c->at.edge;
  b->along = c->at.along + (back ? -M(2) : M(2));
  b->across = c->at.across;
  b->way = back ? -1 : 1;
  b->yaw = (short)fx_turn(back ? ANGLE_HALF : 0, c->at.yaw);
  if (back) b->yaw = (short)-b->yaw;
  b->reach = (short)reach;
  b->wide = (short)(reach / 4);
  b->lamps = (short)lamps;
  b->left_out = (short)out;
  /* By daylight one sees little of them; and more lamps light more road, not the same road more. */
  int light = (g_hour.sky.r + g_hour.sky.g + g_hour.sky.b) / 3 + (g_hour.dusk.r + g_hour.dawn.r) / 6;
  int k = fx_clamp(330 - light, 40, 256) * 4 / fx_max(lamps, 4);
  b->colour = (((colour >> 16 & 255) * k >> 8) << 16) | (((colour >> 8 & 255) * k >> 8) << 8) | ((colour & 255) * k >> 8);
}

/* The mirror above the windscreen: what lies behind us, while somebody is there whom we have to watch. */
void mirror_show(struct Frame* f){
  struct Car* c = &me.car;
  int a[3];
  int r[3];
  int u[3];
  if (f->mirror.on || me.back) return;
  car_axes(c, a, r, u);
  struct Camera* eye_ = &f->mirror.eye;
  f->mirror.on = 1;
  f->mirror.first = me.view != CAMERA_BONNET ? 1 : 0;      /* not our own car */
  eye_->x = c->lie.x - BYDIR(CM(230), a[0]) + BYDIR(CM(145), u[0]);
  eye_->y = c->lie.y - BYDIR(CM(230), a[1]) + BYDIR(CM(145), u[1]);
  eye_->z = c->lie.z - BYDIR(CM(230), a[2]) + BYDIR(CM(145), u[2]);
  for (int k = 0; k < 3; ++k){
    eye_->ahead[k] = (short)-a[k];
    eye_->right[k] = (short)-r[k];
    eye_->up[k] = (short)u[k];
  }
  eye_->focal = MIRROR_FOCAL;
  eye_->edge = c->at.edge;
  eye_->along = c->at.along;
  hud_icon(f, ICON_MIRROR, 104, 20, 0);
}

/* All that a picture shows. */
static void fill_in(struct Frame* f){
  f->figures = f->glows = f->strokes = f->flats = 0;
  f->fade = f->tint_by = f->edges = f->crackle = 0;
  f->effort_most = ending_runs();
  f->mirror.on = 0;
  f->scene.nbeam = 0;
  f->scene.hour = g_hour;
  f->scene.time = g_beats;
  f->scene.old = (unsigned char)me.old;
  f->scene.turn = 0;
  for (int i = 0; i < 256; ++i) f->scene.style[i] = g_style[i];
  for (int i = 0; i < 128; ++i) f->scene.hidden[i] = g_hidden[i];
  f->scene.rush = fx_clamp((me.car.v - SPEED(50)) / (SPEED(38) >> 8), 0, 256);
  eye_place(&f->scene.cam);
  if (gp_runs()){
    gp_draw(f);
    return;
  }
  if (photo_runs()) photo_eye(&f->scene.cam);
  /* A blow: all our lamps go out for a moment and come back flickering, but for one. */
  int blow = me.hurt ? HURT_BEATS - me.hurt : HURT_BEATS;
  if (blow > 34 || (blow > 5 && blow % 9 > 3)) beam_add(f, &me.car, me_lamps(), ~me.burning & ((1 << st.lamps) - 1), me.flash ? 85 : 58, me.old ? 0xB0FFD8 : me.flash ? 0xFFFFFF : 0xFFE6B8);
  if (me.view != CAMERA_BONNET || photo_runs()){
    if (prix_shows() > 0) gp_draw_shown(f, prix_shows());
    else game_draw_us(f);
  }
  if (blow < BURST_BEATS && !photo_runs()){
    int at[3];
    struck_at(at);
    burst_draw(f, at, &me.car.lie, blow);
  }
  if (photo_runs() && f->figures){
    /* The flash falls on whoever is photographed. */
    struct Tint* t = &f->figure[0].light;
    t->r = (short)fx_max((int)t->r, 290);
    t->g = (short)fx_max((int)t->g, 285);
    t->b = (short)fx_max((int)t->b, 275);
    f->scene.rush = 0;
  }
  traffic_draw(f);
  rival_draw(f);
  things_draw(f);
  region_draw(f);
  /* Playback advances in film_beat even while the wall is out of view.
   * Decode the current picture before any band can sample it. */
  if (film_runs() && draw_has_screen(&f->scene)){
    f->effort_most = 1;
    film_draw();
  }
  sparks_draw(f);
  if (photo_runs()){
    f->effort_most = 1;
    photo_draw(f);
    return;
  }
  hud_draw(f);
  stretch_draw(f);
  if (rival_duel() && rival_behind_us(110)){
    mirror_show(f);
    /* What bursts behind us lights up the glass. */
    if (rival_burst() < 11) hud_box(f, MIRROR_X, MIRROR_Y, MIRROR_W, MIRROR_H, 0xCFF, 5 + rival_burst());
  }
  radio_draw(f);
  /* The edges grow dark with speed a little, and when one stands; the last lamp takes everything. */
  f->edges = fx_max(fx_clamp((me.still - STILL_HEARD) * 2 / 3, 0, 256), me.car.rushing ? 60 : 0);
  if (blow < 28) f->edges = fx_max(f->edges, 210 - blow * 15 / 2);
  f->crackle = fx_clamp((me.still - STILL_WORDS) / 2, 0, 90);
  if (me.dark) f->fade = fx_min(me.dark * 16 / DARK_FALLS, 16);
  /* A fall goes dark before the ground comes, and it is light again where one is set down. */
  f->fade = fx_max(f->fade, fx_clamp((me.car.fall - FALL_DARK) * 3 / 2, 0, 16));
  int ago = g_ticks - fetched;
  if (fetched && ago >= 0 && ago < 16) f->fade = fx_max(f->fade, 16 - ago);
  if (me.leave) f->fade = fx_min(me.leave * 16 / 24, 16);
  if (me.arrive) f->fade = fx_max(f->fade, me.arrive * 16 / 40);
  if (ending_runs()) ending_draw(f);
}

void game_draw(struct Frame* f){
  fill_in(f);
  sky_follow(&f->scene, g_region.head ? g_region.head->horizon : 0);
}

/* ---- Regions ---- */

int game_enter(int region, int start){
  char path[64];
  char* s = "/overdrive2/data/";
  int n = 0;
  while (*s) path[n++] = *s++;
  s = g_region_file[region];
  while (*s) path[n++] = *s++;
  s = ".road";
  while (*s) path[n++] = *s++;
  path[n] = 0;
  if (region_take(path)) return -1;
  /* From the ring back to the evening: a year has gone by, and everybody is there again. */
  if (region == REGION_COAST && start == 0 && st.year_done && st.stage < 9){
    st.year += 1;
    st.year_done = 0;
    st.rivals = 0;
    for (int i = 0; i < 16; ++i) st.said[i] = 0;
    st.station = 0;
    st.station_region = REGION_COAST;
  }
  st.region = region;
  me.gloom = me.hurt = me.still = me.thrown = left = 0;
  /* Whose last lamp has gone out right at the border keeps one. */
  if (me.dark){
    me.dark = 0;
    me.burning = 1;
  }
  sparks_clear();
  for (int i = 0; i < 256; ++i) g_style[i] = 16;
  for (int i = 0; i < 128; ++i) g_hidden[i] = 0;
  things_open();
  film_open();
  planked = region == REGION_COAST ? region_edge("Corniche.2") : region == REGION_PASS ? region_edge("Missing_Viaduct.0") : NONE;
  /* Where one comes in: a start, or the station one was at. */
  int v = me.car.v;
  int bar = me.car.bar;
  int at = start < 0 ? station_thing(st.station) : NONE;
  for (int i = 0; i < g_region.head->nthing && at < 0; ++i) if (g_region.things[i].kind == THING_START && g_region.things[i].p[0] == fx_max(start, 0)) at = i;
  if (at >= 0){
    struct Spot s;
    thing_spot(at, &s);
    car_place(&me.car, s.edge, s.along, s.across, fx_cos(s.yaw) < 0);
  } else car_place(&me.car, 0, M(8), 0, 0);
  me.car.v = v;
  me.car.bar = bar;
  me.safe = firm = me.car.at;
  fetched = 0;
  me.gear = 1;
  int many = 6;
  for (int i = 0; i < g_region.head->nthing; ++i) if (g_region.things[i].kind == THING_TRAFFIC) many = g_region.things[i].p[5];
  traffic_clear(many);
  rival_open();
  for (int i = 0; i < HUM_COUNT; ++i) audio_hum(i, 0);
  night_open();
  radio_arrive();
  region_opened();
  int hour = night_hour();
  if (region != REGION_HOME && (hour == HOUR_LATE || hour == HOUR_GREY || hour == HOUR_RAIN)) radio_tell_about(g_region_file[region], "_late");
  eye_settle();
  return 0;
}

int game_new(void){
  g_region_file[REGION_COAST] = "coast";
  g_region_file[REGION_CITY] = "city";
  g_region_file[REGION_HARBOUR] = "harbour";
  g_region_file[REGION_FLATS] = "flats";
  g_region_file[REGION_PASS] = "pass";
  g_region_file[REGION_TIDE] = "tide";
  g_region_file[REGION_RING] = "ring";
  g_region_file[REGION_HOME] = "coast";    /* the same lane, driven the other way */
  save_new();
  me.burning = 15;
  g_station_ago = 1;
  if (radio_load()) return -1;
  me.gear = 1;
  return 0;
}

int game_begin(int anew){
  if (anew){
    save_new();
    if (game_enter(REGION_COAST, 0)) return -1;
    /* The eye flies to the car only from beside it, not from where the last night has stopped. */
    if (fx_abs(left_from.x - me.car.lie.x) + fx_abs(left_from.y - me.car.lie.y) > M(40)) flight = 0;
  }
  me.scene = 0;
  me.burning = (1 << st.lamps) - 1;
  me.car.v = 0;
  me.still = 0;
  audio_effect(SFX_STARTER, 220);
  return 0;
}
