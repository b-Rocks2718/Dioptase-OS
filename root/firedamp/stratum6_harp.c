/* The great harp of the Salt Cathedral: it plays a few notes, and each of them stays as a bead on the wire above
 * it until the same fire has come back; stratum6.h. Main process.
 *
 * It is a creature as far as the rest of the game is concerned, so that whatever
 * Wick has, a spit, a beam or a ring of fire, can touch its strings. */
#include "plat.h"
#include "num.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "sound.h"
#include "thing.h"
#include "land.h"
#include "stratum6.h"

#define STRINGS 7                    /* by the rainbow, as foes_rainbow has them */

/* On the picture "feature-c", from its middle: where they are painted. */
static int string_x[STRINGS] = {-40, -31, -23, -11, 0, 18, 35};
static int string_top[STRINGS] = {-50, -49, -47, -41, -35, -31, -32};
static int string_end[STRINGS] = {38, 35, 32, 28, 24, 18, 13};
static int ring[STRINGS];            /* how strongly each sounds, 0..256 */

/* What it plays is how the psalm of the organ begins: the string of each note, and the place of its bead on the wire
 * that is bent over the harp from wheel to wheel. */
#define NOTES 5
static int tune[NOTES] = {0, 6, 1, 5, 2};
static int bead_x[NOTES] = {-44, -22, 0, 22, 44};
static int bead_y[NOTES] = {-61, -67, -69, -67, -61};
#define WIRE_FOOT 57                 /* cells from its middle to a wheel, */
#define WIRE_LOW -48                 /* and how high those reach */

/* It never asks for more than two at a time: so many notes it has played at the end of each round. */
#define ROUNDS 3
static int round_plays[ROUNDS] = {2, 4, 5};
static int played;                   /* notes that hang on the wire */
static int answered;                 /* the first of them that have come back */
static int hangs[NOTES];             /* ticks since each was played: its bead rises first */

#define HARP_SLEEPS 0                /* nobody is there */
#define HARP_PLAYS 1
#define HARP_LISTENS 2
#define HARP_LIKES 3                 /* a round is complete */
#define HARP_THANKS 4                /* and so is the tune */

#define NOTE_TICKS 30
#define RISES 24                     /* ticks in which a bead gets from its string to the wire */
#define REMINDS 200                  /* and after which the string of the next one sounds again, softly */
#define THANKS_WAITS 27              /* ticks before it plays all of them once more, for thanks, */
#define THANKS_TICKS 9               /* from one string to the next, */
#define THANKS_OPENS 170             /* until its door opens, */
#define THANKS_ENDS 240              /* and until it is silent */
#define ROOM 170                     /* cells: whoever is nearer than that is asked */
#define LINGERS 3                    /* points: what burns on is no answer */
#define SORE_FOR 45                  /* ticks for which it shudders, and is not asked what was wrong */
#define SLOW 40                      /* and for which more of the fire that was right does no harm */
static int sore;
static int since;                    /* ticks since the last answer */

/* Where it is, 1/256 cells, and when it last was there. */
static int harp_x;
static int harp_y;
static int harp_time;
static int replay;                   /* he has asked it to play once more */

void harp_clear(void){
  played = 0;
  answered = 0;
  sore = 0;
  replay = 0;
  harp_time = -9;
  for (int i = 0; i < STRINGS; i++) ring[i] = 0;
}

/* The string that sounds in a hue, or -1. */
static int string_of(int hue){
  for (int i = 0; i < STRINGS; i++) if (foes_rainbow(i) == hue) return i;
  return -1;
}

/* The hue of note k. */
static int note_hue(int k){ return foes_rainbow(tune[k]); }

/* A string sounds, as a bell and as a voice, and glitters from its upper end to its foot. */
static void pluck(struct Beast* b, int i, int loud){
  int hue = foes_rainbow(i);
  ring[i] = num_max(ring[i], num_min(loud + 60, 256));
  /* The bell was recorded on D: three quarters are the same note an octave below. */
  sound_play(SFX_BELL, loud, foes_note(hue) * 3 / 4);
  sound_play(SFX_CHOIR, loud / 2, foes_note(hue));
  for (int k = 0; k < 8; k++)
    spark_add(SPARK_GLINT, b->x + (string_x[i] << 8), b->y + ((string_top[i] + (string_end[i] - string_top[i]) * k / 8) << 8), num_spread(160), num_spread(60), 24 + num_random(20), fire_tone(hue, 5), 1 + SPARK_ADD);
}

/* It plays note k: the bead of a new one leaves its string for the wire, and one that has been answered flares up. */
static void play_note(struct Beast* b, int k){
  pluck(b, tune[k], k < answered ? 130 : 220);
  if (k < played) return;
  played = k + 1;
  hangs[k] = 0;
}

/* It plays all notes of its round in a row, and waits for the new ones to come back: they can as soon as they hang on
 * the wire. When it has got all of them it thanks, and from then on its signal is on. What has come back counts for
 * good. */
