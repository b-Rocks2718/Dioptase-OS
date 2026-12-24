/* What is behind all the shapes: a cold stone with a salamander in it that nobody
 * has ever warmed, in a crust of eight plates. Each plate burns away in the fire of
 * its own hue, and with each it drinks one more light of the hall. When none is
 * left it is not to be fought any more. See stratum7_last.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "spit.h"
#include "flame.h"
#include "mote.h"
#include "game.h"
#include "sound.h"
#include "script.h"
#include "stratum7_last.h"

#define GATHERS 0
#define DRIFTS 1
#define STRIKES 2
#define SPIKES 3
#define BREATHES 4
#define WINCES 5                     /* a plate has just burnt away */
#define SINKS 6                      /* no plate is left */
#define LIES 7

#define CRUST_LIFE 32                /* percent of the whole life that all plates together are worth */
#define SIZE 226                     /* of the painted parts, 256 as painted */
#define RING 25                      /* cells from the middle of the stone to the gem of a plate */
#define BODY 37                      /* and to the outer edge of the crust */
#define HOVERS 65                    /* cells above the floor */
#define MASK_HIGH 62                 /* the middle of its mask, above that of the stone */
#define WINCE 44                     /* ticks for which nothing touches it after a plate has gone */
#define FRONT_STAYS 420              /* ticks it holds the same plate against him if nothing happens */
#define ASKS 30                      /* ticks for which its gem blazes up under other fire */

/* All there is to know about it: where it is, which of the things above it does, for how long already, and what is
 * left of its crust. */
struct Heart {
  int x;                             /* 1/256 cells */
  int y;
  int vx;
  int vy;
  int side;                          /* the way it strikes, -1 or 1 */
  int step;
  int since;
  int pause;                         /* ticks until it attacks again */
  int before;                        /* its last attack */
  int turn;                          /* of the crust, an angle */
  int front;                         /* the plate it holds against him */
  int front_since;
  int plate[8];                      /* points that each still takes */
  int gone[8];                       /* ticks since it burnt away, 0 while it is there */
  int left;                          /* plates */
  int wrong;                         /* blows of a hue that did nothing, since the last that did */
  int asks;                          /* ticks for which the gem in front still blazes up because of them */
  int hit;                           /* ticks since a blow told */
  int aim;                           /* angle of its breath */
  int warmth;
  int near;                          /* he is close enough to warm it */
  int alone;                         /* ticks since he was */
  int reach;                         /* of its hands towards him, 0 .. 256 */
};
static struct Heart heart;

static int looks;                    /* moves */
static int strikes;
static int opens;
static int part_hand;
static int part_stone;
static int part_shell;
static int part_mask;

/* It begins with something else. */
static void step(int what){
  heart.step = what;
  heart.since = 0;
}

/* The way from the stone to a plate, as an angle on the screen; a plate that is not
 * turned is at the top. */
static int way_of(int plate){ return (768 + heart.turn + plate * TURN / HUES) & (TURN - 1); }

/* The way from the stone to Wick, as such an angle. */
static int way_to_him(void){ return num_angle(num_clamp(wick.x - heart.x, -30000, 30000), num_clamp(wick.y - heart.y, -30000, 30000)); }

/* It turns another plate towards him, one of those that are left. */
static void next_front(void){
  int was = heart.front;
  heart.front_since = 0;
  if (heart.left) do heart.front = (heart.front + 3) % HUES; while (heart.gone[heart.front]);
  if (heart.front == was && heart.left) return;
  if (heart.left) sound_play(SFX_SOCKET, 150, 200 + heart.front * 22);
}

/* ---- What it does ---- */

#define STRIKE_LANDS 33              /* tick of the move at which the hand is down */
#define STRIKE_FROM 32               /* cells beside its heart that are in reach */
#define STRIKE_TO 146

/* A hand comes down on the side where he is, and a wave runs on from there. */
static void strike(void){
  int s = heart.side;
  int x = heart.x + s * (104 << 8);
  if (heart.since == 5) sound_play(SFX_WARN, 240, 170);
  if (heart.since < STRIKE_LANDS - 10){
    /* It leans after him as long as the hand goes up. */
    int goal = num_clamp(wick.x - s * (94 << 8), last.x0 + 50 << 8, last.x1 - 50 << 8);
    heart.vx = num_clamp((goal - heart.x) / 16, -760, 760);
  } else heart.vx = heart.vx * 3 / 4;
  if (heart.since == STRIKE_LANDS - 7) sound_play(SFX_WHOOSH, 240, 150);
  if (heart.since == STRIKE_LANDS){
    game_shake(2200);
    game_stop(3);
    sound_play(SFX_BLAST, 230, 160);
    sound_play(SFX_GLASS, 200, 140);
    hall_ring(x, 256);
    hall_wave(x + s * (30 << 8), s, 190, 9);
    drops_bleed(x, last.floor - 4 << 8, 20, 1300);
  }
  if (heart.since >= STRIKE_LANDS - 1 && heart.since < STRIKE_LANDS + 5){
    int far = (wick.x - heart.x) * s >> 8;
    if (far > STRIKE_FROM && far < STRIKE_TO && wick.y > heart.y - (14 << 8)) flame_hurt(17, x, heart.y);
  }
  if (act_over(strikes, heart.since)) step(DRIFTS);
}

