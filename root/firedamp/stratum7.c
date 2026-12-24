/* The Damp: the lowest place, where the fire went out. This file gives the
 * colours back to the world, and puts together what the others of its name do;
 * see stratum7.h. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "spit.h"
#include "flame.h"
#include "input.h"
#include "game.h"
#include "hud.h"
#include "sound.h"
#include "thing.h"
#include "draught.h"
#include "strata.h"
#include "sight.h"
#include "words.h"
#include "stratum7.h"
#include "stratum7_last.h"

/* Things of the map that this file knows:
 *
 *   tear x y word hue         a drop of glass with the last flame of a colour in it, held by the dark until
 *                             its trial is over (hue_free), or from the beginning if the word is "open". If
 *                             the word is "kept" somebody carries it about, and nothing is seen (hue_give)
 *   rose x y                  the great window: the middle of it
 *   gleam x y hue id          a way out of the hall, from which light of that colour falls as long as it is missing; the
 *                             door in it opens with signal id, if there is one
 *   chord x y h013 id         gems above a door: which colours it wants, their numbers after an h; when all
 *                             of them are back signal id is on
 */

/* ---- Colours ---- */

/* A drop of glass, one for each hue. */
#define TEAR_NONE 0
#define TEAR_SHUT 1
#define TEAR_OPEN 2                  /* its flame waits for him, */
#define TEAR_LEAPS 3                 /* is on its way over to him, */
#define TEAR_EMPTY 4                 /* or has been with him */
struct Tear {
  int state;
  int x;                             /* cells: the middle of the drop */
  int y;
  int thing;
  int timer;                         /* ticks in this state */
  int kept;                          /* nothing to be seen until it is let go */
  int clench;                        /* ticks for which the fingers around it are closed tighter */
  int part;                          /* how far its trial has got, 0 .. 256, or a little less while it grows */
  int hold;                          /* so many of the fingers hold it, */
  int held;                          /* and so many did before the last of them sprang off, */
  int loose;                         /* which are still to be seen for so many ticks */
  int seen;                          /* he has been so near to it, when it was open, that he could have called it */
  int from_x;                        /* 1/256 cells: where its flame has set out to him, */
  int from_y;
  int flies;                         /* and how many ticks it takes, one of those below */
  int tells;                         /* the state that it tells about to whoever looks at it */
};
#define LEAP_LONG 32                 /* over to somebody beside it, */
#define FOLLOWS_LONG 80              /* and after one who has left it behind */
static struct Tear tears[HUES];
static int back;                     /* a bit for each colour that shines in the rose */
#define ALL_HUES 255

#define OPENS_NEAR 500               /* cells outside the picture: a drop farther away than that opens unseen */

int hue_is_back(int hue){ return back >> hue & 1; }

int hues_back(void){
  int n = 0;
  for (int i = 0; i < HUES; i++) n += back >> i & 1;
  return n;
}

static char* hue_words[HUES] = {"orange", "green", "red", "yellow", "violet", "white", "pale blue", "deep blue"};

/* Add words to a text of `most` letters from its letter `at` on. Returns where the next ones go. */
static int add_words(char* text, int most, int at, char* words){
  while (*words && at < most - 1) text[at++] = *words++;
  text[at] = 0;
  return at;
}

/* A text in which a # stands for those of some colours (a bit for each) that are still missing: up to three are named, of more
 * than that it says how many. Good until the next call. */
#define NAMED_MOST 3
#define MISSING_LONG 80
static char* with_missing(char* text, int hues){
  static char line[MISSING_LONG];
  int missing = hues & ~back;
  int left = num_bits(missing);
  int at = 0;
  for (; *text && at < MISSING_LONG - 1; text++){
    if (*text != '#') line[at++] = *text;
    else if (left > NAMED_MOST) at = add_words(line, MISSING_LONG, at, word_with("# colours", left));
    else for (int i = 0; i < HUES; i++){
      if (!(missing >> i & 1)) continue;
      at = add_words(line, MISSING_LONG, at, hue_words[i]);
      left--;
      if (left) at = add_words(line, MISSING_LONG, at, left > 1 ? ", " : " and ");
    }
  }
  line[at] = 0;
  return line;
}

/* The number of the hint that goes with the trial of each hue. */
static char trial_hint[HUES] = {22, 25, 26, 24, 31, 28, 27, 29};

void hue_free(int hue){
  struct Tear* t = &tears[hue];
  if (t->state != TEAR_SHUT) return;
  damp_learnt(trial_hint[hue]);
  t->state = TEAR_OPEN;
  t->timer = 0;
  t->held = t->hold;
  sound_play(SFX_SOCKET, 230, 300);
  spark_burst(SPARK_DUST, t->x << 8, t->y << 8, 24, 600, 0, -60, 50, skin_mix(24, 30, 44, 0), 2);
  /* What holds it may have let go of it where he cannot see it. */
  if (game_near(t->x << 8, t->y << 8, OPENS_NEAR) && !game_near(t->x << 8, t->y << 8, -24)) thing_show(t->x, t->y, 70);
}

/* Each colour has a note, and all of them together are a chord. */
static short notes[HUES] = {256, 288, 323, 342, 384, 431, 483, 512};

int hue_note(int hue){ return notes[hue]; }

/* A colour on its way home: from its broken glass to the rose, and down to the
 * gloom, which gives way. The picture goes along; any key of his makes it short. */
#define HOME_PETAL 56                /* ticks at the rose */
#define HOME_SINK 96                 /* and at the gloom below it */
#define HOME_BACK 34                 /* on the way back to him */
#define ROSE_LOOK 26                 /* cells from the middle of the rose up to the middle of the picture, so that what is
                                      * written there stands on plain wall above the petals */
struct Home {
  int on;
  int hue;
  int time;
  int fly;                           /* ticks of the way there */
  int x;                             /* 1/256 cells: where it is */
  int y;
  int from_x;
  int from_y;
  int touched;                       /* a key was down when it began: that one does not count */
};
static struct Home home;

int home_is_on(void){ return home.on; }

static int rose_x;                   /* cells, 0 if there is none */
static int rose_y;

#define ROSE_R 40                    /* cells from the middle of the rose to the middle of a petal */

/* Where the petal of a hue points: the first one up, the others one after the other to the right of it. */
static int petal_angle(int hue){ return 768 + hue * TURN / HUES & (TURN - 1); }

/* The column of a place on it, r cells from the middle of the rose; in 1/256 cells. */
static int petal_x(int hue, int r){ return (rose_x << 8) + (num_cos(petal_angle(hue)) * r >> 4); }

/* And its row. */
static int petal_y(int hue, int r){ return (rose_y << 8) + (num_sin(petal_angle(hue)) * r >> 4); }

/* The flame of a colour is with him, at that place (cells): he keeps its warmth, and it sets out for the rose. Where it hung
 * he wakes up from now on, unless it had to come after him: then he is somewhere else by now. That also saves the game. */
