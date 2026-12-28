/* Plays the game on the development machine by a script: the same beats and the same picture as on
 * the machine, without a display, without time.
 *
 *   play [-root OVERDRIVE2] [-pics DIR] [-save DIR] [-hear] [-bands] SCRIPT
 *
 * One command a line, # begins a remark:
 *   day                       give the car all parts and open the roads by daylight
 *   trial N SKILL [GRIP] [DRIFT]  run from a timing line here, record or a bot skill
 *   enter REGION [START]        coast, city ...; the first is entered by itself
 *   place EDGE ALONG [ACROSS] [back]    metres; by the name of the edge or its number
 *   hold KEYS SECONDS           keys: w s a d, _ drift, ^ overdrive, q e shunt, f flash, z look back
 *   press KEYS                  for one beat; also m map, p pause, r radio, and in pages u j h l ! (enter)
 *   title                       the program as it starts: the title over the last night
 *   auto SECONDS [SPEED] [ACROSS]       somebody drives who only follows the road; m/s, metres
 *   to EDGE [ALONG]             the same until that place is reached (at most two minutes)
 *   go EDGE ALONG [SPEED]       the same by one who looks and knows the way over all junctions (way.c): round
 *                               other cars, slower into bends, gliding over gaps, through mesh with a shunt;
 *                               also ends where another region begins (at most four minutes)
 *   leave REGION START [SPEED]  the same to the exit that leads there, and through it
 *   gaps                        every gap in the roads here: how fast one must be to get over
 *   monkey MINUTES SEED         somebody drives anywhere and presses anything; says what must not be
 *   finds START [SPEED]         the same to everything that can be found here: a table of what was taken;
 *                               START: where he comes in again who has got into another region
 *   wait SECONDS
 *   hour NAME                   day dusk blue night rain snow dawn
 *   set WHAT NUMBER             parts lamps speed bar view, others (how many cars), night (HOUR_* of night.h);
 *                               bits: beaten, and in the glove box tapes cards tins
 *   shot NAME                   a picture, twice as large
 *   film N [ACT]                one every N beats, f0000.png ...; 0 stops; only while the rival does its ACT
 *   album NAME N                photograph N of the album (photo.h)
 *   tell                        where the car is and how it goes
 *   trace N                     1: say every road that is come to on the way to a place
 *   bot SKILL SECONDS [SEED]    somebody plays: careful, middling, careless (bot.c); until a duel is over
 *   fight SKILL SECONDS         the same until the duel is won, however often one has to begin again
 *   duels SKILL MANY            that many duels from where the rival waits, each until one has won: a table
 *   check REGION BEATS          deterministic headless run for REGION, or a race on gp_NAME; prints its checksum
 *   cost 5 [LESS] ... cost    count what the pictures between the two cost
 *   gp ...                    the Grand Prix (bot_gp.c)
 *   expect WHAT ...             clock N | flag N | ghost 0/1/2 | edge NAME | over SPEED | lamps N | rival LAMPS | other EDGE (where the
 *                               rival is) | photo N | met BIT | parts BITS | across FROM TO (metres) :
 *                               else say so and end with 1 */
#include "host.h"
#include "../../game.h"
#include "../../check.h"
#include "../../rival.h"
#include "../../thing.h"
#include "bot.h"
#include "../../course.h"
#include "../../menu.h"
#include "../../save.h"
#include "../../night.h"
#include "../../stretch.h"
#include "../../traffic.h"
#include "../../plat.h"
#include "../../texture.h"
#include "../../things.h"
#include "../../photo.h"
#include "../../gp.h"
#include "../../span.h"
#include "way.h"

extern int stand_in_tell;

static char pics[400] = ".";
static struct Frame frame;
static unsigned short picture[VIEW_W * VIEW_H];
static unsigned short depth[VIEW_W * VIEW_H];
static int film_every;
static int film_act = -1;            /* only while the rival does this */
static int film_count;
static int failures;
static int line_number;

int region_take(char* path){
  int bytes = 0;
  void* file = plat_map_file(path, &bytes);
  return region_take_over(file, bytes);
}

/* The whole picture at once, or (-bands) prepared and in eight bands, as the crew on the machine draws it: both must
 * give the same points. */
static int bands;
static void paint(void){
  int edges[9] = {0, 21, 60, 85, 108, 124, 150, 190, VIEW_H};
  int next = 0, all;
  g_pic = picture;
  g_deep = depth;
  if (!bands){
    picture_draw(&frame, 0, VIEW_H);
    return;
  }
  draw_prepare(&frame, 0, 8, edges, &next, &all);
  for (int i = 0; i < 8; ++i){
    draw_band_is(i);
    picture_draw(&frame, edges[i], edges[i + 1]);
  }
}

/* The picture of this moment as a file. */
static void shoot(char* path){
  course_draw(&frame);
  paint();
  if (path) host_png(path, picture, VIEW_W, VIEW_H, 2);
}

/* What pictures cost: counted on this machine, weighed by what the same things take on the other (profiles of the emulator,
 * 27 December). It leaves out what is the same in every picture. */