/* Splinters of black ice grow out of the glass in two rows, the second in the
 * gaps of the first. */
#define SPLINTERS 9
#define SPLINTER_STEP 48             /* cells */
#define SPLINTER_WARNS 46
#define SPLINTER_STAYS 24
#define SPLINTER_HIGH 50
#define ROW_LATER 44                 /* ticks from the first row to the second */
static int splinter_x;               /* 1/256 cells: the middle one of the first row */
static int splinter_time;            /* ticks since the first row was announced, 0 if there is none */

/* Where number i of a row grows, 1/256 cells. */
static int splinter_at(int row, int i){ return splinter_x + (i - SPLINTERS / 2) * (SPLINTER_STEP << 8) + row * (SPLINTER_STEP << 7); }

/* How far a row has come up, 0 .. 256. */
static int splinter_part(int row){
  int t = splinter_time - row * ROW_LATER - SPLINTER_WARNS;
  if (t < 0) return 0;
  if (t < 5) return t * 51;
  if (t < SPLINTER_STAYS) return 256;
  return num_max(256 - (t - SPLINTER_STAYS) * 20, 0);
}

/* Rings on the glass announce each row; then it shoots up, and sinks again. */
static void tick_splinters(void){
  if (!splinter_time) return;
  splinter_time++;
  for (int row = 0; row < 2; row++){
    int t = splinter_time - row * ROW_LATER;
    if (t > 0 && t < SPLINTER_WARNS && t % 12 == 1) for (int i = 0; i < SPLINTERS; i += 2) hall_ring(splinter_at(row, i), 70 + t * 2);
    if (t == SPLINTER_WARNS){
      sound_play(SFX_ICE, 240, 180);
      sound_play(SFX_GLASS, 160, 240);
      game_shake(900);
    }
    int part = splinter_part(row);
    if (part < 60) continue;
    for (int i = 0; i < SPLINTERS; i++) if (num_abs(wick.x - splinter_at(row, i)) < 2300 && wick.y > (last.floor << 8) - SPLINTER_HIGH * part) flame_hurt(13, splinter_at(row, i), last.floor << 8);
  }
  if (splinter_time > ROW_LATER + SPLINTER_WARNS + SPLINTER_STAYS + 14) splinter_time = 0;
}

/* Threads where they are going to be, and then the splinters themselves. */
static void draw_splinters(void){
  if (!splinter_time) return;
  for (int row = 0; row < 2; row++){
    int part = splinter_part(row);
    int t = splinter_time - row * ROW_LATER;
    for (int i = 0; i < SPLINTERS; i++){
      int x = splinter_at(row, i);
      if (x >> 8 < last.x0 + 4 || x >> 8 > last.x1 - 4 || !game_near(x, last.floor << 8, 20)) continue;
      if (t > 0 && t < SPLINTER_WARNS){
        /* A pale thread shows where each will be. */
        unsigned tone = shade_dimmed(fire_tone(HUE_DAMP, 7), 40 - t / 2);
        for (int k = 0; k < SPLINTER_HIGH; k += 4) dark_dot((x >> 8) + (k * 5 + t & 1), last.floor - k - (t & 3), tone);
        continue;
      }
      if (part < 8) continue;
      int y = last.floor << 8;
      int high = SPLINTER_HIGH * part;
      skin_open();
      /* Three shards, and light that runs along an edge of each. */
      for (int k = -1; k <= 1; k++){
        int up = high * (k ? 5 : 8) / 8;
        int lean = k * 1300 + (i * 37 % 5 - 2) * 130;
        skin_layer = k ? 1 : 2;
        skin_limb(x + k * 800, y, 860, x + k * 800 + lean, y - up, 280, SKIN_FIRE(HUE_DAMP, k ? 2 : 3));
        skin_layer = 3;
        for (int j = 1; j < 14; j++) skin_dot(x + k * 800 + lean * j / 14 - 500 + j * 24, y - up / 14 * j, SKIN_FIRE(HUE_DAMP, j > 9 ? 7 : 6));
      }
      skin_close(0);
      if (part > 200 && !(i & 1)) fire_lamp(x, y - 5000, 9, HUE_DAMP, 600);
    }
  }
}