static void go_home(struct Tear* t, int hue, int x, int y){
  t->state = TEAR_EMPTY;
  t->timer = 0;
  damp_learnt(trial_hint[hue]);
  game_do(t->thing);
  game_flash(70);
  sound_play(SFX_BELL, 230, notes[hue]);
  spark_fire(SPARK_SPARK, x << 8, y << 8, 40, 1100, 0, -200, hue);
  spark_fire(SPARK_EMBER, x << 8, y << 8, 40, 800, 0, -100, hue);
  flame_gain(1000);
  if (t->flies == FOLLOWS_LONG) game_save();
  else game_wakes_at(t->thing);
  home.on = 1;
  home.hue = hue;
  home.time = 0;
  home.from_x = x << 8;
  home.from_y = y << 8;
  home.x = home.from_x;
  home.y = home.from_y;
  int dx = num_abs(rose_x - x);
  int dy = num_abs(rose_y - y);
  home.fly = num_clamp(50 + num_length(dx, dy) / 10, 60, 170);
  game_note("");                     /* no door has to wait for it any longer */
  home.touched = 1;
}

void hue_give(int hue, int x, int y){
  struct Tear* t = &tears[hue];
  if (t->state != TEAR_SHUT) return;
  game_shake(900);
  go_home(t, hue, x, y);
}

/* It has reached its petal. From here on the colour is back, and whatever waits for it opens. What that means is said with
 * the first of them, which is always the same one; after that the window shows it. */
static void home_arrives(void){
  if (!back && home.hue == HUE_CARBON) game_note("Orange has come back.");
  back |= 1 << home.hue;
  game_flash(50);
  sound_sting(STING_LAMP);
  spark_fire(SPARK_SPARK, home.x, home.y, 50, 1300, 0, 0, home.hue);
  spark_fire(SPARK_EMBER, home.x, home.y, 40, 900, 0, 0, home.hue);
}

/* The picture belongs to him again. A colour that was still on its way is back all the same. */
static void home_ends(void){
  if (!hue_is_back(home.hue)) home_arrives();
  home.on = 0;
  play.look[0] = 0;
  play.rush = 0;
  play.held = 0;
  play.safe = num_max(play.safe, 50);
}

/* One tick of that journey: in an arc to the petal, a while there, down to where the gloom sinks now, and back to
 * him. */
static void tick_home(void){
  int t = home.time++;
  int sinks = home.fly + HOME_PETAL;
  int ends = sinks + HOME_SINK;
  int key = input_held[' '] | input_held['j'] | input_held['z'] | input_held['x'];
  if (!key) home.touched = 0;
  if (!rose_x || (key && !home.touched && t > 20)){
    home_ends();
    return;
  }
  int petal = petal_x(home.hue, ROSE_R);
  int row = petal_y(home.hue, ROSE_R);
  int aside = 0;                     /* cells from what the picture follows to its middle */
  int above = 0;
  play.held = 1;
  play.rush = 1;
  if (t < home.fly){
    /* Slowly at first, slowly at the end, in a flat arc. The picture comes to rest on the whole window. */
    int k = t * 256 / home.fly;
    int e = k * k * (768 - 2 * k) >> 16;
    home.x = home.from_x + (petal - home.from_x) / 256 * e;
    home.y = home.from_y + (row - home.from_y) / 256 * e - k * (256 - k) * 15 / 16;
    aside = (rose_x - (petal >> 8)) * e >> 8;
    above = (rose_y - ROSE_LOOK - (row >> 8)) * e >> 8;
    if (t % 2 == 0) spark_fire(SPARK_EMBER, home.x, home.y, 2, 260, 0, 0, home.hue);
  } else if (t == home.fly){
    home.x = petal;
    home.y = row;
    aside = rose_x - (petal >> 8);
    above = rose_y - ROSE_LOOK - (row >> 8);
    home_arrives();
  } else if (t < sinks){
    /* All that are there sound, one after the other. */
    int k = (t - home.fly) / 5;
    if ((t - home.fly) % 5 == 0 && k < HUES && hue_is_back(k)) sound_play(SFX_BELL, 130, notes[k]);
    home.x = rose_x << 8;
    home.y = (rose_y - ROSE_LOOK) << 8;
  } else if (t < ends){
    int y = dark_surface(rose_x, rose_y + 80, 900);
    home.x = rose_x << 8;
    home.y = (y < 0 ? rose_y + 300 : y - 40) << 8;
  } else if (t < ends + HOME_BACK){
    home.x = wick.x;
    home.y = wick.y - (20 << 8);
  } else {
    home_ends();
    return;
  }
  play.look[0] = (home.x >> 8) + aside;
  play.look[1] = (home.y >> 8) + above;
}

/* His fire hits a drop. One that is open rings in its note; around one that is still held the fingers clench. What the dark
 * waits for there it says when he asks (E), and by itself only to whoever goes on spitting at it, with nobody else about whom
 * that could have been meant for. */
#define DROP_R 14                    /* cells: the glass */
#define CLENCHED 24                  /* ticks */
#define GLASS_VOLLEYS 4
static void tick_struck(struct Tear* t, int hue){
  if (t->clench) t->clench--;
  if (t->kept || t->state == TEAR_EMPTY || !game_near(t->x << 8, t->y << 8, 0)) return;
  for (int k = 0; k < SPITS; k++){
    struct Spit* s = &spits[k];
    if (s->side != SPIT_OURS || s->way == FLY_BOMB || s->way == FLY_ORBIT || s->parts) continue;
    if (num_abs((s->x >> 8) - t->x) > DROP_R || num_abs((s->y >> 8) - t->y) > DROP_R) continue;
    s->side = 0;
    spark_fire(SPARK_SPARK, s->x, s->y, 5, 600, -s->vx / 4, -s->vy / 4, s->hue);
    if (t->state != TEAR_SHUT){
      sound_play(SFX_BELL, 150, notes[hue]);
      continue;
    }
    sound_play(SFX_GLASS, 90, 170);
    t->clench = CLENCHED;
    if (!play.fight_near) damp_fails(trial_hint[hue], GLASS_VOLLEYS);
  }
}

/* So many cells he is away from that drop, if nothing is between them; -1 if something is, or if it is more than `most`. */
static int in_sight(struct Tear* t, int most){
  int dx = (wick.x >> 8) - t->x;
  int dy = (wick.y >> 8) - t->y;
  if (num_abs(dx) > most || num_abs(dy) > most) return -1;
  int far = num_max(num_length(dx, dy), 1);
  return far > most || grip_ray(t->x << 8, t->y << 8, dx * 256 / far, dy * 256 / far, far - 8) >= 0 ? -1 : far;
}

/* Its flame sets out to him from a place (1/256 cells), and will be with him in so many ticks. */
static void sets_out(struct Tear* t, int x, int y, int flies){
  t->state = TEAR_LEAPS;
  t->timer = 0;
  t->from_x = x;
  t->from_y = y;
  t->flies = flies;
}

/* The glass breaks, and the flame leaps out of it. */
static void leap_out(struct Tear* t, int hue){
  sets_out(t, t->x << 8, t->y << 8, LEAP_LONG);
  game_shake(900);
  sound_play(SFX_GLASS, 256, 300);
  sound_play(SFX_WHOOSH, 160, 330);
  spark_fire(SPARK_SPARK, t->x << 8, t->y << 8, 60, 1500, 0, -200, hue);
  spark_fire(SPARK_EMBER, t->x << 8, t->y << 8, 30, 700, 0, -100, hue);
}

/* A place on the way from one to another, 1/256 cells: slow at both ends, and in the middle `arc` cells higher up than
 * straight. k: 0 .. 256 of the way. */
