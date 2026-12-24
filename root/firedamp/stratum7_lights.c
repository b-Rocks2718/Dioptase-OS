/* Lights that go on burning when Wick is gone, and that something always comes
 * to drink: watch lights, braziers, flares; and the watch that has to be kept.
 * See stratum7.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "spit.h"
#include "flame.h"
#include "game.h"
#include "sound.h"
#include "thing.h"
#include "sight.h"
#include "stratum7.h"

/* ---- Watch lights ---- */

#define WATCHES 40
#define ORB_HIGH 35                  /* cells above the ground: the middle of the glass */

/* A glass on a stand that any fire of his wakes, even an ember, and that can be drunk empty. Whoever stands beside
 * it gets warm, and wakes up there if his own fire goes out later. */
struct Watch {
  int x;                             /* cells: the middle of the glass */
  int y;
  int thing;
  int id;
  int hue;
  int left;                          /* what there is to drink, ticks; 0 while it is dark */
  int age;                           /* ticks it has been burning */
  int round;                         /* one of those behind the gate: it burns when he comes */
  int wakes;                         /* he wakes up here. Not at one that is a part of a riddle */
};
static struct Watch watches[WATCHES];
static int watch_count;

/* Numbers of lights: these are added to a watch light's place in the table, and
 * so on. 0 is none. */
#define LIGHT_WATCH 1
#define LIGHT_BRAZIER 100
#define LIGHT_FLARE 200

/* Its stand is only painted on the wall: he runs past it, and shots go through. */
static void put_stand(int x, int y){
  int w;
  int h;
  int n = look_stamp_number(game_look, "clutter-f");
  unsigned short* cells = land_cells_of(n, &w, &h);
  for (int j = 0; cells && j < h; j++)
    for (int i = 0; i < w; i++){
      int c = cells[j * w + i];
      if (c && c != STAMP_CLEAR) world_wall[(y - h + j << WORLD_SHIFT) + x - w / 2 + i] = CELL_COL(c);
    }
}

#define HINT_WATCH 21

/* It burns in this hue from now on, and is full. */
static void watch_catch(struct Watch* w, int hue){
  if (w->left == 0){
    w->age = 0;
    damp_learnt(HINT_WATCH);
    sound_play(SFX_WHOOSH, 130, 340);
    spark_fire(SPARK_EMBER, w->x << 8, w->y << 8, 18, 500, 0, -120, hue);
  }
  w->hue = hue;
  w->left = WATCH_FULL;
}

/* As it is when he comes, or comes back: dark, except for those of the round, and for the one that he wakes up at. */
static void watch_begins(struct Watch* w){
  w->hue = HUE_CARBON;
  w->left = w->round || saved.rest == REST_THING + w->thing ? WATCH_FULL : 0;
  w->age = WATCH_FULL;
}

/* Drunk empty: a sigh, and a little smoke. */
static void watch_dies(struct Watch* w){
  w->left = 0;
  sound_play(SFX_SLURP, 190, 210);
  spark_burst(SPARK_DUST, w->x << 8, w->y << 8, 12, 300, 0, -80, 40, skin_mix(52, 58, 70, 0), 1);
}

/* Is he beside a glass, so many cells to one side of it at most? */
static int beside(int x, int y, int far){
  return !play.died && num_abs((wick.x >> 8) - x) < far && (wick.y >> 8) > y - 20 && (wick.y >> 8) < y + ORB_HIGH;
}

#define WARMS_FAR 24                 /* cells */
#define WARMS 4                      /* 1/16 points a tick */
#define WARMS_QUIET 150              /* play.fight: it stays below that as long as anybody near sees him */

/* It would do him good to be beside it now, and he is not: glints fly over to him from it, as from all that burns while he is
 * hungry (flame.c). */