/* It draws a breath, and him with it; what it breathes out comes in three fans. */
#define DRAWS 58                     /* ticks */
#define FANS 3
#define FAN_LATER 26
#define FAN 7                        /* bolts */
static void breathe(void){
  int mx = heart.x;
  int my = heart.y - (46 << 8);
  heart.vx = heart.vx * 7 / 8;
  if (heart.since == 2) sound_play(SFX_SLURP, 240, 140);
  if (heart.since < DRAWS){
    int pull = wick.x < mx ? 1 : -1;
    sound_loop(LOOP_WIND, 230);
    if (wick.mode == HERO_FLIES) wick.vx = num_clamp(wick.vx + pull * 30, -900, 900);
    else if (wick.mode == HERO_HOLDS && wick.ny < -150) wick.run = num_clamp(wick.run + pull * 84, -700, 700);
    for (int i = 0; i < 3; i++){
      int a = num_random(TURN);
      int r = 60 + num_random(90);
      int x = mx + (num_cos(a) >> 4) * r;
      int y = my + (num_sin(a) >> 4) * r;
      if (y >> 8 < last.floor) spark_add(SPARK_GLINT, x, y, (mx - x) / 17, (my - y) / 17, 16, fire_tone(HUE_DAMP, 5), 1 + (i & 1) + SPARK_ADD);
    }
    if (heart.since == DRAWS - 22) sound_play(SFX_WARN, 240, 200);
    return;
  }
  int t = heart.since - DRAWS;
  if (t % FAN_LATER == 0 && t / FAN_LATER < FANS){
    int n = t / FAN_LATER;
    if (n == 0) heart.aim = num_angle(num_clamp(wick.x - mx, -30000, 30000), num_clamp(wick.y - my, -30000, 30000));
    else heart.aim += num_clamp(num_turn(heart.aim, num_angle(num_clamp(wick.x - mx, -30000, 30000), num_clamp(wick.y - my, -30000, 30000))), -70, 70);
    sound_play(SFX_SPAT, 230, 170);
    sound_play(SFX_CHOIR, 150, 120 + n * 14);
    for (int i = 0; i < FAN; i++){
      /* The second fan goes through the gaps of the first. */
      int a = heart.aim + (i * 2 - FAN + 1 + (n & 1)) * 34;
      struct Spit* s = spit_add(SPIT_THEIRS, FLY_STRAIGHT, HUE_DAMP, mx + (num_cos(a) >> 1), my + (num_sin(a) >> 1), num_cos(a) * 9 >> 6, num_sin(a) * 9 >> 6, 9, 240);
      s->colour = SKIN_FIRE(HUE_DAMP, 6);
      s->size = 700;
      s->glow = 8;
    }
  }
  if (t > FANS * FAN_LATER + 10) step(DRIFTS);
}

/* Between two attacks it keeps beside him. Then it does one of the things it can, but not the last one again. */
static void drift(void){
  /* It follows him from the side it is on. */
  int off = heart.x > wick.x ? 78 << 8 : -(78 << 8);
  int goal = num_clamp(wick.x + off, last.x0 + 60 << 8, last.x1 - 60 << 8);
  heart.vx += num_clamp((goal - heart.x) / 30 - heart.vx, -22, 22);
  heart.vx = num_clamp(heart.vx, -420, 420);
  if (--heart.pause > 0) return;
  heart.pause = 56 + heart.left * 6;
  heart.side = wick.x > heart.x ? 1 : -1;
  int next = heart.before;
  while (next == heart.before) next = STRIKES + num_random(3);
  if (next == SPIKES){
    splinter_time = 1;
    splinter_x = wick.x;
  }
  heart.before = next;
  step(next);
}

/* ---- The crust ---- */

/* One more lamp of the hall goes out, and what was in it goes there. */
static void drink_lamp(int n){
  int x;
  int y;
  int lamp = n & 1 ? 7 - n / 2 : n / 2;
  hall_lamp(lamp, &x, &y);
  for (int i = 0; i < 26; i++) spark_add(SPARK_GLINT, x + num_spread(900), y + num_spread(900), (heart.x - x) / (40 + i), (heart.y - y) / (40 + i), 38 + i, fire_tone(HUE_DAMP, 6), 1 + (i & 1) + SPARK_ADD);
  sound_play(SFX_SLURP, 200, 200);
  hall_drunk(n + 1);
}

static int notes[8] = {256, 288, 323, 341, 384, 430, 484, 512};