static int cost_half;                /* only the 118 rows in the middle: one of two views, one above the other */
static int cost_every, cost_less, cost_sum[8], cost_most, cost_n, cost_at;
static char cost_where[64];
#define COST_BINS 128                /* fifty metres of a lap each: the dearest picture that was taken there */
static int cost_bin[COST_BINS];
static void cost_beat(void){
  if (!cost_every || g_beats % cost_every) return;
  course_draw(&frame);
  frame.reduction = cost_less;
  memset(&g_count, 0, sizeof g_count);
  if (cost_half){
    g_pic = picture;
    g_deep = depth;
    picture_draw(&frame, 59, 177);
  } else paint();
  frame.reduction = 0;
  struct DrawCount* c = &g_count;
  int all = (c->pixels * 40 + c->lost * 14 + c->shown * 1300 + c->corners * 170 + c->faces * 200) / 1000;
  int n[8] = {c->chunks - c->poor, c->poor, c->corners, c->faces, c->shown, c->pixels, c->lost, all};
  for (int i = 0; i < 8; ++i) cost_sum[i] += n[i];
  ++cost_n;
  if (gp_runs()){
    int bin = fx_clamp(g_racers[0].at / M(50), 0, COST_BINS - 1);
    cost_bin[bin] = fx_max(cost_bin[bin], all);
  }
  if (all <= cost_most) return;
  cost_most = all;
  cost_at = me.car.at.along >> 16;
  sprintf(cost_where, "%s", region_name(g_region.edges[me.car.at.edge].name));
}

/* After every beat: the next picture of a film; a photograph, if one has been taken in it. */
static void after_beat(void){
  cost_beat();
  if (film_every && (film_act < 0 || g_rival.act == film_act) && (photo_runs() ? photo_runs() % film_every == 0 : g_ticks % film_every == 0)){
    char path[600];
    sprintf(path, "%s/f%04d.png", pics, film_count++);
    shoot(path);
  }
  if (!photo_wanted()) return;
  course_draw(&frame);
  g_pic = picture;
  g_deep = depth;
  picture_draw(&frame, 0, VIEW_H);
  photo_develop(picture);
}

static void beat(int held, int pressed){
  struct Input in;
  memset(&in, 0, sizeof in);
  in.held = held;
  in.pressed = pressed;
  course_beat(&in);
  after_beat();
}

static int keys(char* s){
  int k = 0;
  for (; *s; ++s)
    k |= *s == 'w' ? IN_GAS : *s == 's' ? IN_BRAKE : *s == 'a' ? IN_LEFT : *s == 'd' ? IN_RIGHT : *s == '_' ? IN_DRIFT : *s == '^' ? IN_RUSH
       : *s == 'm' ? IN_MAP : *s == 'p' ? IN_MENU : *s == 'r' ? IN_RADIO : *s == 'u' ? IN_UP : *s == 'j' ? IN_DOWN : *s == 'l' ? IN_RIGHT : *s == 'h' ? IN_LEFT : *s == '!' ? IN_OK : *s == 'q' ? IN_SHUNT_L : *s == 'e' ? IN_SHUNT_R : *s == 'f' ? IN_FLASH : *s == 'z' ? IN_BACK : *s == 'c' ? IN_CAMERA : 0;
  return k;
}

/* A number with a point, in 1/65536. */
static int number(char* s){
  int minus = *s == '-';
  if (*s == '-' || *s == '+') ++s;
  int whole = 0, part = 0, scale = 1;
  while (*s >= '0' && *s <= '9') whole = whole * 10 + *s++ - '0';
  if (*s == '.') for (++s; *s >= '0' && *s <= '9' && scale < 10000; ++s){ part = part * 10 + *s - '0'; scale *= 10; }
  int v = whole * 65536 + part * 65536 / scale;
  return minus ? -v : v;
}

static int edge_of(char* s){
  int e = region_edge(s);
  return e >= 0 ? e : *s >= '0' && *s <= '9' ? atoi(s) : -1;
}

/* The one who only follows the road, as keys that are held for parts of beats: the game sees a hand
 * like any other. */
static void follow(int speed, int across){
  struct Drive d;
  struct Input in;
  drive_follow(&me.car, &d, across, speed);
  memset(&in, 0, sizeof in);
  in.held = (d.gas ? IN_GAS : 0) | (d.brake ? IN_BRAKE : 0);
  in.turn = d.steer ? d.steer : 1;
  game_beat(&in);
  after_beat();
}

/* `trace 1`: say each edge that is come to on the way; `trace 2`: and how the goal is approached. */
static int traces;

/* The same, but one who looks: round ordinary cars, as fast as the bends allow, gliding where there is no
 * road, with the old lamps on where a road is only there in their light, round what stands in the way or
 * through it if it is mesh; and in the lane that leads on where way_find has been told to go. `want`: how
 * far right of the middle one would like to be. */