static void arc_at(int k, int arc, int x0, int y0, int x1, int y1, int* x, int* y){
  int e = k * k * (768 - 2 * k) >> 16;
  *x = x0 + (x1 - x0) / 256 * e;
  *y = y0 + (y1 - y0) / 256 * e - k * (256 - k) * arc / 64;
}

/* Where it is on its way over to him, who may run meanwhile. */
#define LEAP_ARC 18
static void leap_at(struct Tear* t, int* x, int* y){
  arc_at(num_min(t->timer * 256 / t->flies, 256), LEAP_ARC, t->from_x, t->from_y, wick.x, wick.y, x, y);
}

/* Nobody who could have had it can leave it behind: as soon as he is far away, stands on something and has peace, its glass is
 * heard to break back there, and it comes flying after him, into the picture on that side. */
#define LEFT_FAR 330                 /* cells up, down or to a side */
#define FOLLOWS_FROM 200             /* so many away from him it comes into the picture, */
#define FOLLOWS_PEACE 120            /* ticks since anybody was about to fight */
static void flies_after(struct Tear* t, int hue){
  int dx = t->x - (wick.x >> 8);
  int dy = t->y - (wick.y >> 8);
  if (num_abs(dx) <= LEFT_FAR && num_abs(dy) <= LEFT_FAR) return;
  if (play.fight < FOLLOWS_PEACE || thing_signal(SIGNAL_FIGHT) || play.ember || play.died || wick.mode != HERO_HOLDS || game_speaks()) return;
  int far = num_length(dx, dy);
  sets_out(t, wick.x + dx * 256 / far * FOLLOWS_FROM, wick.y + dy * 256 / far * FOLLOWS_FROM, FOLLOWS_LONG);
  sound_play(SFX_GLASS, 90, 260);
  sound_play(SFX_BELL, 130, notes[hue]);
}

/* An open drop wants to be found: its flame leans over to him, knocks at the glass and sheds sparks that drift his way. A
 * hop takes him near enough for it to leap over to him; from farther away he can call it, see riddle. */
#define LEAPS_NEAR 46                /* cells */
#define LEANS_FAR 200                /* so near it knows that he is there, */
#define CALLED_FROM 170              /* and so near, about as far as a picture reaches, he can call it */
#define KNOCKS_EVERY 100             /* ticks */
#define KNOCK_LONG 14                /* of them, in which it does */
static void tick_open(struct Tear* t, int hue){
  int x = t->x << 8;
  int y = t->y << 8;
  int far = in_sight(t, LEANS_FAR);
  if (far < 0 || !game_near(x, y, 0)){
    if (t->seen) flies_after(t, hue);
    return;
  }
  if (far <= CALLED_FROM) t->seen = 1;
  if (far < LEAPS_NEAR){
    leap_out(t, hue);
    return;
  }
  if (play.time % 6 == 0) spark_fire(SPARK_EMBER, x + num_spread(2600), y + num_spread(2600), 1, 80, 0, -90, hue);
  if (play.time % 9 == 0) spark_add(SPARK_GLINT, x + num_spread(1200), y + num_spread(1200), (wick.x - x) / 90, (wick.y - y) / 90, 70, fire_tone(hue, 5), 1 + SPARK_ADD);
  if (t->timer % KNOCKS_EVERY) return;
  sound_play(SFX_BELL, 90, notes[hue]);
  spark_fire(SPARK_SPARK, x + (wick.x - x) / far * 12, y + (wick.y - y) / far * 12, 8, 500, 0, 0, hue);
}

/* Whoever looks at a drop is told what the dark waits for before it lets go of that hue, from the map's line "tear-N", and at
 * an empty one what became of its flame. An open one has other words for the key E, see riddle. */
static void tell_of_drop(struct Tear* t, int hue){
  if (t->tells == t->state) return;
  t->tells = t->state;
  sight_says(t->thing, t->kept ? NULL : t->state == TEAR_EMPTY ? land_says("tear", 0) : t->state == TEAR_SHUT ? land_says(word_with("tear-#", hue), 0) : NULL);
}

/* What has kept a drop from afar, as the eyes do, leaves a light when it is out, and that flies over to the drop. Only when
 * it is there do some of the fingers let go. */
#define WISPS 3
#define WISP_LONG 60                 /* ticks */
#define WISP_ARC 30                  /* cells */
struct Wisp {
  int left;                          /* ticks until it is there; 0: a free place */
  int hue;                           /* that of the drop */
  int from_x;                        /* 1/256 cells */
  int from_y;
  int x;
  int y;
};
static struct Wisp wisps[WISPS];

void drop_paid(int hue, int x, int y){
  if (tears[hue].state != TEAR_SHUT) return;
  for (int i = 0; i < WISPS; i++){
    struct Wisp* w = &wisps[i];
    if (w->left) continue;
    w->left = WISP_LONG;
    w->hue = hue;
    w->from_x = x;
    w->from_y = y;
    w->x = x;
    w->y = y;
    return;
  }
}

/* So many are still on their way to the drop of that hue. */
static int wisps_for(int hue){
  int n = 0;
  for (int i = 0; i < WISPS; i++) n += wisps[i].left && wisps[i].hue == hue;
  return n;
}

/* On they fly, and ring where they arrive. */
static void tick_wisps(void){
  for (int i = 0; i < WISPS; i++){
    struct Wisp* w = &wisps[i];
    struct Tear* t = &tears[w->hue];
    if (!w->left) continue;
    w->left--;
    arc_at((WISP_LONG - w->left) * 256 / WISP_LONG, WISP_ARC, w->from_x, w->from_y, t->x << 8, t->y << 8, &w->x, &w->y);
    spark_fire(SPARK_EMBER, w->x, w->y, 2, 220, 0, 0, w->hue);
    if (w->left) continue;
    sound_play(SFX_BELL, 200, notes[w->hue]);
    spark_fire(SPARK_SPARK, w->x, w->y, 24, 900, 0, -100, w->hue);
  }
}

/* How far the trial of a hue has got, 0 .. 256: the watch, or how many of the three flowers are open or of the three eyes are
 * out. The others are over all at once. */
static int trial_part(int hue){
  int done = hue == HUE_STRONTIUM ? rooms_flowers() : hue == HUE_SULPHUR ? num_bits(foes_eyes_out() & 7) - wisps_for(hue) : 0;
  return hue == HUE_CARBON ? lights_watched() : num_min(done, 3) * 256 / 3;
}

/* So many fingers of the dark hold a drop that is still shut: after the first third of its trial one lets go, and after the
 * second two more. */
#define FINGERS 5
#define A_THIRD 85
static int fingers(struct Tear* t){ return t->part >= A_THIRD * 2 ? 2 : t->part >= A_THIRD ? 4 : FINGERS; }

/* Is finger number i one of them, when so many hold it? The outer ones let go first. */
static int is_holding(int i, int hold){ return i >= (FINGERS - hold) / 2 && i < (FINGERS + hold) / 2; }

/* Some have let go: they spring off, and one sees and hears it. Or they have closed again. */
#define LOOSE_LONG 42                /* ticks */
#define SPRINGS_OFF 6                /* 1/256 of the way in a tick */
#define GROWS 5                      /* 1/256 of its trial in a tick */
static void tick_fingers(struct Tear* t, int hue){
  t->part = num_toward(t->part, trial_part(hue), GROWS);
  int hold = fingers(t);
  if (t->loose) t->loose--;
  if (hold < t->hold){
    t->held = t->hold;
    t->loose = LOOSE_LONG;
    if (game_near(t->x << 8, t->y << 8, 0)) sound_play(SFX_SOCKET, 190, 380);
    spark_burst(SPARK_DUST, t->x << 8, t->y - DROP_R << 8, 9, 420, 0, -40, 40, skin_mix(24, 30, 44, 0), 2);
  }
  t->hold = hold;
}