/* A plate has gone. To make up for it one more lamp of the hall is drunk, and the sky grows darker. */
static void burn_away(int plate){
  int a = way_of(plate);
  int x = heart.x + (num_cos(a) >> 4) * RING;
  int y = heart.y + (num_sin(a) >> 4) * RING;
  heart.gone[plate] = 1;
  heart.left--;
  drink_lamp(HUES - 1 - heart.left);
  dawn_far((HUES - heart.left) * 256 / HUES);
  sound_play(SFX_GLASS, 256, 200);
  sound_play(SFX_WHOOSH, 240, 220);
  sound_play(SFX_CHOIR, 256, notes[HUES - 1 - heart.left]);
  game_shake(1800);
  game_stop(6);
  game_flash(30);
  spark_fire(SPARK_SPARK, x, y, 70, 1700, 0, -200, plate);
  spark_fire(SPARK_EMBER, x, y, 30, 700, 0, -200, plate);
  mote_add(MOTE_FLAME, x, y, 4);
  if (heart.left <= 5) dark_tide(heart.left <= 2 ? 16 : 9);
  /* It cries out each time the dark rises, and sinks lower with its voice as well. */
  if (heart.left == 5 || heart.left == 2) sound_play(ITS_CRY, 230, heart.left == 5 ? 150 : 132);
  next_front();
  heart.pause = num_min(heart.pause, 24);
  step(heart.left ? WINCES : SINKS);
}

/* What gets through to the heart: only the plate whose colour the fire has takes any, and that has to be on the side which is
 * hit, unless the blow is a strong one or comes along the floor. */
int heart_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state != LAST_HEART){
    /* Fire no longer hurts it. */
    if (heart.step == LIES && hue < HUES) heart.warmth = num_min(heart.warmth + num_min(points / 3, 4), 250);
    return 0;
  }
  if (heart.step == GATHERS || heart.step == WINCES || hue >= HUES || !heart.left) return 0;
  int where = num_angle(num_clamp(x - heart.x, -30000, 30000), num_clamp(y - heart.y, -30000, 30000));
  int climbs = y > last.floor - 9 << 8;
  if (climbs && !heart.gone[hue]) for (int i = 0; i < 9; i++) spark_fire(SPARK_EMBER, x + (heart.x - x) / 9 * i, y - (y - heart.y) / 9 * i, 1, 120, 0, -260, hue);
  int a;
  if (heart.gone[hue] || (points < 20 && !climbs && num_abs(num_turn(where, way_of(hue))) > 110)){
    heart.wrong++;
    if (heart.wrong % 4 == 1) spark_burst(SPARK_GLINT, x, y, 5, 500, 0, 0, 12, fire_tone(HUE_DAMP, 6), 1 + SPARK_ADD);
    if (heart.wrong <= 3) return 0;
    /* The gem that it holds against him blazes up. Whoever has been beaten by it several times also sees the crystal over it. */
    a = way_of(heart.front);
    heart.asks = ASKS;
    damp_flares(heart.x + (num_cos(a) >> 4) * RING, heart.y + (num_sin(a) >> 4) * RING, heart.front);
    if (game_tries() >= TRIES_SILENT) game_wants(heart.front);
    return 0;
  }
  heart.wrong = 0;
  heart.hit = 40;
  if (hue == heart.front) heart.front_since = num_min(heart.front_since, FRONT_STAYS - 90);
  points = num_min(points, heart.plate[hue]);
  heart.plate[hue] -= points;
  a = way_of(hue);
  spark_fire(SPARK_SPARK, heart.x + (num_cos(a) >> 4) * RING, heart.y + (num_sin(a) >> 4) * RING, 3 + points / 6, 900, 0, 0, hue);
  if (heart.plate[hue] <= 0) burn_away(hue);
  return num_min(points, b->life - 1);
}

int heart_front(void){ return heart.left && heart.step > GATHERS ? heart.front : -1; }

/* Is a circle in the stone or its crust? */
static int in_crust(int x, int y, int r){
  int all = (BODY << 8) + r;
  int dx = x - heart.x;
  int dy = y - heart.y;
  if (num_abs(dx) > all || num_abs(dy) > all) return 0;
  return (dx >> 4) * (dx >> 4) + (dy >> 4) * (dy >> 4) < (all >> 4) * (all >> 4);
}

/* What creeps along the floor gets to it by its roots. */
#define ROOTS 30                     /* cells to each side */
int heart_touch(struct Beast* b, int x, int y, int r){
  if (heart.step == GATHERS) return 0;
  if (y > last.floor - 9 << 8 && num_abs(x - heart.x) < ROOTS << 8) return 1;
  return in_crust(x, y, r);
}

/* ---- Warmth ---- */