#define CALLS_FAR 90                 /* cells */
#define CALLS_EVERY 9                /* ticks */
#define CALLS_FLIES 34
#define CALLS_FAST 9                 /* a glint loses an eighth of its speed in each tick (spark.c): so it is nearly with him in the end */
static void light_calls(int x, int y, int hue){
  int dx = (wick.x >> 8) - x;
  int dy = (wick.y >> 8) - y;
  if (play.time % CALLS_EVERY || play.died || play.held || num_abs(dx) > CALLS_FAR || num_abs(dy) > CALLS_FAR) return;
  if (!play.ember && (play.flame > game_most() * 3 / 4 || play.fight < WARMS_QUIET)) return;
  spark_add(SPARK_GLINT, x << 8, y << 8, dx * 256 / CALLS_FAST, dy * 256 / CALLS_FAST, CALLS_FLIES, fire_tone(hue, 6), 1 + SPARK_ADD);
}

void light_warms(int x, int y, int hue){
  if (!beside(x, y, WARMS_FAR)){
    light_calls(x, y, hue);
    return;
  }
  if (play.ember) flame_gain(12);
  if (play.flame >= game_most() || play.fight < WARMS_QUIET) return;
  play.flame = num_min(play.flame + WARMS, game_most());
  if (play.time % 5 == 0) spark_fire(SPARK_GLINT, x << 8, y << 8, 1, 120, (wick.x - (x << 8)) / 16, (wick.y - (y << 8)) / 16, hue);
}

/* It tells the map whether it burns, gets its strength back as long as nobody drinks, and catches from whatever
 * fire comes close. */
#define WATCH_NEAR 13                /* cells to each side: he touches it */
static void tend_watch(struct Watch* w){
  thing_send(w->id, w->left > 0);
  if (!game_near(w->x << 8, w->y << 8, 90)) return;
  flame_offer(w->x, w->y);
  if (!w->left) thing_glint(w->x - 3 << 8, w->y - 4 << 8, w->x);
  if (w->left){
    w->age++;
    if (w->left < WATCH_FULL && play.time % 3 == 0) w->left++;
    if (play.time % 11 == 0) spark_fire(SPARK_EMBER, (w->x << 8) + num_spread(700), (w->y - 5) << 8, 1, 90, 0, -110, w->hue);
  }
  /* His own fire lights it, thrown or carried. */
  for (int i = 0; i < SPITS; i++){
    struct Spit* s = &spits[i];
    if (s->side != SPIT_OURS || num_abs((s->x >> 8) - w->x) > 12 || num_abs((s->y >> 8) - w->y) > 14) continue;
    if (w->left == 0 || w->hue != s->hue) watch_catch(w, s->hue);
    w->left = WATCH_FULL;
  }
  if (w->left == 0 && beside(w->x, w->y, WATCH_NEAR)) watch_catch(w, saved.hue);
  if (w->left) light_warms(w->x, w->y, w->hue);
  if (w->left && w->wakes && beside(w->x, w->y, WARMS_FAR)) game_wakes_at(w->thing);
  /* And so does what burns around it. */
  if (w->left == 0 && play.time % 8 == 0){
    int c = world_at(w->x + num_spread(9), w->y + num_spread(9));
    if (CELL_MAT(c) == FLAME) watch_catch(w, COL_HUE(CELL_COL(c)));
  }
}

/* Its flame, which is the smaller the less there is left in it. */
static void draw_watch(struct Watch* w){
  int x = w->x << 8;
  int y = w->y << 8;
  if (!w->left || !game_near(x, y, 130)) return;
  int full = 90 + num_min(w->left, w->age * 6) * 166 / WATCH_FULL;
  int waver = num_sin(play.time * 31 + w->x * 9) + num_sin(play.time * 53 + w->y) >> 8;
  if (game_near(x, y, 16)){
    skin_open();
    for (int k = 4; k >= 0; k--) skin_ball(x + (num_sin(play.time * 27 + k * 190 + w->x) * k >> 8), y + 900 - k * 420, (1250 - k * 210) * full >> 8, SKIN_FIRE(w->hue, 6 - k));
    skin_layer = 2;
    skin_ball(x, y + 700, 700 * full >> 8, SKIN_FIRE(w->hue, 7));
    skin_close(0);
  }
  fire_lamp(x, y, 14 + (18 * full >> 8), w->hue, (1080 + waver * 5) * full >> 8);
  dark_shine(x, y, w->hue, 0);
}

/* ---- Everything that burns by itself ---- */