/* What the drops do by themselves. */
static void tick_tears(void){
  for (int i = 0; i < HUES; i++){
    struct Tear* t = &tears[i];
    if (t->state == TEAR_NONE) continue;
    tell_of_drop(t, i);
    t->timer++;
    tick_struck(t, i);
    if (t->state == TEAR_SHUT) tick_fingers(t, i);
    if (home.on || play.held) continue;
    if (t->state == TEAR_LEAPS){
      int x;
      int y;
      leap_at(t, &x, &y);
      spark_fire(SPARK_EMBER, x, y, 2, 260, 0, 0, i);
      if (play.died) t->state = TEAR_OPEN;
      else if (t->timer >= t->flies) go_home(t, i, wick.x >> 8, wick.y >> 8);
    } else if (t->state == TEAR_OPEN && !play.died) tick_open(t, i);
  }
}

/* The key E for what only this place has: the nearest open drop that he sees lets its flame go, whoever has his shape can be
 * called, and what waits for fire of one colour shows which one. */
static char* riddle(int now, int* x, int* y){
  int best = -1;
  int least = CALLED_FROM + 1;
  if (home.on || play.held || play.died) return NULL;
  for (int i = 0; i < HUES; i++){
    if (tears[i].state != TEAR_OPEN || !game_near(tears[i].x << 8, tears[i].y << 8, -8)) continue;
    int far = in_sight(&tears[i], CALLED_FROM);
    if (far < 0 || far >= least) continue;
    best = i;
    least = far;
  }
  if (best < 0){
    char* s = twin_calls(now, x, y);
    if (now && !s) rooms_asked();
    return s;
  }
  *x = tears[best].x << 8;
  *y = tears[best].y - DROP_R - 6 << 8;
  if (now) leap_out(&tears[best], best);
  return "E";
}

/* The flame of a colour on its way, at a place, and how large it is: all of it, or only the light that something leaves;
 * 1/256 cells. */
#define FLAME_WHOLE 900
#define FLAME_WISP 560
static void draw_flight(int x, int y, int hue, int size){
  skin_open();
  skin_ball(x, y, size, SKIN_FIRE(hue, 5));
  skin_layer = 2;
  skin_ball(x, y, size * 5 / 8, SKIN_FIRE(hue, 7));
  skin_close(0);
  fire_lamp(x, y, size / 22, hue, size * 5 / 3);
}

/* A flame hanging in its glass. As long as its trial is not over it is small and dull, and black fingers hold it. After
 * that it leans over to whoever is near, and knocks at the glass on his side. */
static void draw_tear(struct Tear* t, int hue){
  int x = t->x << 8;
  int y = t->y << 8;
  if (t->state == TEAR_LEAPS){
    leap_at(t, &x, &y);
    draw_flight(x, y, hue, FLAME_WHOLE);
    return;
  }
  if (t->state == TEAR_NONE || t->state == TEAR_EMPTY || (t->kept && t->state == TEAR_SHUT) || !game_near(x, y, 120)) return;
  int beat = num_sin(play.time * 9) >> 6;                  /* -64 .. 64 */
  int open = t->state == TEAR_OPEN;
  int full = open ? 256 : 90 + t->part * 150 / 256;        /* it grows as its trial gets on */
  int cold = open ? 0 : 2;
  int dx = num_clamp(wick.x - x >> 8, -LEANS_FAR, LEANS_FAR);
  int dy = num_clamp(wick.y - y >> 8, -LEANS_FAR, LEANS_FAR);
  int far = num_length(dx, dy) + 1;
  int leans = !open || far > LEANS_FAR ? 0 : t->timer % KNOCKS_EVERY < KNOCK_LONG ? 330 : 190;          /* each disc more than the one below it */
  skin_open();
  for (int k = 5; k >= 0; k--)
    skin_ball(x + (num_sin(play.time * 23 + k * 170 + hue * 90) * k >> 8) + dx * leans / far * k, y + (1500 - k * 620) * full / 256 + num_max(dy * leans / far * k, 0), (1700 - k * 270) * (full + beat / 3) >> 8, SKIN_FIRE(hue, num_max(6 - k - cold, 0)));
  skin_layer = 2;
  skin_ball(x, y + 1100 * full / 256, 850 * full >> 8, SKIN_FIRE(hue, 7 - cold));
  if (!open || t->timer * SPRINGS_OFF < 256){
    skin_layer = 4;
    for (int i = 0; i < FINGERS; i++){
      int grip = open ? t->timer * SPRINGS_OFF : is_holding(i, t->hold) ? 0 : (LOOSE_LONG - t->loose) * SPRINGS_OFF;
      if (!is_holding(i, open || t->loose ? t->held : t->hold) || grip >= 256) continue;
      int a = 560 + i * 100 + (num_sin(play.time * 5 + i * 200) >> 7);
      int far = 3500 + grip * 12 - t->clench * 40;
      int hx = x + (num_cos(a) * far >> 12);
      int hy = y + (num_sin(a) * far >> 12);
      int bend = a - 180 + i * 90 - (num_sin(play.time * 4 + i * 100) >> 8);
      int tx = x + (num_cos(bend) * (3400 + grip * 14) >> 12);
      int ty = y + (num_sin(bend) * (3400 + grip * 14) >> 12);
      skin_limb(hx, hy, 620 - grip * 2, tx, ty, 260 - grip, C_INK);
      skin_limb(hx, hy, 620 - grip * 2, x + (num_cos(a) * (far + 3400) >> 12), y - 9000, 420 - grip, C_INK);
    }
  }
  skin_close(0);
  fire_lamp(x, y, open ? 34 : 16, hue, (open ? 1300 : 420 + t->part) + beat * 3);
  if (open) dark_shine(x, y, hue, 8);
}

/* ---- The rose ---- */

/* The light of all colours that shine in the rose, together: the more there are
 * the whiter it is. */
static void rose_lamp(int x, int y, int reach, int strong){
  int part[3] = {0, 0, 0};
  int n = hues_back();
  if (!n) return;
  for (int i = 0; i < HUES; i++) if (hue_is_back(i)) for (int k = 0; k < 3; k++) part[k] += fire_part(i, k);
  int most = num_max(part[0], num_max(part[1], part[2]));
  scene_lamp(x, y, reach, strong * part[0] / most, strong * part[1] / most, strong * part[2] / most);
}

/* A petal: pointed towards the middle, widest a good way out. less makes one
 * that lies inside it. */
static void draw_petal(int i, int less, int colour){
  int x = petal_x(i, 46);
  int y = petal_y(i, 46);
  skin_limb(petal_x(i, 20 + less), petal_y(i, 20 + less), 700, x, y, 3300 - less * 220, colour);
  skin_limb(x, y, 3300 - less * 220, petal_x(i, 67 - less), petal_y(i, 67 - less), 800, colour);
}

/* When all three lamps burn and the gate stays shut all the same, the picture goes to the window, and there the petals
 * that have no light yet glimmer in their colours. */