#define SINK_TICKS 130
#define WARM 256
#define WARMS_X 86                   /* cells: so close he has to be, which is anywhere beside it */
#define WARMS_Y 86
#define ALONE_SHOWN 260              /* ticks: when he has left it alone for so long he sees where it lies, */
#define ALONE_LOOKS 90               /* for so many, */
#define ALONE_AGAIN 1500             /* and so much later again; */
#define ALONE_TOLD 900               /* and he is told to stay */
#define HINT_WARM 32

/* What has burnt out of its crust comes to him who has burnt it, in all its hues:
 * nobody goes out now that it is won. */
#define GIVES 60
static void give_back(void){
  for (int i = 0; i < HUES; i++){
    int a = way_of(i);
    int x = heart.x + (num_cos(a) >> 4) * BODY;
    int y = heart.y + (num_sin(a) >> 4) * BODY;
    for (int k = 0; k < 8; k++) spark_add(SPARK_EMBER, x + num_spread(500), y + num_spread(500), (wick.x - x) / (22 + k * 3), (wick.y - y) / (22 + k * 3), 38 + k * 5, fire_tone(i, 5 + k % 3), 2 + SPARK_ADD);
  }
  flame_gain(GIVES);
}

/* It sinks to the glass in the middle of the hall, and opens. */
static void sink(struct Beast* b){
  int t = heart.since;
  if (t == 1){
    sound_music(MUSIC_NONE);
    splinter_time = 0;
    for (int i = 0; i < SPITS; i++) if (spits[i].side == SPIT_THEIRS) spits[i].side = 0;
    b->life = 1;
    give_back();
  }
  play.safe = num_max(play.safe, 30);
  heart.vx = num_clamp(((last.middle << 8) - heart.x) / 26, -620, 620);
  int goal = t < 40 ? last.floor - HOVERS - 8 << 8 : last.floor - BODY << 8;
  heart.vy = num_clamp((goal - heart.y) / 18, -300, 300);
  /* He may be at the other end of the hall: he has to see this. */
  if (t == 24){
    play.look[0] = last.middle;
    play.look[1] = last.floor - 70;
  }
  if (t == SINK_TICKS - 4) play.look[0] = 0;
  if (t < 3) game_taught();
  if (t == 60) game_say(SAY_DAMP_BOSS, 1);
  if (t > 40 && t % 16 == 0) hall_ring(heart.x, 90);
  if (t < SINK_TICKS || num_abs(heart.x - (last.middle << 8)) > 900) return;
  dark_tide(0);
  step(LIES);
}

/* It lies there and nothing protects it. Close to him it grows warm, holds out its hands, and gets its colours back
 * one by one; when he leaves it alone it cools down again. */
static void lie(struct Beast* b){
  int before = heart.warmth * HUES / WARM;
  int dx = wick.x - heart.x >> 8;
  int dy = wick.y - heart.y >> 8;
  heart.near = num_abs(dx) < WARMS_X && num_abs(dy) < WARMS_Y && !play.died && !play.ember;
  heart.vx = 0;
  heart.vy = 0;
  play.safe = num_max(play.safe, 30);
  heart.alone = heart.near ? 0 : heart.alone + 1;
  int shown = heart.alone % ALONE_AGAIN - ALONE_SHOWN;
  if (heart.alone % ALONE_AGAIN == ALONE_TOLD) damp_story(HINT_WARM);
  play.look[0] = shown >= 0 && shown < ALONE_LOOKS ? last.middle : 0;
  play.look[1] = last.floor - 70;
  heart.reach = num_toward(heart.reach, heart.near ? 256 : 0, 4);
  if (heart.near){
    if (heart.since % 5 < 4) heart.warmth++;
    if (heart.since % 6 == 0) spark_fire(SPARK_EMBER, wick.x + num_spread(1800), wick.y - 900, 1, 220, (heart.x - wick.x) / 50, (heart.y - wick.y) / 50, saved.hue);
    sound_loop(LOOP_FIRE, 60 + heart.warmth / 2);
  } else if (heart.warmth > 0 && heart.since % 4 == 0) heart.warmth--;
  /* Its colours come back to it one by one. */
  int now = heart.warmth * HUES / WARM;
  if (now > before){
    sound_play(SFX_CHOIR, 230, notes[num_min(now - 1, 7)]);
    spark_fire(SPARK_GLINT, heart.x, heart.y, 24, 900, 0, 0, now - 1);
    hall_ring(heart.x, 200);
  }
  if (heart.warmth < WARM) return;
  b->kind = NULL;
  dawn_begin(heart.x, heart.y);
}

/* ---- One tick ---- */