static void look_and_drive(int speed, int want){
  struct Car* c = &me.car;
  struct Drive d;
  struct Input in;
  int back = fx_cos(c->course) < 0;
  int left = -(c->lie.left_side - CM(130));
  int right = c->lie.right_side - CM(130);
  int across = fx_clamp(want, left, right);
  int shunt = 0, rush = 0;
  int from, to, most;
  int side;
  if (way_lane(c, &from, &to, &most)){
    speed = fx_min(speed, most);
    left = fx_min(fx_max(left, from), right);
    right = fx_max(fx_min(right, to), left);
    across = fx_clamp(across, left, right);
  }
  /* What stands on the road, the nearest first: past it on the side with more room, through mesh if one
   * cannot. What stands behind it counts only as far as it leaves us that side. */
  int nblock = g_region.head->nblock;
  int lo = left, hi = right;
  for (int n = 0; n < nblock; ++n){
    int i = back ? nblock - 1 - n : n;
    struct Block* b = &g_region.blocks[i];
    if (b->edge != c->at.edge || (b->thing >= 0 && st.thing[st.region * THINGS_MAX + b->thing] & 1) || b->low > UNITS_PER_M || b->kind == BLOCK_LIGHT) continue;
    int gap = FROM_UNITS(b->along) - c->at.along;
    if (back) gap = -gap;
    if (gap < -M(4) - FROM_UNITS(b->half) || gap > (b->wide > UNITS_PER_M * 2 ? M(240) : M(70) + FROM_UNITS(b->half))) continue;
    int l = FROM_UNITS(b->across - b->wide) - CM(130), r = FROM_UNITS(b->across + b->wide) + CM(130);
    if (across < l || across > r) continue;
    if (b->kind == BLOCK_MESH && st.parts & PART_SHUNT){
      if (gap > 0 && gap < c->v * 9) shunt = (c->at.across > FROM_UNITS(b->across)) != back ? -1 : 1;
      continue;
    }
    if (l < lo && r > hi){
      if (b->kind == BLOCK_BREAKS) rush = 1;
      continue;
    }
    if (r > hi || (l >= lo && across - l < r - across)) hi = across = l;
    else lo = across = r;
    if (gap < 20 * fx_abs(across - c->at.across)) speed = fx_min(speed, SPEED(26));
  }
  /* A fence of mesh beside us, and the way goes on behind it. */
  for (int i = 0; i < g_region.head->nblock && st.parts & PART_SHUNT; ++i){
    struct Block* b = &g_region.blocks[i];
    if (b->edge != c->at.edge || b->kind != BLOCK_MESH || (b->thing >= 0 && st.thing[st.region * THINGS_MAX + b->thing] & 1)) continue;
    int off = fx_abs(FROM_UNITS(b->along) - c->at.along), at = FROM_UNITS(b->across);
    if (off < FROM_UNITS(b->half) && (c->at.across > at) != (across > at) && fx_abs(c->at.across - at) < CM(420)) shunt = (across < at) != back ? -1 : 1;
  }
  /* The others: of the places across the road that are left, the one with the most room ahead; the one we are
   * in is worth thirty metres, and so are four metres nearer to where something waits for us. */
  int best = across, room = -1, slow = 0;
  for (int k = 0; k < 9; ++k){
    int there = k ? lo + (hi - lo) / 8 * k : across;
    int free = M(130), v = 0;
    if (there < lo || there > hi) continue;
    for (int i = 0; i < OTHERS; ++i){
      if (!others[i].there) continue;
      int gap = road_gap(&c->at, &others[i].car.at, &side);
      int off = c->at.across + (back ? -side : side) - there;
      if (gap == ROAD_FAR || gap < -M(7) || gap > M(130) || fx_abs(off) > CM(270)) continue;
      if (gap < free){
        free = fx_max(gap, 0);
        v = others[i].car.v;
      }
    }
    int worth = free + (fx_abs(there - c->at.across) < CM(120) ? M(30) : 0) - fx_abs(there - across) * (want ? 8 : 2);
    if (worth <= room) continue;
    room = worth;
    best = there;
    slow = free < M(120) ? v + SPEED(1) + free / 125 : 0;
  }
  across = best;
  if (slow) speed = fx_min(speed, slow);
  speed = fx_min(speed, drive_most(c, PULL(30)));
  if (c->lie.sample->ground == GROUND_WATER) speed = fx_max(speed, SPEED(46));
  drive_follow(c, &d, across, speed);
  /* Over to another lane with a will. */
  int over = fx_clamp((across - c->at.across) / 600, want ? -180 : -90, want ? 180 : 90);
  d.steer = fx_clamp(d.steer + (back ? -over : over), -256, 256);
  memset(&in, 0, sizeof in);
  in.held = (c->v < speed ? IN_GAS : 0) | (c->v > speed + SPEED(4) ? IN_BRAKE : 0) | (c->air > 4 ? IN_DRIFT : 0);
  int until;
  int next = way_next(c, &until);
  if (g_region.edges[c->at.edge].flags & EDGE_OLD || (next >= 0 && until < 34 && g_region.edges[next].flags & EDGE_OLD)) in.held |= IN_FLASH;
  if (rush) in.held |= IN_RUSH;
  /* Whoever has run into something backs out of it. */
  static int stuck;
  stuck = stuck > 0 ? stuck - 1 : fx_abs(c->v) < SPEED(2) && !me.dark && !me.leave ? stuck - 1 : 0;
  if (stuck < -40) stuck = 100;
  if (stuck > 0){
    in.held = IN_BRAKE;
    in.turn = 1;
  }
  in.pressed = shunt < 0 ? IN_SHUNT_L : shunt > 0 ? IN_SHUNT_R : 0;
  in.turn = d.steer ? d.steer : 1;
  game_beat(&in);
  after_beat();
}

/* Slow down and turn round in the road; at most twelve seconds. */
static void turn_round(void){
  int was = fx_cos(me.car.course) < 0;
  for (int i = 0; i < 720 && !me.dark; ++i){
    struct Input in;
    int now = fx_cos(me.car.course);
    if ((now < 0) != was && fx_abs(now) > DIR_ONE * 7 / 8) return;
    memset(&in, 0, sizeof in);
    in.held = me.car.v > SPEED(9) ? IN_BRAKE : IN_GAS | IN_RIGHT;
    in.turn = 1;
    if (me.car.v <= SPEED(9)) in.turn = 256;
    game_beat(&in);
    after_beat();
  }
}

/* Drive to a place over all junctions, if need be after turning round. 0; 1: another region has begun on
 * the way; -1: no way, or it takes longer than four minutes. */