#define WANTS_LOOK 150               /* ticks the picture stays there, */
#define WANTS_LONG 330               /* and ticks they glimmer, with the way there */
#define WANTS_PULSE 48               /* ticks from one glimmer to the next, */
#define WANTS_GLOWS 28               /* and how long each is */
static int wants;                    /* ticks that are left of that */

/* The window itself, its petals black glass or fire, and what falls from it down into the hall. */
static void draw_rose(void){
  if (!rose_x || num_abs(scene->view.x + SCREEN_W / 2 - rose_x) > SCREEN_W + 100) return;
  int x = rose_x << 8;
  int y = rose_y << 8;
  int n = hues_back();
  int waver = num_sin(play.time * 7) >> 8;
  if (game_near(x, y, 84)){
    skin_open();
    /* The leads: spokes between the petals, and three rings. */
    for (int i = 0; i < HUES; i++){
      int a = petal_angle(i) + TURN / HUES / 2;
      int c = num_cos(a);
      int s = num_sin(a);
      skin_limb(x + (c * 15 >> 4), y + (s * 15 >> 4), 560, x + (c * 76 >> 4), y + (s * 76 >> 4), 620, SKIN_COAL);
    }
    for (int i = 0; i < 32; i++){
      int a = i * TURN / 32;
      int b = a + TURN / 32;
      skin_limb(x + (num_cos(a) * 77 >> 4), y + (num_sin(a) * 77 >> 4), 900, x + (num_cos(b) * 77 >> 4), y + (num_sin(b) * 77 >> 4), 900, SKIN_COAL);
      if (i & 1) continue;
      b += TURN / 32;
      skin_limb(x + (num_cos(a) * 14 >> 4), y + (num_sin(a) * 14 >> 4), 620, x + (num_cos(b) * 14 >> 4), y + (num_sin(b) * 14 >> 4), 620, SKIN_COAL);
    }
    for (int i = 0; i < HUES; i++){
      int lit = hue_is_back(i);
      int fresh = home.on && home.hue == i ? num_max(0, 40 - num_abs(home.time - home.fly - 20)) : 0;
      int glows = !lit && wants % WANTS_PULSE > WANTS_PULSE - WANTS_GLOWS;
      skin_layer = 3;
      draw_petal(i, 0, lit ? SKIN_FIRE(i, 2 + (fresh > 20)) : glows ? SKIN_FIRE(i, 2) : C_PETAL + (i & 1) * 2);
      skin_layer = 4;
      draw_petal(i, 5, lit ? SKIN_FIRE(i, 3 + (fresh > 10)) : C_PETAL + (i & 1) * 2 + 1);
      skin_layer = 5;
      skin_limb(petal_x(i, 30), petal_y(i, 30), 260, petal_x(i, 58), petal_y(i, 58), 520 + waver * 8, lit ? SKIN_FIRE(i, 5 + (fresh > 20)) : C_PETAL + (i & 1) * 2);
      skin_layer = 4;
      /* A small round pane in each corner. */
      int a = petal_angle(i) + TURN / HUES / 2;
      skin_ball(x + (num_cos(a) * 65 >> 4), y + (num_sin(a) * 65 >> 4), 1100, lit && hue_is_back((i + 1) & 7) ? SKIN_FIRE(i, 4) : C_PETAL + 1);
    }
    skin_layer = 6;
    skin_ball(x, y, 11 << 8, n == HUES ? SKIN_WHITE : C_PETAL + 1);
    if (n == HUES) skin_ball(x, y, 7 << 8, SKIN_WHITE);
    skin_close(0);
  }
  if (!n) return;
  if (game_near(x, y, 230)) rose_lamp(x, y, 48, 900 + n * 150);
  /* It falls down through the hall, as far as the gloom lets it. */
  for (int k = 1; k < 7; k++){
    int ly = rose_y + k * 120;
    if (CELL_MAT(world_at(rose_x, ly)) >= GAS_END) break;
    if (game_near(x, ly << 8, 150)) rose_lamp(x, ly << 8, 44, (400 + n * 130) * (9 - k) / 9);
  }
}

/* ---- Light from where the colours are ---- */

/* The ways out of the hall look all alike. So from the one that leads to a missing colour some of its light falls into the
 * hall: a thing of the map says where that is. */
#define GLEAMS 8
struct Gleam {
  int x;                             /* cells; 0 if there is none for this hue */
  int y;
  int door;                          /* the signal that opens the door in it, or 0 */
};
static struct Gleam gleams[GLEAMS];
/* The colours, a bit for each, that have to be back before the way to that one is open. */
static unsigned char comes_after[HUES] = {0, 1 << HUE_CARBON, 1 << HUE_COPPER, 1 << HUE_CARBON, 0,
  1 << HUE_CARBON | 1 << HUE_COPPER | 1 << HUE_STRONTIUM | 1 << HUE_SODIUM | 1 << HUE_CRYOLITE, 1 << HUE_SODIUM, 1 << HUE_MAGNESIUM};

/* Is there light of that colour now? */
static int gleams_now(int hue){
  return gleams[hue].x && !hue_is_back(hue) && (back & comes_after[hue]) == comes_after[hue];
}

/* It breathes, and motes drift in on the draught. */
static void draw_gleam(int hue){
  int x = gleams[hue].x << 8;
  int y = gleams[hue].y << 8;
  if (!gleams_now(hue) || !game_near(x, y, 60)) return;
  int inwards = gleams[hue].x < rose_x ? 1 : -1;
  int beat = num_sin(play.time * 8 + hue * 200) >> 5;      /* -128 .. 128 */
  fire_lamp(x, y, 44, hue, 1500 + beat * 2);
  fire_lamp(x + inwards * (30 << 8), y + (14 << 8), 36, hue, 800 + beat);
  if (play.time % 7 == 0) spark_add(SPARK_GLINT, x + num_spread(1200), y + num_spread(4600), inwards * (90 + num_random(130)), 20 + num_random(50), 90, fire_tone(hue, 6), 1 + num_random(2) + SPARK_ADD);
}

/* Once the first or the second lamp burns, and its large letters have gone, the picture goes to where the light of the next
 * colour falls into the hall, and a door that is still shut there opens before his eyes: it is far away from both lamps, and
 * nothing beside them leads there. */
#define LOOKS_AFTER 200              /* ticks */
#define LOOKS_FOR 100
static int lamp_age[2];              /* ticks for which each of the two has been burning; -1: nothing is left to be shown */
static void tick_ahead(void){
  static char leads_to[2] = {HUE_SODIUM, HUE_MAGNESIUM};
  if (thing_shows()) return;
  for (int i = 0; i < 2; i++){
    int hue = leads_to[i];
    struct Gleam* g = &gleams[hue];
    if (lamp_age[i] < 0 || !(saved.lamps[play.stratum] >> i & 1) || ++lamp_age[i] < LOOKS_AFTER) continue;
    int shut = g->door && !thing_signal(g->door);
    if (!gleams_now(hue) || game_near(g->x << 8, g->y << 8, 0)) lamp_age[i] = -1;
    else if (shut) thing_show_work(g->door);
    else thing_show(g->x, g->y, LOOKS_FOR);
    if (!thing_shows()) continue;
    if (shut) thing_send(g->door, 1);
    lamp_age[i] = -1;
    return;
  }
}

/* ---- Gems above doors ---- */

#define CHORDS 8