#define GATHER_TICKS 120
/* It gathers out of the drops of the shapes that it has given up. */
void heart_begin(struct Beast* b){
  heart.x = num_clamp(drops[0].x, last.x0 + 90 << 8, last.x1 - 90 << 8);
  heart.y = last.floor + 30 << 8;
  heart.vx = 0;
  heart.vy = 0;
  heart.side = 1;
  heart.before = -1;
  heart.pause = 50;
  heart.turn = 0;
  heart.front = num_random(HUES);
  heart.wrong = 0;
  heart.asks = 0;
  heart.hit = 0;
  heart.warmth = 0;
  heart.alone = 0;
  heart.near = 0;
  heart.reach = 0;
  splinter_time = 0;
  /* In the deep shaft he may not have every salt: the plates that he could never burn
   * have gone before, and with them what they would have drunk. */
  heart.left = 0;
  for (int i = 0; i < HUES; i++){
    int burns = saved.salts >> i & 1;
    heart.gone[i] = burns ? 0 : 60;
    heart.left += burns;
  }
  for (int i = 0; i < HUES; i++) heart.plate[i] = num_max(b->most * CRUST_LIFE / (100 * heart.left), 1);
  if (heart.left < HUES){
    hall_drunk(HUES - heart.left);
    dawn_far((HUES - heart.left) * 256 / HUES);
  }
  next_front();
  step(GATHERS);
}

/* The rest of it: a cloud behind the crust, a neck, arms, and roots that hang down
 * and run out over the floor. */
static void body_goals(void){
  int hx;
  int hy;
  int ha;
  int big = heart.step == SINKS ? num_max(256 - heart.since * 2, 40) : heart.step == LIES ? num_max(40 - heart.warmth / 4, 0) : 256;
  int mirror = heart.side < 0;
  for (int i = 0; i < DROPS; i++){
    struct Drop* d = &drops[i];
    int x;
    int y;
    int r;
    if (i < 16){
      int a = i * 64 + heart.since / 2 + (num_sin(play.time * 6 + i * 300) >> 7);
      int far = 40 + (num_sin(play.time * 9 + i * 210) >> 9);
      x = num_cos(a) * far >> 12;
      y = num_sin(a) * far >> 12;
      r = 15 * 256;
    } else if (i < 20){
      x = num_sin(play.time * 7 + i * 100) >> 11;
      y = -36 - (i - 16) * 8;
      r = 11 * 256;
    } else if (i < 28){
      int s = i & 1 ? 1 : -1;
      int k = i - 20 >> 1;
      x = s * (34 + k * 8);
      y = -26 + k * 3 + (num_sin(play.time * 8 + i * 90) >> 10);
      r = (10 - k) * 256;
      if (s == heart.side && act_where(heart.step == STRIKES ? strikes : looks, heart.since, 0, 0, 0, mirror, SIZE, part_hand, &hx, &hy, &ha) && heart.step == STRIKES){
        /* After the hand that strikes. */
        x = s * 34 + ((s * num_abs(hx) >> 8) - s * 34) * (k + 1) / 4;
        y = -26 + ((hy >> 8) + 26) * (k + 1) / 4;
      }
    } else {
      int k = i - 28 >> 2;
      int root = (i & 3) * 2 - 3;
      x = root * (12 + k * k * 4 / 5) + (num_sin(play.time * 7 - k * 130 + root * 200) * k >> 11);
      y = 32 + k * 8;
      r = 13 * 256 - k * 330;
    }
    d->to_x = heart.x + (x << 8) * big / 256;
    d->to_y = num_min(heart.y + (y << 8) * big / 256, (last.floor << 8) - 700);
    d->to_r = r * big / 256;
  }
}