static int go(int edge, int along, int across, int speed, int through){
  int region = st.region;
  int on = -1, ways = -1, parts = st.parts, turned = 0, said = -1;
  for (int i = 0; i < 60 * 400; ++i){
    if (st.region != region) return 1;
    int near = me.car.at.edge == edge && fx_abs(me.car.at.along - along) < M(3);
    if (near && !through) return 0;
    if (me.car.at.edge != on || ways < 0 || parts != st.parts){
      on = me.car.at.edge;
      parts = st.parts;
      ways = way_find(&me.car, edge, along);
      if (traces && said != on) printf("    %d s: %s %d m%s, %d m/s, lamps %d%s\n", i / 60, region_name(g_region.edges[on].name), me.car.at.along >> 16, fx_cos(me.car.course) < 0 ? " back" : "", me.car.v * 60 >> 16, me_lamps(), ways < 0 ? ", no way" : "");
      said = on;
      if (ways < 0 && i > 60 * 100) return -1;
    }
    if (ways >= 0 && way_turns(&me.car) && !me.car.air && (!turned || i > turned + 60 * 4)){
      turn_round();
      turned = fx_max(i, 1);
      on = -1;
      continue;
    }
    int burning = me_lamps();
    if (traces > 1 && me.car.at.edge == edge && fx_abs(me.car.at.along - along) < M(200) && i % 10 == 0) printf("      at %d m, %d cm right, %d cm up, %d m/s, wants %d cm\n", me.car.at.along >> 16, me.car.at.across / 655, me.car.at.over / 655, me.car.v * 60 >> 16, across / 655);
    look_and_drive(speed, me.car.at.edge == edge && fx_abs(me.car.at.along - along) < M(140) + 4 * fx_abs(across - me.car.at.across) ? across : 0);
    if (traces && me_lamps() < burning) printf("    %d s: a lamp goes out at %s %d m, %d cm right, %d cm up, %d m/s, did %x\n", i / 60, region_name(g_region.edges[me.car.at.edge].name), me.car.at.along >> 16, me.car.at.across / 655, me.car.at.over / 655, me.car.v * 60 >> 16, me.car.did);
  }
  return -1;
}

/* Drive over a gap from seventy metres before it at a speed; 1 if we get over. */
static int leap(int edge, int from, int to, int back, int speed){
  int came = 0;                      /* on that edge */
  car_place(&me.car, edge, M(back ? to + 70 : from - 70), 0, back);
  road_cross(&me.car.at);
  me.car.v = speed;
  me.burning = 15;
  me.dark = me.hurt = me.arrive = me.leave = 0;
  for (int i = 0; i < 60 * 12; ++i){
    struct Drive d;
    struct Input in;
    drive_follow(&me.car, &d, 0, speed);
    me.car.v = me.car.air ? me.car.v : speed;
    memset(&in, 0, sizeof in);
    in.held = IN_GAS | (st.parts & PART_WING && me.car.air > 4 ? IN_DRIFT : 0);
    in.turn = d.steer ? d.steer : 1;
    game_beat(&in);
    if (me.car.fall) return 0;
    came |= me.car.at.edge == edge;
    if (came && (me.car.at.edge != edge || (back ? me.car.at.along < M(from - 12) : me.car.at.along > M(to + 12)))) return 1;
  }
  return 0;
}

/* Every gap of the region, both ways: from what speed on one gets over it, without the wing and with it. */
static void gaps(void){
  int parts = st.parts;
  for (int e = 0; e < g_region.head->nedge; ++e){
    struct Edge* g = &g_region.edges[e];
    struct Sample* p = &g_region.samples[g->first];
    if (g->flags & EDGE_OLD) continue;
    for (int i = 0; i < g->count; ++i){
      if (p[i].ground != GROUND_NOTHING) continue;
      int from = i;
      while (i < g->count && p[i].ground == GROUND_NOTHING) ++i;
      printf("  %s %d..%d m:", region_name(g->name), from * SAMPLE_M, i * SAMPLE_M);
      for (int wing = 0; wing < 2; ++wing) for (int back = 0; back < 2; ++back){
        st.parts = wing ? parts | PART_WING : parts & ~PART_WING;
        int v = 25;
        while (v <= 90 && !leap(e, from * SAMPLE_M, i * SAMPLE_M, back, SPEED(v))) v += 5;
        if (v <= 90) printf(" %s%s from %d m/s", wing ? "wing " : "", back ? "back" : "there", v);
        else printf(" %s%s never", wing ? "wing " : "", back ? "back" : "there");
      }
      printf("\n");
    }
  }
  st.parts = parts;
}

/* Drive to everything that lies about in this region: what was got. Whoever comes through an exit on the
 * way begins again where he came in. */
static int finds(int speed, int start){
  static char* kinds[5] = {"cassette", "lamp", "valve", "paint", "postcard"};
  int missed = 0;
  int region = st.region;
  for (int i = 0; i < g_region.head->nthing; ++i){
    struct Thing* t = &g_region.things[i];
    if (t->kind != THING_PICK) continue;
    unsigned char* taken = &st.thing[region * THINGS_MAX + i];
    int before = g_ticks;
    struct Edge* on = &g_region.edges[t->edge];
    int ways = 0;
    for (int k = 0; k < LINKS; ++k) ways += (on->link[0][k].edge >= 0) + (on->link[1][k].edge >= 0);
    if (!ways){
      printf("  %s %d at %s: no road leads there, something else does\n", kinds[t->p[0]], t->p[1], region_name(on->name));
      continue;
    }
    int end = 0;
    me.car.bar = M(1);               /* full, for the old lamps */
    if (traces) printf("   to %s %d:\n", kinds[t->p[0]], t->p[1]);
    for (int again = 0; again < 3 && !(*taken & 1); ++again){
      end = go(t->edge, FROM_UNITS(t->along), FROM_UNITS(t->across), again ? speed / 2 : speed, 0);
      for (int k = 0; k < 30 && !end; ++k) look_and_drive(speed, FROM_UNITS(t->across));
      if (st.region != region){
        game_enter(region, start);
        traffic_clear(0);
        t = &g_region.things[i];
      }
    }
    printf("  %s %d at %s %d m, %d cm right, %d cm up: %s after %d s\n", kinds[t->p[0]], t->p[1], region_name(g_region.edges[t->edge].name), t->along / UNITS_PER_M,
           t->across * 25 / 64, t->over * 25 / 64, *taken & 1 ? "taken" : end < 0 ? "NO WAY" : "passed by", (g_ticks - before) / 60);
    missed += !(*taken & 1);
  }
  return missed;
}