static void harp_think(struct Beast* b){
  int near = b->far < ROOM && !play.died && !play.held;
  harp_x = b->x;
  harp_y = b->y;
  harp_time = play.time;
  for (int i = 0; i < STRINGS; i++) ring[i] = num_toward(ring[i], 0, 4);
  for (int k = 0; k < played; k++) hangs[k]++;
  if (sore) sore--;
  since++;
  b->shown = answered < played;
  if (game_done(b->thing) && b->state != HARP_THANKS){
    played = NOTES;
    answered = NOTES;
    for (int k = 0; k < NOTES; k++) hangs[k] = RISES;
    thing_send(b->e, 1);
    return;
  }
  if (replay && b->state != HARP_THANKS) beast_go(b, HARP_PLAYS);
  replay = 0;
  if (b->state == HARP_SLEEPS){
    if (near && b->timer > 40) beast_go(b, HARP_PLAYS);
  } else if (b->state == HARP_PLAYS){
    int round = 0;
    while (round_plays[round] <= answered) round++;
    int k = b->timer / NOTE_TICKS;
    if (b->timer % NOTE_TICKS == 1 && k < round_plays[round]) play_note(b, k);
    if (k >= round_plays[round]) beast_go(b, HARP_LISTENS);
  } else if (b->state == HARP_LISTENS){
    if (!near) beast_go(b, HARP_SLEEPS);
    else if (b->timer % REMINDS == REMINDS - 1) pluck(b, tune[answered], 90);
  } else if (b->state == HARP_LIKES){
    if (b->timer > 50) beast_go(b, HARP_PLAYS);
  } else {
    /* All of it once more, and then from one end to the other and back. Only then the door opens, because the picture goes
     * there. */
    if (b->timer > THANKS_WAITS && b->timer % THANKS_TICKS == 1){
      int k = (b->timer - THANKS_WAITS) / THANKS_TICKS;
      int i = k < NOTES ? tune[k] : k < NOTES + STRINGS ? k - NOTES : NOTES + 2 * STRINGS - 2 - k;
      if (i >= 0) pluck(b, i, 210);
    }
    if (b->timer == THANKS_OPENS) thing_send(b->e, 1);
    if (b->timer > THANKS_ENDS) beast_go(b, HARP_SLEEPS);
  }
}

/* What has touched it flies to its string, and on to the wire. */
static void fly(struct Beast* b, int i, int k, int x, int y){
  int to_x = b->x + (string_x[i] << 8);
  int to_y = b->y + ((string_top[i] + string_end[i]) << 7);
  int hue = foes_rainbow(i);
  for (int n = 0; n < 10; n++){
    int time = 12 + num_random(8);
    spark_add(SPARK_GLINT, x + num_spread(900), y + num_spread(900), (to_x - x) / time, (to_y - y) / time, time, fire_tone(hue, 5), 1 + (n & 1) + SPARK_ADD);
    if (k >= 0) spark_add(SPARK_GLINT, to_x + num_spread(500), to_y + num_spread(2000), (b->x + (bead_x[k] << 8) - to_x) / time, (b->y + (bead_y[k] << 8) - to_y) / time, time, fire_tone(hue, 6), 1 + (n & 1) + SPARK_ADD);
  }
}

/* Fire of a hue has touched it, no matter where: it is the hue that finds its string. */
static int harp_struck(struct Beast* b, int points, int hue, int x, int y){
  int i = string_of(hue);
  if (points <= LINGERS || b->state == HARP_THANKS) return 0;
  /* Before it has played, and when all of it has been answered, it is only a harp. The rest of what was right belongs
   * to the same answer. */
  if (answered == played || (answered && i == tune[answered - 1] && since < SLOW)){
    if (i >= 0 && ring[i] < 100){
      pluck(b, i, 60);
      fly(b, i, -1, x, y);
    }
    return 0;
  }
  if (i != tune[answered]){
    if (sore) return 0;
    /* Like a hand laid on all of them at once. */
    sore = SORE_FOR;
    for (int k = 0; k < STRINGS; k++) ring[k] = num_max(ring[k], 60);
    if (i >= 0) sound_play(SFX_CHOIR, 200, foes_note(hue) * 15 / 16);
    game_shake(200);
    return 0;
  }
  pluck(b, i, 256);
  fly(b, i, answered, x, y);
  answered++;
  since = 0;
  if (answered == NOTES){
    game_do(b->thing);
    game_flash(50);
    beast_go(b, HARP_THANKS);
  }
  for (int r = 0; r < ROUNDS - 1; r++) if (answered == round_plays[r]) beast_go(b, HARP_LIKES);
  return 0;
}

#define HARP_HALF 64                 /* cells */
#define HARP_TOP 84
#define HARP_FLOOR 60
/* It can be touched all over the picture and wherever somebody stands before it, down to the floor. */
static int harp_touches(struct Beast* b, int x, int y, int r){
  int dy = y - b->y;
  return num_abs(x - b->x) < (HARP_HALF << 8) + r && dy > -(HARP_TOP << 8) - r && dy < (HARP_FLOOR << 8) + r;
}

/* Key E beside it: it plays, and says what it is waiting for. That is written below its strings, so that these can be
 * seen. */