/* A tick of it: where it hovers, what it is about to do, and in the end how warm it has got. */
void heart_think(struct Beast* b){
  heart.since++;
  heart.front_since++;
  if (heart.hit) heart.hit--;
  if (heart.asks) heart.asks--;
  for (int i = 0; i < HUES; i++) if (heart.gone[i]) heart.gone[i]++;
  heart.vy = 0;
  int y = last.floor - HOVERS << 8;
  if (heart.step == GATHERS){
    y += num_max(GATHER_TICKS - 20 - heart.since, 0) * 220;
    if (heart.since == 60) sound_play(SFX_ROAR, 256, 90);
    if (heart.since % 8 == 0) hall_ring(heart.x, 160);
    game_shake(heart.since * 5);
    if (heart.since > GATHER_TICKS) step(DRIFTS);
  } else if (heart.step == DRIFTS) drift();
  else if (heart.step == STRIKES) strike();
  else if (heart.step == SPIKES){
    heart.vx = heart.vx * 7 / 8;
    if (!splinter_time) step(DRIFTS);
  } else if (heart.step == BREATHES) breathe();
  else if (heart.step == WINCES){
    heart.vx = num_spread(300);
    if (heart.since > WINCE) step(DRIFTS);
  } else if (heart.step == SINKS) sink(b);
  else if (heart.step == LIES) lie(b);
  if (!b->kind) return;
  if (heart.step < SINKS){
    y += num_sin(play.time * 7) >> 1;
    if (heart.step == STRIKES && heart.since > STRIKE_LANDS - 8) y += 1500;
    heart.vy = num_clamp((y - heart.y) / 12, -900, 900);
    if (heart.step == GATHERS) heart.vy = (y - heart.y) / 6;
  }
  heart.x += heart.vx;
  heart.y += heart.vy;
  tick_splinters();
  if (heart.front_since > FRONT_STAYS && !heart.hit) next_front();
  int goal = way_to_him() - 768 - heart.front * TURN / HUES;
  heart.turn = (heart.turn + num_clamp(num_turn(heart.turn & (TURN - 1), goal & (TURN - 1)) / 10, -16, 16)) & (TURN - 1);
  if (b->state == LAST_HEART && !heart.left){
    b->state = LAST_BARE;
    last_go(LAST_BARE);
  }
  body_goals();
  drops_flow(heart.vx, heart.vy, 2);
  b->x = heart.x;
  b->y = heart.y;
  if (heart.step > GATHERS && heart.step < SINKS && in_crust(wick.x, wick.y, 300)) flame_hurt(10, heart.x, heart.y);
}

/* ---- What it looks like ---- */

/* The stone: like clouded glass while it is cold. Warm, it shines. */
static void draw_stone(void){
  int beat = num_sin(play.time * (9 + heart.warmth / 20)) >> 9;
  int size = 250 + beat + heart.warmth / 12;
  int heat = heart.warmth;
  if (heart.step == LIES && heat > 16) skin_tint = 0;
  skin_part(part_stone, heart.x, heart.y, 0, 0, size * SIZE / 256, size * SIZE / 256);
  if (heart.step < LIES) return;
  /* Fire wakes in it: what is curled up in there begins to glow. */
  skin_layer++;
  int r = heat * 13;
  if (heat > 20) for (int k = 0; k < 9; k++){
    int a = 560 - k * 74 + play.time / 3;
    int far = 15 + (k & 1);
    skin_ball(heart.x + (num_cos(a) >> 4) * far, heart.y + (num_sin(a) >> 4) * far, 260 + r * (9 - k) / 22, SKIN_FIRE(saved.hue, heat > 200 ? 7 : heat > 110 ? 6 : 4));
  }
}

/* Those that are left, each with a gem that shows what burns it; and what glimmers where one has gone. */
static void draw_plates(void){
  for (int i = 0; i < HUES; i++){
    int a = way_of(i);
    int turn = (heart.turn + i * TURN / HUES) & (TURN - 1);
    int gone = heart.gone[i];
    int x = heart.x + (num_cos(a) >> 4) * RING;
    int y = heart.y + (num_sin(a) >> 4) * RING;
    if (!gone){
      int front = i == heart.front;
      int life = heart.plate[i];
      int out = (front ? 266 + (heart.hit ? num_spread(9) : 0) : 250) * SIZE / 256;
      skin_layer = 5;
      skin_part(part_shell, heart.x, heart.y, turn, 0, out, out);
      skin_layer = 6;
      int blaze = front ? heart.asks * 40 : 0;
      skin_ball(x, y, front ? 1200 + blaze + (num_sin(play.time * 20) >> 4) : 700, SKIN_FIRE(i, front ? 5 : 2));
      skin_layer = 7;
      skin_ball(x - 120, y - 150, front ? 640 + blaze : 300, SKIN_FIRE(i, front ? 7 : 4));
      if (front) fire_lamp(x, y, 24, i, 1100 + (life & 1) * 40);
      continue;
    }
    /* What burnt it away keeps glimmering there, and wakes when it gets warm. */
    int woken = heart.warmth * HUES / WARM > i;
    int far = woken ? 52 + (num_sin(play.time * 9 + i * 128) >> 10) : RING + 6;
    a = woken ? a + play.time * 2 : a;
    x = heart.x + (num_cos(a) >> 4) * far;
    y = heart.y + (num_sin(a) >> 4) * far;
    skin_layer = 7;
    skin_ball(x, y, woken ? 900 : 420, SKIN_FIRE(i, woken ? 5 : 3));
    skin_layer = 8;
    if (woken) skin_ball(x, y, 480, SKIN_FIRE(i, 7));
    fire_lamp(x, y, woken ? 22 : 8, i, gone < 40 ? 700 + (40 - gone) * 44 : woken ? 800 : 260);
  }
}