/* Who is there and what he or she does. */
static void tell_rival(void){
  struct Rival* r = &g_rival;
  if (!r->who) return;
  printf("  rival %d: phase %d, %s %d m, %d cm across, at %d %d, %d m/s, lamps %d of %d, act %d for %d, warns %d, we are %d m ahead, %d cm to its right%s\n", r->who, r->phase, region_name(g_region.edges[r->car.at.edge].name),
         r->car.at.along >> 16, r->car.at.across / 655, r->car.lie.x >> 16, r->car.lie.y >> 16, r->car.v * 60 / 65536, r->lamps, r->most, r->act, r->act_beats, r->warn, r->gap == ROAD_FAR ? 9999 : r->gap / 65536, r->aside / 655, r->car.stun ? ", stunned" : "");
}

static void tell(void){
  struct Car* c = &me.car;
  struct Lie* l = &c->lie;
  printf("beat %d: %s %d.%d m, %d cm right, %d cm up, %d m/s, course %d nose %d, at %d %d %d%s%s%s, lamps %d, bar %d\n", g_ticks, region_name(g_region.edges[c->at.edge].name),
         c->at.along >> 16, (c->at.along & 65535) * 10 >> 16, c->at.across / 655, c->at.over / 655, c->v * 60 / 65536, fx_turn(0, c->course) * 360 / 65536, fx_turn(0, c->at.yaw) * 360 / 65536,
         l->x >> 16, l->y >> 16, l->z >> 16, c->air ? ", in the air" : "", c->fall ? ", falling" : "", c->slide ? ", drifting" : "", me_lamps(), c->bar * 100 >> 16);
  tell_rival();
}

/* Plays until the duel is over or time is up: 1 won, 0 not yet, -1 all our lamps are out. */
static int bot_says;
static int bot(int beats, int stop){
  int began = 0;
  for (int i = 0; i < beats; ++i){
    struct Input in;
    int ours = me_lamps(), theirs = g_rival.lamps, act = g_rival.act, for_ = g_rival.act_beats;
    bot_beat(&in);
    game_beat(&in);
    if (bot_says && me_lamps() < ours) printf("  %d s: we lose a lamp at %s %d m, %d cm across, %d m/s, did %x; it did %d for %d, we were %d dm ahead, %d cm to its right\n", g_ticks / 60, region_name(g_region.edges[me.car.at.edge].name),
                                               me.car.at.along >> 16, me.car.at.across / 655, me.car.v * 60 / 65536, me.car.did, act, for_, g_rival.gap == ROAD_FAR ? 9999 : g_rival.gap / 6554, g_rival.aside / 655);
    if (bot_says && g_rival.lamps < theirs) printf("  %d s: it loses a lamp, act %d for %d, %d left\n", g_ticks / 60, act, for_, g_rival.lamps);
    after_beat();
    if (rival_duel()) began = 1;
    if (stop && began && g_rival.phase == PHASE_BEATEN) return 1;
    if (stop == 1 && me.dark) return -1;
  }
  return 0;
}

/* Many duels one after the other, and what came of them. */
static void duels(char* skill, int many){
  int won = 0, lost = 0, open = 0, time = 0, lamps = 0, left = 0;
  for (int k = 0; k < many; ++k){
    st.rivals = 0;
    if (st.region == REGION_COAST) st.parts &= ~PART_SHUNT;    /* it is what she gives */
    rival_open();
    g_seed = 1000 + k * 17;
    bot_skill(skill, k);
    struct Spot s = g_rival.car.at;
    int back = fx_cos(s.yaw) < 0;
    car_place(&me.car, s.edge, s.along + (back ? M(100) : -M(100)), 0, back);
    me.car.v = SPEED(45);
    me.car.bar = 0;
    me.burning = (1 << st.lamps) - 1;
    me.dark = me.hurt = me.thrown = 0;
    int before = g_ticks;
    int end = bot(60 * 300, 1);
    if (end > 0){ won += 1; time += g_ticks - before; lamps += me_lamps(); }
    else if (end < 0){ lost += 1; left += g_rival.lamps; }
    else open += 1;
    g_rival.phase = PHASE_WAITS;
  }
  printf("%s: %d won (%d s, %d.%d lamps left), %d lost (rival had %d.%d left), %d undecided, of %d\n", skill, won, won ? time / won / 60 : 0, won ? lamps / won : 0, won ? lamps * 10 / won % 10 : 0,
         lost, lost ? left / lost : 0, lost ? left * 10 / lost % 10 : 0, open, many);
}

static void not_so(char* what){
  printf("NOT SO in line %d at beat %d: %s\n", line_number, g_ticks, what);
  failures += 1;
}

/* ---- Somebody who does anything ---- */

static unsigned dice;
static int any(int n){ return (int)(fx_rand(&dice) >> 8) % n; }

static int monkey_faults;
static void odd(char* what){
  if (monkey_faults++ < 40){
    printf("ODD at beat %d in %s: %s\n", g_beats, g_region_file[st.region] ? g_region_file[st.region] : "?", what);
    tell();
  }
}