/* Gems above a door, one for each colour the door wants. */
struct Chord {
  int x;                             /* cells: the middle of the row */
  int y;
  int hues;                          /* bits */
  int id;
  int waits;                         /* the first of the signals that its door waits for, */
  int signals;                       /* and how many there are */
  int answers;                       /* ticks for which that door still answers (thing.h) */
  int asked;                         /* ticks since it was hit or asked, from 1 on; 0: everything has been shown */
};
static struct Chord chords[CHORDS];
static int chord_count;

#define GEM_STEP 11                  /* cells from one to the next */

/* When their door is hit, or asked with E, the gems of the colours that are still missing flare up, one after the other and
 * each in its own colour, and then a few times again: no door down here says in words which ones it wants. How bright the
 * nth of them is now, 0 .. 256. */
#define GEM_AFTER 9                  /* ticks from one gem to the next */
#define GEM_AGAIN 46                 /* and from one time to the next, */
#define GEM_RISE 8                   /* of which so many bring it up to its brightest */
#define GEM_TIMES 3
static int gem_flares(struct Chord* c, int nth){
  int t = c->asked - 1 - nth * GEM_AFTER;
  if (!c->asked || t < 0 || t >= GEM_TIMES * GEM_AGAIN) return 0;
  t %= GEM_AGAIN;
  return t < GEM_RISE ? t * 256 / GEM_RISE : (GEM_AGAIN - t) * 256 / (GEM_AGAIN - GEM_RISE);
}

/* Is their door asked just now? Then each of these gems also sounds, in the note of its colour. */
static void tick_gems(struct Chord* c){
  int answers = thing_answers(c->waits, c->signals);
  if (answers > c->answers) c->asked = 1;
  else if (c->asked && ++c->asked > HUES * GEM_AFTER + GEM_TIMES * GEM_AGAIN) c->asked = 0;
  c->answers = answers;
  int nth = 0;
  for (int i = 0; c->asked && i < HUES; i++){
    if (!(c->hues >> i & 1) || hue_is_back(i)) continue;
    if (c->asked == 1 + nth * GEM_AFTER) sound_play(SFX_BELL, 170, notes[i]);
    nth++;
  }
}

/* Gems of colours that are back burn; the others only show which ones are missing. */
static void draw_chord(struct Chord* c){
  if (!game_near(c->x << 8, c->y << 8, 60)) return;
  int n = 0;
  int k = 0;
  int missing = 0;
  for (int i = 0; i < HUES; i++) n += c->hues >> i & 1;
  skin_open();
  for (int i = 0; i < HUES; i++){
    if (!(c->hues >> i & 1)) continue;
    int x = (c->x << 8) + ((2 * k - n + 1) * GEM_STEP << 7);
    int y = c->y << 8;
    int light = hue_is_back(i) ? 256 : gem_flares(c, missing++);
    skin_layer = 1;
    skin_ball(x, y, 1240, SKIN_COAL);
    skin_layer = 2;
    skin_ball(x, y, 900, SKIN_FIRE(i, light * 4 >> 8));
    skin_layer = 3;
    if (light > 64) skin_ball(x - 120, y - 160, 520, SKIN_FIRE(i, 2 + (light >> 6)));
    if (light) fire_lamp(x, y, 9 + (hue_is_back(i) ? 0 : light >> 5), i, (hue_is_back(i) ? 420 : 900) * light >> 8);
    k++;
  }
  skin_close(0);
}

/* ---- All of it ---- */

#define HINTS 16
static char* hints[HINTS] = {
  "The dark itself lies here, and drinks your fire. Leap out of it, or burn it away.",
  "A watch light. Set it on fire: it warms you, and if you go out you wake up beside it.",
  "They drink light. Let one burn until the watch is over.",
  "What is forgotten is only there while light falls on it.",
  "Black glass. Nothing holds on to it. Fire below carries whoever glides.",
  "The rails are only there in its own light. Run with it. Signals want green fire.",
  "Three flowers want light at the same time. Leave some behind: braziers, flares.",
  "Everything is the wrong way round here. Fire makes ice, and the ice is warm.",
  "They come down in the dark. White fire drives them up.",
  "Three eyes drink your fire. White fire blinds one: then burn it out. Put out all three, then take the light.",
  "It has no shape of its own, and borrows others. Hit them anywhere: each one falls apart when it has had enough.",
  "It has the last colour, violet. It runs, and looks back: it wants to be caught.",
  "Stay with it. Keep it warm.",
  "It is cold here. Nothing burns in the bowl.",
  "It does not dare to come closer. Stay with it for a while, then go to the fire.",
  "When it draws breath it swallows whatever comes. Feed it fire."
};

void damp_hint(int number){ game_hint(hints[number - 20]); }
int damp_warn(int number){ return game_warn(hints[number - 20]); }
void damp_past(int number){ game_past(hints[number - 20]); }
void damp_story(int number){ game_story(hints[number - 20]); }
void damp_stays(char* goal){ draught_stays(land_says(goal, 0)); }

static int learnt;                   /* a bit for each hint whose places on the map have been crossed out in this world */
void damp_learnt(int number){
  int bit = 1 << (number - 20);
  game_learnt(hints[number - 20]);
  if (learnt & bit) return;
  learnt |= bit;
  for (int i = 0; i < land->things; i++) if (land->thing[i].value == number && thing_same(land->thing[i].kind, "hint")) game_do(i);
}

/* How often he has tried something in vain. */
#define TRY_LONG 60                  /* ticks: a whole volley is one try */
struct Tries {
  int count;
  int last;                          /* play.time of the latest one */
};
static struct Tries vain[HINTS];     /* what each hint is about */
static struct Tries refused[HUES];   /* HUES: other fire where that one was wanted */

/* Once more. Returns 1 with every `most`-th try. */
static int try_again(struct Tries* t, int most){
  if (t->count && play.time - t->last < TRY_LONG && play.time >= t->last) return 0;
  t->last = play.time;
  return ++t->count % most == 0;
}

void damp_fails(int number, int most){
  if (try_again(&vain[number - 20], most)) damp_warn(number);
}

/* The latest thing that has flared up: its light falls on all that is around it. */
#define FLARE_LONG 26                /* ticks */
#define FLARE_AGAIN 40               /* and so many from one to the next */
#define FLARE_FAR 46                 /* cells that it lights */
struct Flare {
  int left;                          /* ticks, down to FLARE_LONG - FLARE_AGAIN */
  int x;                             /* 1/256 cells */
  int y;
  int hue;
};
static struct Flare flare;

void damp_flares(int x, int y, int hue){
  if (flare.left > FLARE_LONG - FLARE_AGAIN) return;
  flare.left = FLARE_LONG;
  flare.x = x;
  flare.y = y;
  flare.hue = hue;
  sound_play(SFX_BELL, 110, notes[hue]);
  spark_fire(SPARK_SPARK, x, y, 12, 900, 0, -160, hue);
  spark_fire(SPARK_GLINT, x, y, 10, 500, 0, 0, hue);
}

/* It goes out again. */
static void tick_flare(void){ if (flare.left > FLARE_LONG - FLARE_AGAIN) flare.left--; }

/* Its light, which fades with it. */
static void draw_flare(void){
  if (flare.left > 0) fire_lamp(flare.x, flare.y, FLARE_FAR, flare.hue, flare.left * 90);
}