#define ASK_X 40
#define ASK_Y 38
char* harp_asked(int now, int* x, int* y){
  if (play.time - harp_time > 1 || play.time < harp_time || answered == NOTES) return NULL;
  if (num_abs(wick.x - harp_x) > (HARP_HALF + 8) << 8 || num_abs(wick.y - harp_y) > (HARP_FLOOR + 4) << 8) return NULL;
  *x = harp_x + (ASK_X << 8);
  *y = harp_y + (ASK_Y << 8);
  if (now){
    replay = 1;
    game_tell(land_says("harp", 0));
  }
  return "E";
}

/* A string swings, more slowly the longer it is, and glows as long as it does. A bead of salt at its foot tells its
 * colour even when it is silent. */
static void draw_string(struct Beast* b, int i){
  int hue = foes_rainbow(i);
  int x = b->x + (string_x[i] << 8);
  int top = b->y + (string_top[i] << 8);
  int end = b->y + (string_end[i] << 8);
  int swing = (num_sin(play.time * (150 + i * 22)) * ring[i] >> 12) * 5 / 2;
  if (sore) swing += num_spread(260);
  int lit = num_max(ring[i], answered == NOTES ? 120 : 0);
  skin_open();
  if (lit > 20){
    /* Its colour has to be seen, so it is never white hot. */
    int fat = 260 + lit;
    int heat = 3 + (lit > 100) + (lit > 200);
    skin_limb(x, top, 200, x + swing, top + end >> 1, fat, SKIN_FIRE(hue, heat - 1));
    skin_limb(x + swing, top + end >> 1, fat, x, end, 200, SKIN_FIRE(hue, heat - 1));
    skin_layer = 1;
    skin_limb(x, top, 150, x + swing, top + end >> 1, fat / 2, SKIN_FIRE(hue, heat));
    skin_limb(x + swing, top + end >> 1, fat / 2, x, end, 150, SKIN_FIRE(hue, heat));
  }
  skin_layer = 2;
  skin_ball(x, end + 300, 560, SKIN_BRASS);
  skin_layer = 3;
  skin_ball(x, end + 250, 400, SKIN_FIRE(hue, lit > 100 ? 6 : 4));
  skin_close(0);
  if (lit > 40) fire_lamp(x, top + end >> 1, 20 + lit / 14, hue, lit * 5);
}

/* The wire with its rings, and the notes that hang on it: those that have come back burn, and in the place of the next
 * one there is the salt that it wants, which shakes when another has come. */
static void draw_wire(struct Beast* b){
  int from_x = b->x - (WIRE_FOOT << 8);
  int from_y = b->y + (WIRE_LOW << 8);
  for (int k = 0; k <= NOTES; k++){
    int to_x = k < NOTES ? b->x + (bead_x[k] << 8) : b->x + (WIRE_FOOT << 8);
    int to_y = b->y + ((k < NOTES ? bead_y[k] : WIRE_LOW) << 8);
    skin_open();
    skin_limb(from_x, from_y, 230, to_x, to_y, 230, SKIN_BRASS);
    skin_close(0);
    from_x = to_x;
    from_y = to_y;
  }
  for (int k = 0; k < NOTES; k++){
    int hue = note_hue(k);
    int x = b->x + (bead_x[k] << 8);
    int y = b->y + (bead_y[k] << 8);
    int next = k == answered && k < played && hangs[k] >= RISES;
    glass_bead(x, y, k < played && hangs[k] >= RISES ? hue : -1, k < answered, 400);
    if (k < answered) fire_lamp(x, y, 14 + ring[tune[k]] / 20, hue, 420 + ring[tune[k]] * 3);
    if (next) sign_show(x + choir_shakes(sore), y, hue);
    if (k >= played || hangs[k] >= RISES) continue;
    /* On its way: up along its string, and from there to its ring. */
    int t = hangs[k] * 256 / RISES;
    int way = t * (512 - t) >> 8;
    int sx = b->x + (string_x[tune[k]] << 8);
    int sy = b->y + (string_end[tune[k]] << 8);
    int at_x = sx + (x - sx) * (way * way >> 8) / 256;
    int at_y = sy + (y - sy) * way / 256;
    skin_open();
    skin_ball(at_x, at_y, 1000, SKIN_FIRE(hue, 4));
    skin_layer = 1;
    skin_ball(at_x, at_y, 640, SKIN_FIRE(hue, 7));
    skin_close(0);
    fire_lamp(at_x, at_y, 18, hue, 700);
    spark_add(SPARK_GLINT, at_x + num_spread(400), at_y + num_spread(400), num_spread(60), 60, 26, fire_tone(hue, 5), 1 + SPARK_ADD);
  }
}

/* What sounds and what is wanted; the harp itself is painted on the wall. */
static void harp_draw(struct Beast* b){
  for (int i = 0; i < STRINGS; i++) draw_string(b, i);
  draw_wire(b);
}

/* Make the harp known as a kind of creature. */
void harp_init(void){
  struct Kind* k = beast_kind("harp", 99, 34 << 8, 0, harp_think, harp_draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_BOSS;
  k->struck = harp_struck;
  k->touches = harp_touches;
}