/* What must hold after every beat, whatever anybody does. */
static void sane(void){
  struct Car* c = &me.car;
  static int rest, x, y;
  if (c->at.edge < 0 || c->at.edge >= g_region.head->nedge){ odd("no such road"); return; }
  if (c->at.along < -M(2) || c->at.along > edge_length(c->at.edge) + M(2)) odd("beyond the end of the road");
  if (fx_abs(c->at.across) > M(700)) odd("far beside the road");
  if (me.burning >> st.lamps || st.lamps > LAMPS_MOST) odd("more lamps than there are");
  if (fx_abs(c->v) > SPEED(140)) odd("too fast");
  if (g_rival.who && (g_rival.car.at.edge < 0 || g_rival.car.at.edge >= g_region.head->nedge)) odd("the rival is nowhere");
  /* Nobody may be held at one place, scenes and pages aside, longer than it takes the lamps to go out. */
  if (fx_abs(c->lie.x - x) + fx_abs(c->lie.y - y) > M(12)){
    x = c->lie.x;
    y = c->lie.y;
    rest = 0;
  } else if (++rest == 60 * 100) odd("a hundred seconds at one place");
}

/* All keys at random, but mostly on the gas, for some beats. */
static void fumble(int beats){
  int held = IN_GAS, left = 0;
  while (beats-- > 0){
    int pressed = 0;
    if (left-- <= 0){
      left = 4 + any(50);
      held = any(10) ? IN_GAS : any(2) ? IN_BRAKE : 0;
      int way = any(5);
      held |= way == 0 ? IN_LEFT : way == 1 ? IN_RIGHT : 0;
      held |= any(4) ? 0 : IN_DRIFT;
      held |= any(5) ? 0 : IN_RUSH;
      held |= any(12) ? 0 : IN_BACK;
      held |= any(5) ? 0 : IN_FLASH;
      static int taps[14] = {IN_SHUNT_L, IN_SHUNT_R, IN_SHUNT_L, IN_SHUNT_R, IN_FLASH, IN_FLASH, IN_RADIO, IN_CAMERA, IN_MAP, IN_MENU, IN_OK, IN_UP, IN_DOWN, IN_OK};
      pressed = held | (any(2) ? taps[any(14)] : 0);
    }
    beat(held, pressed);
    sane();
    /* Every so often it is drawn, whatever it is. */
    if (any(400) == 0) shoot(0);
  }
}

/* MINUTES of a night by somebody who drives to places at random and fumbles at the keys in between. */
static void monkey(int minutes, int seed){
  dice = seed * 2654435u + 77;
  int until = g_beats + minutes * 3600;
  while (g_beats < until && monkey_faults < 40){
    int n = g_region.head->nthing;
    struct Thing* t = n ? &g_region.things[any(n)] : 0;
    /* Out of whatever page is open. */
    for (int k = 0; k < 6; ++k) beat(0, any(2) ? IN_MENU : IN_OK);
    for (int k = 0; k < 40; ++k) beat(IN_GAS, 0);
    if (t && t->edge >= 0 && t->edge < g_region.head->nedge && any(3)) go(t->edge, FROM_UNITS(t->along), FROM_UNITS(t->across), SPEED(30 + any(60)), any(2));
    fumble(60 * (3 + any(25)));
  }
  printf("monkey %d: %d minutes, region %s, stage %d, rivals %x, parts %x, lamps %d, year %d: %d odd things\n", seed, minutes, g_region_file[st.region] ? g_region_file[st.region] : "?", st.stage, st.rivals, st.parts, st.lamps, st.year, monkey_faults);
  failures += monkey_faults;
}