#define VOLLEYS 5                    /* with the wrong fire, before the crystal of the right one is shown */
void damp_refuses(int x, int y, int hue){
  damp_flares(x, y, hue);
  if (!try_again(&refused[hue], VOLLEYS)) return;
  game_struck(x, y);
  game_wants(hue);
}

/* The colours, a bit for each, that a door wants with gems above it that send this signal. */
static int hues_for(int signal){
  for (int i = 0; i < chord_count; i++) if (chords[i].id == signal) return chords[i].hues;
  return 0;
}

/* What opens the doors of this place. Those that wait for colours show with their gems which ones, and say nothing. */
static char* door_wants(int signal){
  if ((signal >= SIGNAL_HUE && signal < SIGNAL_HUE + HUES) || signal == SIGNAL_GEMS) return NULL;
  if (signal == SIGNAL_KEPT) return walk_door_wants();
  if (signal == SIGNAL_WARM) return "Shut. Not all of them sit at the fire yet.";
  return "Shut. It opens from the other side.";
}

/* ---- What the gate wants ---- */

/* Three lamps, as everywhere, and all eight colours: the small window in the corner of the picture counts them. For the map
 * one line has the numbers and another one names what is missing, or if there is no room for that says what its drops mean
 * (charted). Everywhere else the third lamp opens the gate. Where it does not, because colours are missing, the picture shows
 * the window instead and which ones those are. */
#define ERRAND_LONG 80
#define ERRAND_NAMES 2
static char* errand(int n){
  static char line[ERRAND_LONG];
  int lamps = num_bits(saved.lamps[play.stratum] & LIT_LAMPS);
  int colours = hues_back();
  if (lamps == 3 && colours == HUES) return n ? NULL : "The gate is open. Something waits.";
  if (n == 0){
    add_words(line, ERRAND_LONG, add_words(line, ERRAND_LONG, 0, word_with("The gate: #/3 lamps, ", lamps)), word_with("#/8 colours.", colours));
    return line;
  }
  if (n > 0){
    if (n > 1 || colours == HUES) return NULL;
    return HUES - colours <= ERRAND_NAMES ? with_missing("Missing: #.", ALL_HUES) : "Drops: the colours that are missing.";
  }
  if (lamps == 3 && colours < HUES && thing_show(rose_x, rose_y - ROSE_LOOK, WANTS_LOOK)) wants = WANTS_LONG;
  return NULL;
}

/* The colours that are missing are on the map, each in its own ink where it hangs: at first only the one that he comes to by
 * himself, and all of them once he has seen the window. The last one has no glass, and is wherever its thief is. */
static int charted(int n, int* x, int* y, int* ink){
  for (int i = 0; i < HUES; i++){
    if (hue_is_back(i) || tears[i].state == TEAR_NONE || (!back && i != HUE_CARBON) || (tears[i].kept && !twin_where(x, y)) || n--) continue;
    if (!tears[i].kept){
      *x = tears[i].x;
      *y = tears[i].y;
    }
    *ink = fire_ink(i);
    return 1;
  }
  return 0;
}

/* What the door with the five gems waits for: the colours that are missing. That of the gallery: the lights that do not
 * burn. And the one before the gate also wants a colour that no glass holds. */
static int opener(int signal, int n, int* x, int* y){
  if (signal == SIGNAL_KEPT) return light_out(n, x, y);
  if (signal == SIGNAL_HUE + HUE_POTASSIUM) return n == 0 && twin_where(x, y);
  for (int i = 0; signal == SIGNAL_GEMS && i < HUES; i++){
    if (!(hues_for(signal) >> i & 1) || hue_is_back(i) || n--) continue;
    *x = tears[i].x;
    *y = tears[i].y;
    return 1;
  }
  return 0;
}

/* The window as it is by now, as small as an icon, beside the lamps in the corner. Its pixels only change when a colour
 * has come back, or when a page has had its place for something else. */
#define ROSE_INSIDE 3                /* screen pixels from its middle to where a leaf begins, */
#define ROSE_OUTSIDE 14              /* and to where it ends */
#define ROSE_LEAD 0x0112             /* the leads between the leaves, 4 bits for each of blue, green and red */
static void status(int x, int y){
  static struct Icon* blank;
  static int painted = -1;           /* the colours in the icon that is there */
  if (!blank) blank = hud_find("pointer");
  hud_icon(PLACE_OWN, blank, x, y);
  if (!hud_holds(PLACE_OWN, blank)) painted = -1;
  else if (painted != back){
    volatile unsigned short* out = hud_pixels(PLACE_OWN);
    painted = back;
    for (int i = 0; i < ICON_W * ICON_W; i++){
      int dx = 2 * (i % ICON_W) + 1 - ICON_W;              /* half pixels */
      int dy = 2 * (i / ICON_W) + 1 - ICON_W;
      int far = num_length(dx * 16, dy * 16) >> 5;
      int leaf = num_angle(dx * 64, dy * 64) - petal_angle(0) + TURN / HUES / 2 & TURN - 1;
      int hue = leaf * HUES / TURN;
      int aside = num_abs(leaf % (TURN / HUES) - TURN / HUES / 2) * far >> 4;                  /* from the middle line of its leaf */
      int lead = far <= ROSE_INSIDE || aside > 3 * far - 6;
      out[i] = far > ROSE_OUTSIDE + 1 ? ICON_CLEAR : far > ROSE_OUTSIDE || lead ? ROSE_LEAD : fire_screen(hue, hue_is_back(hue) ? 5 : 1);
    }
  }
}

/* The colours, from what was done here before. */
static void remember(void){
  back = 0;
  for (int i = 0; i < land->things; i++){
    struct Thing* t = &land->thing[i];
    if (thing_same(t->kind, "tear") && game_done(i)) back |= 1 << (t->value & 7);
  }
}

/* A new world begins: forget the last one. */
static void dress(void){
  /* The twin is Wick with all warmth taken out. */
  for (int i = 0; i < 8; i++) skin_tone[C_TWIN + i] = skin_mix(5 + i * 5, 7 + i * 8, 12 + i * 11, 0);
  skin_tone[C_TWIN + 8] = skin_mix(196, 236, 255, 1);
  skin_tone[C_TWIN + 9] = skin_mix(6, 10, 16, 0);
  for (int i = 0; i < 6; i++) skin_tone[C_TWIN + 10 + i] = skin_mix(30 + i * 14, 44 + i * 18, 60 + i * 20, 0);
  for (int i = 0; i < 4; i++){
    skin_tone[C_PETAL + i] = skin_mix(22 + i * 14, 24 + i * 15, 34 + i * 18, 0);
    skin_tone[C_PETAL + 4 + i] = skin_mix(60 + i * 40, 66 + i * 42, 84 + i * 42, 0);
  }
  skin_tone[C_INK] = skin_mix(4, 6, 9, 0);
  skin_tone[C_INK + 1] = skin_mix(14, 24, 34, 0);
  skin_tone[C_INK + 2] = skin_mix(38, 66, 84, 0);
  skin_tone[C_INK + 3] = skin_mix(110, 160, 186, 0);
  skin_tone[C_CLOTH] = skin_mix(58, 26, 18, 0);
  skin_tone[C_CLOTH + 1] = skin_mix(104, 48, 32, 0);
  skin_tone[C_CLOTH + 2] = skin_mix(150, 74, 48, 0);
  skin_tone[C_CLOTH + 3] = skin_mix(190, 116, 76, 0);
  for (int i = 0; i < HUES; i++) tears[i].state = TEAR_NONE;
  for (int i = 0; i < WISPS; i++) wisps[i].left = 0;
  for (int i = 0; i < GLEAMS; i++) gleams[i].x = 0;
  for (int i = 0; i < 2; i++) lamp_age[i] = saved.lamps[play.stratum] >> i & 1 ? -1 : 0;
  home.on = 0;
  rose_x = 0;
  wants = 0;
  chord_count = 0;
  learnt = 0;
  flare.left = 0;
  for (int i = 0; i < HINTS; i++) vain[i].count = 0;
  for (int i = 0; i < HUES; i++) refused[i].count = 0;
  remember();
  dark_begin();
  lights_begin();
  rooms_begin();
  twin_begin();
  shape_begin();
  shadows_dress();
  foes_begin();
  walk_begin();
}