int light_where(int light, int* x, int* y, int* hue){
  if (light >= LIGHT_FLARE){
    struct Spit* s = &spits[light - LIGHT_FLARE];
    *x = s->x;
    *y = s->y;
    *hue = s->hue;
    return s->side == SPIT_OURS && s->way == FLY_STICK && s->life > 8 && !s->vx && !s->vy;
  }
  if (light >= LIGHT_BRAZIER) return flame_brazier(light - LIGHT_BRAZIER, x, y, hue);
  if (light < LIGHT_WATCH) return 0;
  struct Watch* w = &watches[light - LIGHT_WATCH];
  *x = w->x << 8;
  *y = w->y << 8;
  *hue = w->hue;
  return w->left;
}

int light_near(int x, int y, int range){
  int best = 0;
  int least = range;
  int lx;
  int ly;
  int hue;
  for (int i = 0; i < watch_count + BRAZIERS + SPITS; i++){
    int light = i < watch_count ? LIGHT_WATCH + i : i < watch_count + BRAZIERS ? LIGHT_BRAZIER + i - watch_count : LIGHT_FLARE + i - watch_count - BRAZIERS;
    if (!light_where(light, &lx, &ly, &hue)) continue;
    int dx = num_abs(lx - x) >> 8;
    int dy = num_abs(ly - y) >> 8;
    if (dx > least || dy > least) continue;
    int far = num_length(dx, dy);
    if (far >= least) continue;
    least = far;
    best = light;
  }
  return best;
}

void light_drink(int light, int ticks){
  int x;
  int y;
  int hue;
  if (!light_where(light, &x, &y, &hue)) return;
  if (light >= LIGHT_FLARE) spits[light - LIGHT_FLARE].life = num_max(spits[light - LIGHT_FLARE].life - ticks, 1);
  else if (light >= LIGHT_BRAZIER) flame_brazier_drink(light - LIGHT_BRAZIER, ticks * 3);
  else {
    struct Watch* w = &watches[light - LIGHT_WATCH];
    w->left -= ticks;
    if (w->left <= 0) watch_dies(w);
  }
}

void light_feed(int light, int hue){
  if (light >= LIGHT_WATCH && light < LIGHT_BRAZIER) watch_catch(&watches[light - LIGHT_WATCH], hue);
}

int light_round(int n){
  for (int i = 0; i < watch_count; i++) if (watches[i].round && n-- == 0) return LIGHT_WATCH + i;
  return 0;
}

int light_out(int n, int* x, int* y){
  for (int i = 0; i < watch_count; i++){
    if (!watches[i].round || watches[i].left || n--) continue;
    *x = watches[i].x;
    *y = watches[i].y;
    return 1;
  }
  return 0;
}

/* ---- The watch ---- */

/* In one room the watch has to be kept: as long as a light burns there time goes
 * on, the more lights the faster; when all are out it runs back. Gloomlings come
 * for them, more and more. */
#define VIGIL_LONG 2900              /* ticks, with one light */
#define VIGIL_MOST 6                 /* gloomlings at once */
struct Vigil {
  int x;                             /* the room, cells */
  int y;
  int w;
  int h;
  int time;                          /* 0 .. VIGIL_LONG */
  int on;
  int bells;                         /* quarters that have been rung */
  int wait;                          /* ticks until the next one comes */
  int dial_x;                        /* 1/256 cells: the clock on its wall, 0 if there is none */
  int dial_y;
  int hand;                          /* where its hand is by now, it lags behind a little */
};
static struct Vigil vigil;

int lights_watched(void){ return vigil.time * 256 / VIGIL_LONG; }

/* How many of them are in that room already. They come out of its ceiling, so only its sides count. */
static int gloomlings_in(struct Vigil* v){
  int n = 0;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind && thing_same(b->kind->name, "gloomling") && (b->x >> 8) > v->x && (b->x >> 8) < v->x + v->w) n++;
  }
  return n;
}

/* The clock goes on or runs back, and the next gloomling comes when it is time. Once round, all that are still
 * there burst, and orange is free. */