static void command(char* line){
  char w[6][100];
  for (int i = 0; i < 6; ++i) w[i][0] = 0;
  int n = sscanf(line, "%99s %99s %99s %99s %99s %99s", w[0], w[1], w[2], w[3], w[4], w[5]);
  if (n < 1 || w[0][0] == '#') return;
  char path[600];
  if (!strcmp(w[0], "day")){
    extern void day_setup(void);
    day_setup();
    if (!strcmp(w[1], "flags"))
      for (int i = 0; i < STRETCHES; ++i) st.stretch[i] = 1;
  } else if (!strcmp(w[0], "trial")){
    extern int day_run(int number, char* skill, int pull, int drift, void (*picture)(void));
    if (day_run(atoi(w[1]),w[2],n > 3 ? atoi(w[3]) : 36,n > 4 ? atoi(w[4]) : 0,after_beat))
      not_so("day trial did not finish: check region, line number and route");
  } else if (!strcmp(w[0], "cost")){  /* cost 5: count what is drawn, every 5 x 6 beats; cost: say how much it was; cost 5 8: at the lowest detail; cost 5 8 1: half the rows */
    if (w[1][0]){ cost_every = atoi(w[1]) * 6; memset(cost_bin, 0, sizeof cost_bin); cost_less = atoi(w[2]); cost_half = atoi(w[3]); memset(cost_sum, 0, sizeof cost_sum); cost_most = cost_n = 0; }
    else {
      int n = cost_n ? cost_n : 1;
      printf("  %d pictures: %d near and %d far pieces, %d corners, %d faces, %d of them seen, %d points, %d hidden; about %d.%02d million instructions, at most %d.%02d at %s %d m\n", cost_n, cost_sum[0] / n, cost_sum[1] / n, cost_sum[2] / n, cost_sum[3] / n, cost_sum[4] / n, cost_sum[5] / n, cost_sum[6] / n,
             cost_sum[7] / n / 1000, cost_sum[7] / n / 10 % 100, cost_most / 1000, cost_most / 10 % 100, cost_where, cost_at);
      for (int k = 0; k < 6 && gp_runs(); ++k){
        int best = 0;
        for (int i = 1; i < COST_BINS; ++i) if (cost_bin[i] > cost_bin[best]) best = i;
        if (cost_bin[best]) printf("    %d.%02d at %d to %d m of the lap\n", cost_bin[best] / 1000, cost_bin[best] / 10 % 100, best * 50, best * 50 + 50);
        cost_bin[best] = 0;
      }
      cost_every = 0;
    }
  } else if (!strcmp(w[0], "gp")){
    extern char* gp_command(char w[6][100], int n, void (*after)(void));
    char* wrong = gp_command(w, n, after_beat);
    if (wrong) not_so(wrong);
  } else if (!strcmp(w[0], "enter")){
    int r = 0;
    while (r < REGIONS && strcmp(g_region_file[r], w[1])) ++r;
    if (!strcmp(w[1], "home")) r = REGION_HOME;
    if (r == REGIONS || game_enter(r, atoi(w[2]))){ printf("no region %s\n", w[1]); exit(2); }
  } else if (!strcmp(w[0], "place")){
    int e = edge_of(w[1]);
    if (e < 0){ printf("no road %s\n", w[1]); exit(2); }
    car_place(&me.car, e, number(w[2]), number(w[3]), !strcmp(w[4], "back"));
    me.safe = me.car.at;
  } else if (!strcmp(w[0], "hold")) for (int i = number(w[2]) * 60 >> 16, k = keys(w[1]), first = 1; i > 0; --i, first = 0) beat(k, first ? k : 0);
  else if (!strcmp(w[0], "press")) beat(keys(w[1]), keys(w[1]));
  else if (!strcmp(w[0], "wait")) for (int i = number(w[1]) * 60 >> 16; i > 0; --i) beat(0, 0);
  else if (!strcmp(w[0], "auto")) for (int i = number(w[1]) * 60 >> 16; i > 0; --i) follow(w[2][0] ? number(w[2]) / 60 : CRUISE, number(w[3]));
  else if (!strcmp(w[0], "to")){
    int e = edge_of(w[1]), at = number(w[2]), i = 0;
    if (e < 0){ printf("no road %s\n", w[1]); exit(2); }
    for (; i < 7200 && !(me.car.at.edge == e && me.car.at.along >= at); ++i) follow(CRUISE, 0);
    if (i == 7200) not_so("did not get there");
  } else if (!strcmp(w[0], "go")){
    int e = edge_of(w[1]);
    if (e < 0){ printf("no road %s\n", w[1]); exit(2); }
    if (go(e, number(w[2]), 0, w[3][0] ? number(w[3]) / 60 : CRUISE, 0) < 0){ not_so("did not get there"); tell(); }
  } else if (!strcmp(w[0], "leave")){
    int r = 0, i = 0;
    while (r < REGIONS && strcmp(g_region_file[r], w[1])) ++r;
    if (!strcmp(w[1], "home")) r = REGION_HOME;
    while (i < g_region.head->nthing && !(g_region.things[i].kind == THING_EXIT && g_region.things[i].p[0] == r && g_region.things[i].p[1] == atoi(w[2]))) ++i;
    if (i == g_region.head->nthing){ not_so("no such exit"); return; }
    struct Thing* t = &g_region.things[i];
    if (go(t->edge, FROM_UNITS(t->along), 0, w[3][0] ? number(w[3]) / 60 : CRUISE, 1) != 1){ not_so("did not get out"); tell(); }
  } else if (!strcmp(w[0], "gaps")) gaps();
  else if (!strcmp(w[0], "monkey")) monkey(atoi(w[1]), atoi(w[2]));
  else if (!strcmp(w[0], "finds")){
    if (finds(w[2][0] ? number(w[2]) / 60 : CRUISE, atoi(w[1]))) not_so("something could not be taken");
  } else if (!strcmp(w[0], "hour")){ if (hour_set(&g_hour, w[1])) not_so("no such hour"); }
  else if (!strcmp(w[0], "set")){
    int v = number(w[2]) >> 16;
    if (!strcmp(w[1], "parts")) st.parts = v;
    else if (!strcmp(w[1], "lamps")){ st.lamps = v; me_mend(); }
    else if (!strcmp(w[1], "burning")) me.burning = v;
    else if (!strcmp(w[1], "speed")) me.car.v = number(w[2]) / 60;
    else if (!strcmp(w[1], "bar")) me.car.bar = v * 65536 / 100;
    else if (!strcmp(w[1], "view")) me.view = fx_clamp(v, 0, CAMERAS - 1);
    else if (!strcmp(w[1], "night")){ night_force(v, 1); night_beat(); }
    else if (!strcmp(w[1], "beaten")) st.rivals = v;
    else if (!strcmp(w[1], "tapes")) st.cassettes = v;
    else if (!strcmp(w[1], "cards")) st.postcards = v;
    else if (!strcmp(w[1], "tins")) st.paints = v;
    else if (!strcmp(w[1], "others")) traffic_clear(v);
    else printf("set what? %s\n", w[1]);
  } else if (!strcmp(w[0], "shot")){ sprintf(path, "%s/%s.png", pics, w[1]); shoot(path); }
  else if (!strcmp(w[0], "album")){
    sprintf(path, "%s/%s.png", pics, w[1]);
    host_png(path, g_album + fx_clamp(atoi(w[2]), 0, PHOTOS - 1) * PHOTO_WIDE * PHOTO_HIGH, PHOTO_WIDE, PHOTO_HIGH, 6);
  }
  else if (!strcmp(w[0], "film")){
    film_every = atoi(w[1]);
    film_act = w[2][0] ? atoi(w[2]) : -1;
  }
  else if (!strcmp(w[0], "trace")) traces = atoi(w[1]);
  else if (!strcmp(w[0], "tell")) tell();
  else if (!strcmp(w[0], "bot")){
    if (bot_skill(w[1], atoi(w[3]))) not_so("no such player");
    int end = bot(number(w[2]) * 60 >> 16, 1);
    printf("bot %s: %s\n", w[1], end > 0 ? "won" : end < 0 ? "lost" : "goes on");
  } else if (!strcmp(w[0], "fight")){
    if (bot_skill(w[1], 1)) not_so("no such player");
    int before = g_ticks, home = st.region, end = 0, times = 0;
    while (end < 1 && g_ticks - before < (number(w[2]) >> 16) * 60){
      if (st.region != home){ not_so("the rival is in another region"); break; }
      if (g_rival.phase == PHASE_BEATEN){ end = 1; break; }
      if (!rival_duel() && g_rival.who){
        /* To the place where it waits; whoever has been beaten stands there by himself. */
        struct Spot s = g_rival.car.at;
        if (go(s.edge, s.along, 0, CRUISE, 0) < 0) break;
        if (g_rival.phase == PHASE_BEATEN) continue;     /* the way there may have been the duel */
      }
      times += 1;
      end = bot(60 * 40, 2);
      while (end < 1 && rival_duel()) end = bot(60 * 10, 2);
    }
    if (end < 1) not_so("the duel was not won");
    printf("fight %s: %d s, %d times\n", w[1], (g_ticks - before) / 60, times);
  } else if (!strcmp(w[0], "title")){ if (course_open()) not_so("cannot open the title"); }
  else if (!strcmp(w[0], "duels")){
    bot_says = !strcmp(w[3], "say");
    duels(w[1], atoi(w[2]));
    bot_says = 0;
  } else if (!strcmp(w[0], "check")){
    int r = 0;
    while (r < REGION_HOME && strcmp(g_region_file[r], w[1])) ++r;
    int beats = atoi(w[2]);
    int track = 0;
    while (track < TRACKS && strcmp(g_tracks[track].file, w[1])) ++track;
    if (track < TRACKS){
      unsigned race = check_prix(track, beats);
      if (!race){ printf("check failed for %s\n", w[1]); exit(2); }
      printf("overdrive2: %s %d %08x\n", w[1], beats, race);
      return;
    }
    if (r >= REGION_HOME || beats <= 0){ printf("no region %s\n", w[1]); exit(2); }
    unsigned sum = check_run(r, beats);
    if (!sum){ printf("check failed for %s\n", w[1]); exit(2); }
    printf("overdrive2: %s %d %08x\n", g_region_file[r], beats, sum);
  }
  else if (!strcmp(w[0], "expect")){
    if (!strcmp(w[1], "edge")){ if (me.car.at.edge != edge_of(w[2])) not_so(line); }
    else if (!strcmp(w[1], "over")){ if (me.car.v * 60 < number(w[2])) not_so(line); }
    else if (!strcmp(w[1], "lamps")){ if (me_lamps() != atoi(w[2])) not_so(line); }
    else if (!strcmp(w[1], "across")){ if (me.car.at.across < number(w[2]) || me.car.at.across > number(w[3])) not_so(line); }
    else if (!strcmp(w[1], "rival")){ if (g_rival.lamps != atoi(w[2])) not_so(line); }
    else if (!strcmp(w[1], "other")){ if (!g_rival.who || g_rival.car.at.edge != edge_of(w[2])) not_so(line); }
    else if (!strcmp(w[1], "photo")){ if (!(st.photos >> atoi(w[2]) & 1)) not_so(line); }
    else if (!strcmp(w[1], "met")){ if (!met(atoi(w[2]))) not_so(line); }
    else if (!strcmp(w[1], "parts")){ if ((st.parts & atoi(w[2])) != atoi(w[2])) not_so(line); }
    else if (!strcmp(w[1], "clock")){ if (stretch_active() != atoi(w[2])) not_so(line); }
    else if (!strcmp(w[1], "flag")){ if (!stretch_won(atoi(w[2]))) not_so(line); }
    else if (!strcmp(w[1], "ghost")){ if (stretch_replay() != atoi(w[2])) not_so(line); }
    else printf("expect what? %s\n", w[1]);
  } else { printf("line %d: unknown command: %s\n", line_number, w[0]); failures += 1; }
}