/* The strand a drop hangs by, from the ceiling down to where the painted one
 * begins, in its colour. */
static void hang_strand(int x, int y){
  int colour = world_wall[(y << WORLD_SHIFT) + x];
  for (int i = 0; i < 200 && !IS_FIRM(CELL_MAT(world_at(x, y - i))); i++)
    for (int k = -1; k <= 1; k++) world_wall[(y - i << WORLD_SHIFT) + x + k + (num_sin(i * 17) >> 11)] = colour;
}

#define DROP_X 18                    /* the middle of the glass in the prop "hang-d" */
#define DROP_Y 41

/* Things of the map: the drops, the rose and the gems are known here, all others in the files of
 * this name. */
static int thing(struct Thing* t, int number){
  if (thing_same(t->kind, "tear")){
    int hue = t->value & 7;
    struct Tear* r = &tears[hue];
    struct Stamp* s = look_stamp(game_look, "hang-d");
    r->x = t->x;
    r->y = t->y;
    r->thing = number;
    r->timer = 0;
    r->part = 0;
    r->hold = FINGERS;
    r->held = 0;
    r->loose = 0;
    r->seen = 0;
    r->flies = 0;
    r->tells = TEAR_NONE;
    r->kept = thing_same(t->word, "kept");
    r->state = game_done(number) ? TEAR_EMPTY : thing_same(t->word, "open") ? TEAR_OPEN : TEAR_SHUT;
    if (s && !r->kept){
      land_stamp(s, t->x - DROP_X, t->y - DROP_Y + s->h, 0);
      hang_strand(t->x - 6, t->y - DROP_Y);
      hang_strand(t->x + 6, t->y - DROP_Y);
    }
    return 1;
  }
  if (thing_same(t->kind, "rose")){
    rose_x = t->x;
    rose_y = t->y;
    return 1;
  }
  if (thing_same(t->kind, "gleam")){
    struct Gleam* g = &gleams[t->value & 7];
    g->x = t->x;
    g->y = t->y;
    g->door = t->more;
    return 1;
  }
  if (thing_same(t->kind, "chord")){
    if (chord_count >= CHORDS) return 1;
    struct Chord* c = &chords[chord_count++];
    c->x = t->x;
    c->y = t->y;
    c->id = t->value;
    c->hues = 0;
    c->answers = 0;
    c->asked = 0;
    /* A door for one colour waits for that, the one before the gate for all of them one by one, and any other for what is sent
     * from here when all its gems burn. */
    c->waits = c->id;
    c->signals = 1;
    for (int i = 1; t->word[i]; i++){
      int hue = t->word[i] - '0' & 7;
      c->hues |= 1 << hue;
      if (!c->id) c->waits = SIGNAL_HUE + hue;
    }
    if (c->hues == ALL_HUES){
      c->waits = SIGNAL_HUE;
      c->signals = HUES;
    }
    return 1;
  }
  return dark_thing(t, number) || lights_thing(t, number) || rooms_thing(t, number) || walk_thing(t, number) || twin_thing(t, number) || shape_thing(t, number);
}

/* Once it is day all of this is a quiet place. */
static void tick_day(void){
  if (last.stage != LAST_DAY) return;
  foes_day();
  dark_day();
}

/* What needs the finished world around it. The fingers that have let go already do not do so before his eyes once more. */
static void enter(void){
  for (int i = 0; i < HUES; i++){
    if (hue_is_back(i)) damp_learnt(trial_hint[i]);
    tears[i].part = trial_part(i);
    tears[i].hold = fingers(&tears[i]);
  }
  dark_enter();
  lights_enter();
  walk_enter();
  shape_enter();
}

/* He has rested or gone out: whatever is not done for good is as it was. */
static void rest(void){
  remember();
  if (home.on) home.on = 0;
  for (int i = 0; i < WISPS; i++) wisps[i].left = 0;
  for (int i = 0; i < HUES; i++) if (tears[i].state == TEAR_LEAPS) tears[i].state = TEAR_OPEN;
  lights_rest();
  foes_rest();
  rooms_rest();
  walk_rest();
  twin_rest();
  shape_rest();
}

/* The colours decide what is open; then each file has its turn. */
static void tick(void){
  for (int i = 0; i < HUES; i++) thing_send(SIGNAL_HUE + i, hue_is_back(i));
  for (int i = 0; i < chord_count; i++){
    thing_send(chords[i].id, (back & chords[i].hues) == chords[i].hues);
    tick_gems(&chords[i]);
  }
  if ((foes_eyes_out() & 7) == 7 && !wisps_for(HUE_SULPHUR)) hue_free(HUE_SULPHUR);
  if (home.on) tick_home();
  else tick_ahead();
  if (wants) wants--;
  tick_tears();
  tick_wisps();
  tick_flare();
  dark_tick();
  lights_tick();
  rooms_tick();
  walk_tick();
  twin_tick();
  shape_tick();
  tick_day();
}

/* From the back to the front. */
static void draw(void){
  dark_draw();
  draw_rose();
  for (int i = 0; i < GLEAMS; i++) draw_gleam(i);
  for (int i = 0; i < chord_count; i++) draw_chord(&chords[i]);
  for (int i = 0; i < HUES; i++) draw_tear(&tears[i], i);
  lights_draw();
  rooms_draw();
  shadows_draw();
  walk_draw();
  twin_draw();
  chair_draw();
  shape_draw();
  draw_flare();
  for (int i = 0; i < WISPS; i++) if (wisps[i].left) draw_flight(wisps[i].x, wisps[i].y, wisps[i].hue, FLAME_WISP);
  if (home.on && home.time < home.fly) draw_flight(home.x, home.y, home.hue, FLAME_WHOLE);
}

/* The kinds of creatures, and memory for what is too large for this program's own. */
static void init(void){
  dark_init();
  rooms_init();
  shadows_init();
  twin_init();
  shape_init();
  chair_init();
  walk_init();
  nest_init();
}

/* What the game calls, and the hints of this stratum. */
void stratum7(struct Stratum* s){
  s->boss_music = MUSIC_DAMP;
  s->init = init;
  s->dress = dress;
  s->enter = enter;
  s->steer = rooms_steer;
  s->tick = tick;
  s->draw = draw;
  s->front = nest_front;
  s->thing = thing;
  s->rest = rest;
  s->hints = hints;
  s->hint_count = HINTS;
  s->shut = door_wants;
  s->riddle = riddle;
  s->errand = errand;
  s->charted = charted;
  s->opener = opener;
  s->status = status;
}