static void tick_vigil(void){
  struct Vigil* v = &vigil;
  if (!v->w || hue_is_back(HUE_CARBON) || v->time >= VIGIL_LONG) return;
  int x = wick.x >> 8;
  int y = wick.y >> 8;
  int inside = x > v->x && x < v->x + v->w && y > v->y && y < v->y + v->h;
  int lit = 0;
  for (int i = 0; i < watch_count; i++){
    struct Watch* w = &watches[i];
    if (w->left && w->x > v->x && w->x < v->x + v->w && w->y > v->y && w->y < v->y + v->h) lit++;
  }
  if (inside) damp_stays("goal-0");
  if (!v->on){
    if (!inside || !lit) return;
    v->on = 1;
    v->wait = 200;
    sound_play(SFX_BELL, 200, 200);
  }
  if (!inside && !lit && v->time == 0){
    v->on = 0;
    v->bells = 0;
    return;
  }
  v->time = lit ? v->time + num_min(lit, 2) : num_max(v->time - 3, 0);
  if (inside && lit) game_alarm();
  if (v->time * 4 / VIGIL_LONG > v->bells){
    v->bells++;
    sound_play(SFX_BELL, 230, 200 + v->bells * 26);
  }
  if (--v->wait <= 0){
    v->wait = 190 - v->time * 80 / VIGIL_LONG;
    if (gloomlings_in(v) < 2 + v->time * (VIGIL_MOST - 2) / VIGIL_LONG){
      /* Out of the ceiling, away from him. */
      int side = x > v->x + v->w / 2 ? 0 : v->w / 2;
      beast_spawn("gloomling", v->x + 24 + side + num_random(v->w / 2 - 48) << 8, v->y + 20 << 8);
    }
  }
  if (v->time < VIGIL_LONG) return;
  sound_play(SFX_BELL, 256, 330);
  for (int i = 0; i < BEASTS; i++)
    if (beasts[i].kind && thing_same(beasts[i].kind->name, "gloomling") && game_near(beasts[i].x, beasts[i].y, 60)) beast_harm(&beasts[i], 999, HUE_CARBON, beasts[i].x, beasts[i].y, 0, 0);
  hue_free(HUE_CARBON);
}

/* The clock on the wall: once round is one watch. Its hand is a brushstroke, and
 * so is what it has already been through. */
#define DIAL_R 3600                  /* 1/256 cells */
static void draw_dial(void){
  struct Vigil* v = &vigil;
  if (!v->dial_x || !game_near(v->dial_x, v->dial_y, 30)) return;
  int goal = hue_is_back(HUE_CARBON) ? TURN : v->time * TURN / VIGIL_LONG;
  v->hand = num_toward(v->hand, goal, 9);
  int a = 768 + v->hand;
  int c = num_cos(a);
  int s = num_sin(a);
  skin_open();
  for (int i = 0; i * TURN / 24 < v->hand; i++){
    int at = 768 + i * TURN / 24;
    skin_ball(v->dial_x + (num_cos(at) * (DIAL_R >> 4) >> 8), v->dial_y + (num_sin(at) * (DIAL_R >> 4) >> 8), i % 6 ? 200 : 380, SKIN_FIRE(HUE_CARBON, i % 6 ? 4 : 6));
  }
  skin_layer = 2;
  skin_limb(v->dial_x - (c >> 3), v->dial_y - (s >> 3), 360, v->dial_x + c / 2, v->dial_y + s / 2, 300, SKIN_COAL);
  skin_limb(v->dial_x + c / 2, v->dial_y + s / 2, 300, v->dial_x + c * 5 / 8, v->dial_y + s * 5 / 8, 100, v->on ? SKIN_FIRE(HUE_CARBON, 5) : SKIN_COAL);
  skin_ball(v->dial_x, v->dial_y, 420, SKIN_COAL);
  skin_close(0);
  if (v->on) fire_lamp(v->dial_x, v->dial_y, 12, HUE_CARBON, 200 + v->hand / 2);
}

/* ---- Where those who drink come from ---- */

/* A place out of which gloomlings come as long as something burns by itself not
 * too far away: out of the gloom below it if there is any, or else out of the
 * wall. */