int main(int argc, char** argv){
  char* script = 0;
  char path[600];
  for (int i = 1; i < argc; ++i){
    if (!strcmp(argv[i], "-root")) host_root = argv[++i];
    else if (!strcmp(argv[i], "-save")) host_saves = argv[++i];
    else if (!strcmp(argv[i], "-pics")) sprintf(pics, "%s", argv[++i]);
    else if (!strcmp(argv[i], "-hear")) stand_in_tell = 1;
    else if (!strcmp(argv[i], "-bands")) bands = 1;
    else script = argv[i];
  }
  if (!host_saves){
    /* Nights of a script are its own and begin empty. */
    static char* written[4] = {"save0.dat", "save1.dat", "photos.dat", "prix.dat"};
    char old[420];
    for (int i = 0; i < 4; ++i){
      sprintf(old, "%s/%s", pics, written[i]);
      remove(old);
    }
    host_saves = pics;
  }
  fx_init();
  glow_init();
  figures_load();
  if (pictures_load("/overdrive2/data/pictures.tex")){ printf("no pictures under %s\n", host_root); return 2; }
  if (bands && draw_pool()) return 2;
  if (draw_init() || picture_init() || icons_load("/overdrive2/data/icons.dat")) return 2;
  game_new();
  if (game_enter(REGION_COAST, 0)){ printf("no coast under %s\n", host_root); return 2; }
  void* f = script ? fopen(script, "r") : 0;
  if (!f){ printf("play [-root DIR] [-pics DIR] SCRIPT\n"); return 2; }
  int n = fread(path, 1, 0, f);
  (void)n;
  char line[400];
  int at = 0;
  char c;
  while (fread(&c, 1, 1, f) == 1){
    if (c == '\n' || at == 399){
      line[at] = 0;
      line_number += 1;
      command(line);
      at = 0;
    } else line[at++] = c;
  }
  line[at] = 0;
  command(line);
  fclose(f);
  if (failures) printf("%d failures\n", failures);
  return failures != 0;
}