/* Its hands, held out to a fire as anybody would. */
static void draw_hands(void){
  for (int s = -1; s <= 1; s += 2){
    int k = heart.reach;
    int from_x = heart.x + s * (58 << 8);
    int from_y = heart.y - (17 << 8);
    int to_x = wick.x + s * (74 << 8);
    int to_y = num_min(wick.y - (2 << 8), last.floor - 14 << 8);
    int x = from_x + (to_x - from_x >> 8) * k;
    int y = from_y + (to_y - from_y >> 8) * k;
    int angle = -68 - k * 362 / 256 + (num_sin(play.time * 6 + s * 200) >> 8);
    skin_part(part_hand, x, y, (s > 0 ? angle : -angle) & (TURN - 1), s < 0, 216, 216);
  }
}

#define EYE_X 14                     /* cells: where the round eye is in the mask, at this size */
#define EYE_Y -3
void heart_draw(struct Beast* b){
  int mx;
  int my;
  int ma;
  int t = heart.since;
  int mirror = heart.side < 0;
  int move = heart.step == STRIKES ? strikes : heart.step == SINKS || heart.step == LIES ? opens : looks;
  int time = heart.step == LIES ? act_length(opens) : heart.step == SINKS ? t : heart.step == STRIKES ? t : play.time;
  draw_splinters();
  /* Its roots are thin where they run out over the floor. */
  for (int i = 40; i < DROPS; i++) drops_tie(i - 4, i);
  drops_draw(b->flash / 2);
  if (heart.step == GATHERS && t < 34) return;
  skin_open();
  skin_layer = 1;
  draw_stone();
  draw_plates();
  skin_layer = 9;
  act_swap(part_stone, -1);
  act_swap(part_shell, -1);
  if (heart.step == LIES || heart.step == SINKS) act_swap(part_hand, -1);
  int shiver = heart.step == WINCES ? num_spread(500) : 0;
  act_draw(move, time, heart.x + shiver, heart.y, 0, mirror, SIZE);
  if (heart.left && act_where(move, time, heart.x + shiver, heart.y, 0, mirror, SIZE, part_mask, &mx, &my, &ma)){
    /* Its round eye has the hue of the plate it holds against him. */
    int s = mirror ? -1 : 1;
    int a = num_angle(-s * EYE_X, EYE_Y) + ma;
    int far = num_length(EYE_X, EYE_Y);
    mx += (num_cos(a) >> 4) * far;
    my += (num_sin(a) >> 4) * far;
    skin_layer = 10;
    skin_ball(mx, my, 1750 + heart.asks * 30, SKIN_FIRE(heart.front, 4));
    skin_layer = 11;
    skin_ball(mx, my, 1150 + heart.asks * 30, SKIN_FIRE(heart.front, 6));
    skin_layer = 12;
    skin_ball(mx + num_clamp(wick.x - mx >> 6, -500, 500), my + 300, 420, C_INK);
    fire_lamp(mx, my, 10, heart.front, 900);
  }
  if (heart.step == LIES || heart.step == SINKS) draw_hands();
  if (heart.step == BREATHES){
    /* Behind its teeth. */
    int glow = t < DRAWS ? t * 5 : 300 - (t - DRAWS) % FAN_LATER * 8;
    skin_layer = 10;
    skin_limb(heart.x - 1500, heart.y - (42 << 8), 300 + glow * 2, heart.x + 1500, heart.y - (42 << 8), 300 + glow * 2, SKIN_FIRE(HUE_DAMP, glow > 200 ? 7 : 5));
    fire_lamp(heart.x, heart.y - (42 << 8), 30, HUE_DAMP, glow * 5);
  }
  skin_close(b->flash / 2);
  if (heart.step == LIES) fire_lamp(heart.x, heart.y, 46, saved.hue, heart.warmth * 7);
  else fire_lamp(heart.x, heart.y - (MASK_HIGH << 8), 18, HUE_DAMP, 700);
  if (heart.step != STRIKES || t >= STRIKE_LANDS) return;
  /* Where the hand will come down. */
  unsigned tone = shade_dimmed(fire_tone(HUE_DAMP, 7), t > STRIKE_LANDS - 12 ? 4 : 24);
  for (int k = STRIKE_FROM; k < STRIKE_TO; k += 2) dark_dot((heart.x >> 8) + heart.side * k, last.floor - 1, tone);
}

/* Looks up its painted parts and their moves; whenever the looks of a world have been read. */
void heart_dress(void){
  looks = act_find("shape-looks");
  strikes = act_find("shape-strikes");
  opens = act_find("shape-opens");
  part_hand = skin_figure("shape-hand");
  part_stone = skin_figure("shape-heart");
  part_shell = skin_figure("shape-shell");
  part_mask = skin_figure("shape-mask");
}