#define BROODS 16
#define BROOD_SMELLS 330             /* cells */
#define BROOD_REST 210               /* ticks between two */
struct Brood {
  int x;                             /* cells */
  int y;
  int most;                          /* so many at once */
  int wait;
};
static struct Brood broods[BROODS];
static int brood_count;

/* While something burns near enough, and there are not too many of them about, the next one climbs out; but never
 * into the light. */
static void tick_brood(struct Brood* p){
  if (!game_near(p->x << 8, p->y << 8, 190) || play.died || home_is_on()) return;
  if (!light_near(p->x << 8, p->y << 8, BROOD_SMELLS)){
    p->wait = num_max(p->wait, 70);
    return;
  }
  if (--p->wait > 0) return;
  p->wait = 40;
  int n = 0;
  for (int i = 0; i < BEASTS; i++)
    if (beasts[i].kind && thing_same(beasts[i].kind->name, "gloomling") && num_abs((beasts[i].x >> 8) - p->x) < 340 && num_abs((beasts[i].y >> 8) - p->y) < 240) n++;
  int top = dark_surface(p->x, p->y - 30, 130);
  int y = top < 0 ? p->y : top;
  if (n >= p->most || light_at(p->x, y - 6) > 70) return;
  struct Beast* b = beast_spawn("gloomling", p->x << 8, y - 8 << 8);
  if (!b) return;
  p->wait = BROOD_REST + num_random(90);
  if (top < 0) return;
  b->vx = num_spread(300);
  b->vy = -900;
  sound_play(SFX_SPLASH, 90, 240);
  spark_burst(SPARK_DUST, p->x << 8, top << 8, 10, 600, 0, -200, 34, skin_mix(20, 34, 48, 0), 2);
}

/* ---- All of it ---- */

void lights_begin(void){
  watch_count = 0;
  brood_count = 0;
  vigil.w = 0;
  vigil.dial_x = 0;
  vigil.hand = 0;
  vigil.time = 0;
  vigil.on = 0;
  vigil.bells = 0;
}

int lights_thing(struct Thing* t, int number){
  if (thing_same(t->kind, "watch")){
    if (watch_count >= WATCHES) return 1;
    struct Watch* w = &watches[watch_count++];
    w->x = t->x;
    w->y = land_floor(t->x, t->y - 16) - ORB_HIGH;
    put_stand(w->x, w->y + ORB_HIGH);
    w->thing = number;
    w->id = t->value;
    w->round = thing_same(t->word, "round");
    w->wakes = !w->round && !w->id;
    watch_begins(w);
    return 1;
  }
  if (thing_same(t->kind, "dial")){
    vigil.dial_x = t->x << 8;
    vigil.dial_y = t->y << 8;
    return 1;
  }
  if (thing_same(t->kind, "vigil")){
    vigil.x = t->x;
    vigil.y = t->y;
    vigil.w = t->value << TILE_SHIFT;
    vigil.h = t->more << TILE_SHIFT;
    return 1;
  }
  if (thing_same(t->kind, "brood")){
    if (brood_count >= BROODS) return 1;
    struct Brood* p = &broods[brood_count++];
    p->x = t->x;
    p->y = t->y;
    p->most = t->value;
    p->wait = 60 + brood_count * 20;
    return 1;
  }
  return 0;
}

/* Those at which he wakes up say so to whoever looks at them. */
void lights_enter(void){
  for (int i = 0; i < watch_count; i++) if (watches[i].wakes) sight_says(watches[i].thing, land_says("watch-0", 0));
}

/* A watch that has been kept to its end stays kept: orange is free then, even if he has not taken it yet. */
void lights_rest(void){
  for (int i = 0; i < watch_count; i++) watch_begins(&watches[i]);
  if (vigil.time < VIGIL_LONG) vigil.time = 0;
  vigil.on = 0;
  vigil.bells = 0;
}

void lights_tick(void){
  for (int i = 0; i < watch_count; i++) tend_watch(&watches[i]);
  for (int i = 0; i < brood_count; i++) tick_brood(&broods[i]);
  tick_vigil();
}

void lights_draw(void){
  draw_dial();
  for (int i = 0; i < watch_count; i++) draw_watch(&watches[i]);
}
