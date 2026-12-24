/* The Choir of the Salt Cathedral, and the novice who still practises alone;
 * stratum6.h. Main process.
 *
 * Every voice has a hue. It sings only in turn, and only while it does so its
 * mouth is open, and only to fire of its own hue; any other is given back. That salt
 * hangs above its head meanwhile (sign.c), since the light of a hall in which
 * two of them sing tells nobody their hues. What comes out of a mouth does what the
 * salt of that hue does when Wick burns it: copper's
 * notes bounce, strontium's stick and burn, sodium's burst, potassium's find their
 * way, magnesium's are there at once, cryolite's are icicles, and sulphur's creep.
 *
 * Five of the seven have to be silenced. The two that are left become the eyes of
 * one enormous face, and keep their hues: it yields to these two and to no other, and
 * to each only until it has taken its share. When little is left of it, it calls the
 * seven back, and they sing together, once (stratum6_arcade.c); whoever has lived
 * through that finds it hanging open.
 *
 * Whatever hurts is announced: needles of light close on the mouth or the eye out of
 * which something is about to fly, a circle on the place where a hand will strike, and
 * where a ring is about to meet Wick it is a band without gaps. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "land.h"
#include "skin.h"
#include "act.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "flame.h"
#include "mote.h"
#include "spit.h"
#include "sound.h"
#include "thing.h"
#include "deep.h"
#include "stratum6.h"

/* Moves by cast: an old man, a woman with a crown, a child. */
static int voice_waits[3];
static int voice_sings[3];
static int voice_weeps[3];
static int great_sleeps;
static int great_opens;
static int great_sings;
static int great_breaks;
static int hand_lies;
static int hand_hits;
static int part_halo;

/* ---- Notes: what comes out of the mouths ---- */

#define NOTES 56
#define NOTE_FLIES 1                 /* straight on, and off walls while it can */
#define NOTE_SEEKS 2
#define NOTE_DROPS 3                 /* falls, and does where it lands what its hue does */
#define NOTE_BURNS 4
#define NOTE_SWELLS 5
#define NOTE_HANGS 6                 /* an icicle that has yet to fall */
#define NOTE_CREEPS 7
#define NOTE_AIMS 8                  /* a beam that has yet to come */
#define NOTE_BEAM 9
/* Something that was sung: it is on its way, lies where it fell, or is yet to come. */
struct Note {
  int way;                           /* 0: a free place */
  int hue;
  int x;                             /* 1/256 cells */
  int y;
  int vx;
  int vy;
  int life;
  int age;
  int points;
  int a;                             /* bounces left; which way it creeps; the angle of a beam */
  int b;                             /* a beam's length, cells */
  int number;                        /* of its volley, see foes_sees, */
  int flown;                         /* and the ticks for which it was on its way before it landed */
  int dim;                           /* it has no lamp, see NOTE_LAMPS */
};
static struct Note notes[NOTES];
static int volley_number;

#define CREEP_WAKES 16               /* ticks for which what creeps only swirls where it has landed, */
#define CREEP_TICKS 130              /* and after which it has gone out */
#define COLD_TICKS 100               /* for which an icicle's cold stays in his bones */
static int cold;
#define NOTE_LAMPS 8                 /* notes that have a lamp at the same time: a picture has room for LAMPS (light.h), and the
                                      * eyes, the hands and what he spits himself want some as well */

/* Let a note begin. When all places are taken the oldest one gives way. */
static struct Note* note_add(int way, int hue, int x, int y, int vx, int vy, int life, int points){
  int at = 0;
  int shine = 0;
  for (int i = 0; i < NOTES; i++){
    if (!notes[i].way){
      at = i;
      break;
    }
    if (notes[i].age > notes[at].age) at = i;
  }
  struct Note* n = &notes[at];
  n->way = 0;
  for (int i = 0; i < NOTES; i++) shine += notes[i].way && notes[i].way < NOTE_AIMS && !notes[i].dim;
  n->dim = shine >= NOTE_LAMPS;
  n->way = way;
  n->hue = hue;
  n->x = x;
  n->y = y;
  n->vx = vx;
  n->vy = vy;
  n->life = life;
  n->age = 0;
  n->points = points;
  n->a = 0;
  n->b = 0;
  n->number = volley_number;
  n->flown = 0;
  return n;
}

/* The direction in which Wick is seen from a place. */
static int angle_to_wick(int x, int y){
  return num_angle(num_clamp(wick.x - x, -30000, 30000), num_clamp(wick.y - y, -30000, 30000));
}

/* It goes out in a few sparks. */
static void note_ends(struct Note* n){
  spark_fire(SPARK_SPARK, n->x, n->y, 5, 500, 0, 0, n->hue);
  n->way = 0;
}

/* What falls has met something: now it does what its salt does. */
static void note_lands(struct Note* n){
  if (n->hue == HUE_STRONTIUM){
    n->way = NOTE_BURNS;
    n->life = 190;
    n->points = 7;
    sound_play(SFX_HIT + HUE_STRONTIUM, 120, 220);
  } else if (n->hue == HUE_SODIUM){
    n->way = NOTE_SWELLS;
    n->life = 26;
    sound_play(SFX_WARN, 130, 340);
  } else if (n->hue == HUE_SULPHUR){
    n->way = NOTE_CREEPS;
    n->life = CREEP_TICKS;
    n->a = 1;
    struct Note* other = note_add(NOTE_CREEPS, n->hue, n->x, n->y, 0, 0, CREEP_TICKS, 0);
    other->points = n->points;
    other->a = -1;
    other->number = n->number;
    other->flown = n->age;
    sound_play(SFX_HIT + HUE_SULPHUR, 160, 200);
  } else {
    /* Ice: splinters in both directions. */
    spark_burst(SPARK_SPARK, n->x, n->y, 12, 800, 0, -300, 30, skin_tone[SKIN_ICE], 2);
    sound_play(SFX_ICE, 130, 300 + num_random(60));
    n->way = 0;
  }
  n->vx = 0;
  n->vy = 0;
  n->flown = n->age;
  n->age = 0;
}

/* Back off what it has met. Returns 0 if there is no telling which way that is. */
static int note_bounces(struct Note* n){
  struct Grip g;
  grip_feel(&g, n->x, n->y, 0, 0);
  int into = n->vx * g.nx + n->vy * g.ny >> 8;
  if (g.near >= GRIP_NONE || into >= 0) return 0;
  n->vx -= g.nx * into >> 7;
  n->vy -= g.ny * into >> 7;
  n->x += g.nx * 3;
  n->y += g.ny * 3;
  return 1;
}

/* How far a place is from the line of a beam, 1/256 cells; far if it is behind it or
 * past its end. */
static int off_beam(struct Note* n, int x, int y){
  int dx = num_clamp(x - n->x, -60000, 60000) >> 2;
  int dy = num_clamp(y - n->y, -60000, 60000) >> 2;
  int c = num_cos(n->a);
  int s = num_sin(n->a);
  int along = (dx * c >> 10) + (dy * s >> 10);
  if (along < 0 || along > n->b << 8) return 1 << 20;
  return num_abs((dy * c >> 10) - (dx * s >> 10));
}

#define BEAM_LOCKS 24                /* ticks after which it does not follow him any more */
#define BEAM_COMES 44

/* One tick of a note: it moves as its hue does, does what its salt does where it meets
 * stone, and hurts Wick where it meets him. Whoever answers with a nova puts it out. */
static void tick_note(struct Note* n){
  n->age++;
  if (--n->life <= 0){
    n->way = 0;
    return;
  }
  if (n->way < NOTE_AIMS && foes_answered(n->x, n->y)){
    note_ends(n);
    return;
  }
  if (n->way == NOTE_AIMS){
    if (n->age < BEAM_LOCKS) n->a = angle_to_wick(n->x, n->y);
    if (n->age % 4 == 0 || n->age == BEAM_COMES){
      int far = grip_ray(n->x + (num_cos(n->a) >> 1), n->y + (num_sin(n->a) >> 1), num_cos(n->a) >> 4, num_sin(n->a) >> 4, 320);
      n->b = far < 0 ? 320 : (far >> 8) + 8;
    }
    if (n->age < BEAM_COMES) return;
    n->way = NOTE_BEAM;
    n->life = 14;
    int x = n->x + (num_cos(n->a) * (n->b << 4) >> 8);
    int y = n->y + (num_sin(n->a) * (n->b << 4) >> 8);
    if (off_beam(n, wick.x, wick.y) < 1500 && flame_hurt(n->points, n->x, n->y)) foes_wound(n->x, n->y, n->hue);
    spark_fire(SPARK_SPARK, x, y, 16, 1000, 0, -200, n->hue);
    scene_edit(EDIT_BLAST, x >> 8, y >> 8, 5, 60, n->hue);
    game_shake(900);
    sound_play(SFX_SPIT + HUE_MAGNESIUM, 256, 180);
    return;
  }
  if (n->way == NOTE_BEAM) return;
  if (n->way == NOTE_HANGS){
    if (n->life > 1) return;
    n->way = NOTE_DROPS;
    n->life = 200;
    n->vy = 120;
    sound_play(SFX_ICE, 90, 420);
    return;
  }
  int r = 560;
  if (n->way == NOTE_BURNS){
    r = 1300;
    if (n->age % 6 == 0) spark_fire(SPARK_EMBER, n->x + num_spread(1300), n->y, 1, 150, 0, -160, n->hue);
  } else if (n->way == NOTE_SWELLS){
    if (n->life == 1){
      foes_ring(n->x, n->y - 300, 3, 58, 700, n->hue, 13, 0);
      spark_fire(SPARK_SPARK, n->x, n->y, 26, 1300, 0, -200, n->hue);
      game_shake(1000);
      sound_play(SFX_BLAST_SMALL, 200, 330);
    }
    return;
  } else if (n->way == NOTE_CREEPS){
    struct Grip g;
    if (n->hue == HUE_SULPHUR && n->age < CREEP_WAKES){
      int a = n->age * 90 + (n->a > 0 ? 0 : TURN / 2);
      spark_add(SPARK_GLINT, n->x + (num_cos(a) * n->age >> 5), n->y - 500 + (num_sin(a) * n->age >> 6), 0, -30, 12, fire_tone(n->hue, 6), 1 + SPARK_ADD);
      return;
    }
    for (int i = 0; i < 2; i++){
      grip_feel(&g, n->x, n->y, 0, 0);
      if (g.near >= GRIP_NONE){
        n->y += 500;
        break;
      }
      n->x += (-g.ny * n->a * 230 >> 8) + (g.nx * num_clamp(700 - g.near, -300, 300) >> 9);
      n->y += (g.nx * n->a * 230 >> 8) + (g.ny * num_clamp(700 - g.near, -300, 300) >> 9);
    }
    if (n->age % 3 == 0) spark_fire(SPARK_EMBER, n->x, n->y, 1, 160, 0, -120, n->hue);
  } else {
    if (n->way == NOTE_SEEKS){
      int v = num_length(n->vx, n->vy);
      int a = num_angle(n->vx, n->vy);
      a += num_clamp(num_turn(a, angle_to_wick(n->x, n->y)), -9, 9);
      n->vx = num_cos(a) * v >> 12;
      n->vy = num_sin(a) * v >> 12;
    }
    if (n->way == NOTE_DROPS) n->vy = num_min(n->vy + 30, 1200);
    int steps = (num_max(num_abs(n->vx), num_abs(n->vy)) >> 9) + 1;
    for (int i = 0; i < steps; i++){
      n->x += n->vx / steps;
      n->y += n->vy / steps;
      if (!grip_firm(n->x, n->y)) continue;
      n->x -= n->vx / steps;
      n->y -= n->vy / steps;
      if (n->way == NOTE_DROPS) note_lands(n);
      else if (n->a > 0 && note_bounces(n)){
        n->a--;
        sound_play(SFX_CHOIR, 60, foes_note(n->hue) * 2);
        spark_fire(SPARK_SPARK, n->x, n->y, 4, 500, 0, 0, n->hue);
      } else note_ends(n);
      return;
    }
  }
  /* Potassium's can be led into a wall; the others go through him only once. */
  if (beast_strike(n->x, n->y, r, n->points)){
    foes_wound(n->x, n->y, n->hue);
    if (n->hue == HUE_CRYOLITE) cold = COLD_TICKS;
    if (n->way != NOTE_BURNS) note_ends(n);
  }
}

#define RIM 330                      /* 1/256 cells: how wide the dark around it is */
#define GROUND_LAMP 40               /* cells of burning ground that have one lamp together, for a picture has not many */
static int ground_lit;               /* a bit for each such part that has its lamp in this picture */
/* A beam as beads of light, an icicle, a low fire, or a bead with a crown of points. */
static void draw_note(struct Note* n){
  int x = n->x;
  int y = n->y;
  if (!game_near(x, y, n->way >= NOTE_AIMS ? 400 : 20)) return;
  if (n->way >= NOTE_AIMS){
    int c = num_cos(n->a);
    int s = num_sin(n->a);
    int on = n->way == NOTE_BEAM;
    int step = on ? 2 : n->age < BEAM_LOCKS ? 9 : 5;
    for (int k = 4 + (on ? 0 : n->age % step); k < n->b; k += step){
      int px = x + (c * k >> 4);
      int py = y + (s * k >> 4);
      if (!game_near(px, py, 0)) continue;
      scene_speck(px, py, on ? (n->life > 5 ? 3 : 2) + SPARK_ADD : 257, fire_tone(n->hue, on ? num_min(n->life, 7) : 2 + (n->age >> 3)));
    }
    if (on) for (int k = 0; k <= n->b; k += 40) fire_lamp(x + (c * k >> 4), y + (s * k >> 4), 12, n->hue, n->life * 90);
    return;
  }
  int turn = n->age * 23;
  skin_open();
  /* A dark rim around all that hurts: some of it flies in front of a pale face, and some lies on bright ground. */
  if (n->way == NOTE_HANGS || (n->way == NOTE_DROPS && n->hue == HUE_CRYOLITE)){
    int grown = n->way == NOTE_HANGS ? num_min(256, n->age * 12) : 256;
    skin_layer = 0;
    skin_limb(x, y - 1400 * grown / 256, 500 * grown / 256 + RIM, x, y + 1700 * grown / 256, 90 + RIM, SKIN_FIRE(n->hue, 0));
    skin_layer = 1;
    skin_limb(x, y - 1300 * grown / 256, 500 * grown / 256, x, y + 1500 * grown / 256, 90, SKIN_ICE);
    skin_layer = 2;
    skin_limb(x - 150, y - 1100 * grown / 256, 200, x - 60, y + 900 * grown / 256, 60, SKIN_WHITE);
  } else if (n->way == NOTE_BURNS){
    int low = num_min(n->life * 6, 256);
    for (int k = 0; k < 7; k++){
      int i = k - 3;
      int up = (700 - num_abs(i) * 130 + (num_sin(turn * 2 + k * 300) >> 4)) * low >> 8;
      skin_layer = 0;
      skin_limb(x + i * 420, y + 300, (330 * low >> 8) + RIM, x + i * 460, y - up - 200, 80 + RIM, SKIN_FIRE(n->hue, 0));
      skin_layer = 1;
      skin_limb(x + i * 420, y + 300, 330 * low >> 8, x + i * 460, y - up, 80, SKIN_FIRE(n->hue, 5 - num_abs(i) / 2));
    }
  } else {
    /* A bead with a crown of points that turns. */
    int big = n->way == NOTE_SWELLS ? 700 + n->age * 34 + (n->age & 2) * 90 : 720;
    skin_layer = 0;
    skin_ball(x, y, big + RIM, SKIN_FIRE(n->hue, 0));
    skin_ball(x - n->vx * 2, y - n->vy * 2, big * 2 / 3 + RIM, SKIN_FIRE(n->hue, 0));
    skin_layer = 1;
    skin_ball(x, y, big, SKIN_FIRE(n->hue, 4));
    skin_ball(x - n->vx * 2, y - n->vy * 2, big * 2 / 3, SKIN_FIRE(n->hue, 3));
    skin_ball(x - n->vx * 4, y - n->vy * 4, big / 3, SKIN_FIRE(n->hue, 2));
    for (int k = 0; k < 4; k++) skin_limb(x, y, big / 3, x + (num_cos(turn + k * 256) * big >> 11), y + (num_sin(turn + k * 256) * big >> 11), 60, SKIN_FIRE(n->hue, 6));
    skin_layer = 2;
    skin_ball(x, y, big / 2, SKIN_FIRE(n->hue, 7));
  }
  skin_close(0);
  if (n->way == NOTE_BURNS){
    int part = (x >> 8) / GROUND_LAMP & 31;
    if (!(ground_lit >> part & 1)) fire_lamp(x, y - 600, 19, n->hue, 800);
    ground_lit |= 1 << part;
  } else if (n->way != NOTE_HANGS && !n->dim) fire_lamp(x, y, 9, n->hue, 620);
}

/* ---- Blows that tell ---- */

#define HEARD 8                      /* ticks from one that is heard to the next */
#define TREMBLES 5                   /* from this much flash on whoever has been hit is not steady */
static int heard;

/* Somebody has been hurt, and everybody shall see it: porcelain splinters, and light of
 * the hue that did it leaps from the wound. */
static void tell(int x, int y, int hue, int points){
  int n = num_clamp(points / 3, 3, 12);
  if (points <= 2) return;
  spark_burst(SPARK_FLAKE, x, y, n, 640, 0, -80, 44, skin_tone[SKIN_WHITE], n > 5 ? 2 : 1);
  spark_fire(SPARK_GLINT, x, y, n, 900, 0, -60, hue);
  if (heard) return;
  heard = HEARD;
  sound_play(SFX_GLASS, 120, 380 + num_random(90));
}

/* What light of a hue adds to the tones of whoever it goes through, for skin_tint. */
static unsigned shine_through(int hue, int strong){
  return TONE(fire_part(hue, 0) * strong >> 8, fire_part(hue, 1) * strong >> 8, fire_part(hue, 2) * strong >> 8) << 2;
}

/* How far it is off its place while it trembles, 1/256 cells. */
static int trembles(int flash){ return flash < TREMBLES ? 0 : flash & 2 ? 300 : -300; }

/* ---- One voice ---- */

#define VOICE_NONE 0
#define VOICE_WAITS 1
#define VOICE_BREATHES 2
#define VOICE_SINGS 3
#define VOICE_ENDS 4                 /* its song is over: the head sinks */
#define VOICE_FALLS 5                /* it has been silenced */
/* One of the seven, or the novice. */
struct Voice {
  int state;
  int timer;
  int hue;
  int cast;                          /* which of the three looks */
  int x;                             /* its neck, 1/256 cells */
  int y;
  int gx;                            /* where it wants to be */
  int gy;
  int out_x;                         /* and how far from there it comes while it sings, to be reached by its own fire */
  int out_y;
  int life;
  int most;
  int flash;                         /* 0..15, after a blow */
  int rest;                          /* ticks until it can give back again */
  int light;                         /* 0..256: how much of it is to be seen in the dark; it stays 0 until
                                      * somebody lets it begin */
  int strong;                        /* how it sings: 1 alone, 2 with another, 3 as the last; 0 while they come
                                      * together or all of them sing: then it can neither be hurt nor hurts him itself */
  int breath;                        /* ticks from the first light to its first note */
  int long_;                         /* ticks of its song */
  int spits;                         /* ticks until something flies out of its mouth, 0 if nothing is about to */
  int still;                         /* while it is silent it is a statue in the wall (stratum6_still.c) */
  int turned;                        /* it looks to the left; the novice looks at Wick */
  int refuses;                       /* ticks for which the salt above it shakes: it has been hit with another */
};
#define VOICES 8
#define NOVICE 7                     /* its place among them */
static struct Voice voices[VOICES];
static int fallen;                   /* the one that was silenced last */

/* Ticks of the painted song: the head goes up; then it can go round, as long as the
 * note is held; then it sinks. */
#define LIFTS(cast) (29 + 7 - (cast) * 3)
#define HOLDS 32
#define BREATH 50                    /* ticks from the first light to the first note */
#define MOUTH_UP 3000                /* 1/256 cells above its neck */

/* It begins to do something else. */
static void voice_go(struct Voice* v, int state){
  v->state = state;
  v->timer = 0;
}

/* A voice begins anew at its place, with its hue, its look and so much life. It is not to
 * be seen until somebody gives it light. */
static void voice_place(struct Voice* v, int hue, int cast, int x, int y, int life){
  v->hue = hue;
  v->cast = cast;
  v->x = x;
  v->y = y;
  v->gx = x;
  v->gy = y;
  v->out_x = 0;
  v->out_y = 0;
  v->life = life;
  v->most = life;
  v->flash = 0;
  v->rest = 0;
  v->light = 0;
  v->strong = 1;
  v->breath = BREATH;
  v->long_ = 230;
  v->spits = 0;
  v->still = 0;
  v->turned = 0;
  v->refuses = 0;
  voice_go(v, VOICE_WAITS);
}

/* It becomes stone again, where it belongs. */
static void voice_stands(struct Voice* v){
  int i = 0;
  while (&voices[i] != v) i++;
  if (i == NOVICE) return;
  v->x = v->gx;
  v->y = v->gy;
  v->still = 1;
  still_put(i, v->cast, v->x, v->y, v->turned);
}

/* The painted move and its time that belong to what it does. */
static int voice_move(struct Voice* v, int* time){
  int lifts = LIFTS(v->cast);
  *time = v->timer;
  if (v->state == VOICE_WAITS){
    *time = v->still ? 0 : play.time + v->hue * 37;
    return voice_waits[v->cast];
  }
  if (v->state == VOICE_FALLS) return voice_weeps[v->cast];
  if (v->state == VOICE_BREATHES) *time = v->timer * lifts / v->breath;
  else if (v->state == VOICE_SINGS) *time = lifts + v->timer % HOLDS;
  else *time = lifts + 59 + v->timer;
  return voice_sings[v->cast];
}

#define LEADS 40                     /* ticks that a volley is on its way, or so */
/* One volley from a mouth, in the way of the hue: to where Wick is, or with `leads` to where he will be if he goes on as he
 * does. Nothing comes out of a mouth that is not in the picture. */
static void volley(int hue, int x, int y, int strong, int leads){
  int to = wick.x;
  if (!game_near(x, y, 0)) return;
  if (leads) to = num_clamp(to + wick.vx * LEADS, play.arena[0] + 8 << 8, play.arena[2] - 8 << 8);
  int a = num_angle(num_clamp(to - x, -30000, 30000), num_clamp(wick.y - y, -30000, 30000));
  int side = to < x ? -1 : 1;
  volley_number = foes_number();
  if (hue == HUE_COPPER){
    for (int i = -1; i <= 1; i++){
      int v = 610 + strong * 40;
      struct Note* n = note_add(NOTE_FLIES, hue, x, y, num_cos(a + i * 95) * v >> 12, num_sin(a + i * 95) * v >> 12, 300, 9);
      n->a = 3;
    }
  } else if (hue == HUE_STRONTIUM){
    for (int i = 0; i < 3 + strong; i++) note_add(NOTE_DROPS, hue, x, y, (to - x) / 46 + (i - 1) * 150 + num_spread(60), -300 - i * 60, 300, 9);
  } else if (hue == HUE_SODIUM){
    for (int i = 0; i < 1 + strong / 2; i++) note_add(NOTE_DROPS, hue, x, y, num_clamp((to - x) / 40 + i * side * 260, -1100, 1100), -420, 300, 9);
  } else if (hue == HUE_POTASSIUM){
    for (int i = -1; i <= 1; i += 2){
      int v = 380 + strong * 20;
      note_add(NOTE_SEEKS, hue, x, y, num_cos(a + i * 200) * v >> 12, num_sin(a + i * 200) * v >> 12, 250, 9);
    }
  } else if (hue == HUE_MAGNESIUM){
    note_add(NOTE_AIMS, hue, x, y, 0, 0, 90, 12);
    sound_play(SFX_WARN, 150, 420);
  } else if (hue == HUE_CRYOLITE){
    /* A row of them over his head, from one side to the other. */
    for (int i = 0; i < 6; i++){
      int px = to + side * (i - 3) * (22 << 8);
      int up = grip_ray(px, wick.y - 2000, 0, -256, 230);
      if (up < 0) up = 200 << 8;
      note_add(NOTE_HANGS, hue, px, wick.y - 2000 - num_max(up - 1500, 0), 0, 0, 32 + i * 7, 10);
    }
    sound_play(SFX_FREEZE, 140, 420);
  } else if (hue == HUE_SULPHUR){
    for (int i = 0; i < 1 + strong / 2; i++) note_add(NOTE_DROPS, hue, x, y, (to - x) / 60 + i * side * 500, -200, 300, 10);
  } else {
    /* Plain fire: nothing but a fan of beads. */
    for (int i = 0; i < 3 + strong; i++){
      int v = 520 + strong * 40;
      int to = a + (i * 2 - 2 - strong) * 48;
      note_add(NOTE_FLIES, hue, x, y, num_cos(to) * v >> 12, num_sin(to) * v >> 12, 260, 9);
    }
  }
  if (hue != HUE_MAGNESIUM && hue != HUE_CRYOLITE) sound_play(SFX_SPIT + hue, 190, 200);
}

void choir_spits(int hue, int x, int y){ volley(hue, x, y, 1, 0); }

#define DRIP 8                       /* points */
void choir_drips(int hue, int x, int y){
  volley_number = foes_number();
  note_add(NOTE_DROPS, hue, x, y, 0, 0, 300, DRIP);
}

#define COMES_DOWN 92                /* cells above the ground to which a neck comes whose own fire is short or falls */
#define COMES_NEAR (44 << 8)         /* and so far at most does it come towards him, 1/256 cells */
/* A voice asks for its own salt, and shall be where that reaches it: sodium's blast is over after ninety cells, and what
 * sulphur throws falls down again. Who sings one of those leaves its place and comes down, a quarter of the way to Wick. */
static void voice_comes(struct Voice* v){
  int high = land_floor(v->gx >> 8, v->gy >> 8) - (v->gy >> 8);
  v->out_x = 0;
  v->out_y = 0;
  if (v->hue != HUE_SODIUM && v->hue != HUE_SULPHUR) return;
  v->out_x = num_clamp((wick.x - v->gx) / 4, -COMES_NEAR, COMES_NEAR);
  v->out_y = num_max(high - COMES_DOWN, 0) << 8;
}

/* It comes out of the wall and breathes in for so many ticks; then it sings for long_. */
static void voice_sing(struct Voice* v, int strong, int breath, int long_){
  if (v->still) for (int i = 0; i < NOVICE; i++) if (&voices[i] == v) still_take(i);
  if (strong) voice_comes(v);
  v->still = 0;
  v->strong = strong;
  v->breath = breath;
  v->long_ = long_;
  v->spits = 0;
  voice_go(v, VOICE_BREATHES);
  sound_play(SFX_CHOIR, 130, foes_note(v->hue) / 2);
}

/* Only then can it be hurt. */
static int is_singing(struct Voice* v){ return v->state == VOICE_SINGS; }

/* Down it goes, and what it was stays behind as salt. */
static void voice_falls(struct Voice* v){
  if (v->timer == 1){
    sound_play(SFX_CHOIR, 256, foes_note(v->hue) / 2);
    sound_play(SFX_GLASS, 160, 200);
    spark_fire(SPARK_GLINT, v->x, v->y - 5000, 30, 1200, 0, 0, v->hue);
    /* What it has sung goes with it. */
    for (int n = 0; n < NOTES; n++) if (notes[n].way && notes[n].hue == v->hue) note_ends(&notes[n]);
    while (&voices[fallen] != v) fallen = (fallen + 1) % VOICES;
  }
  if (v->timer % 4 == 0) spark_carry(v->x + num_spread(2600), v->y - 1500, num_spread(60), 60, CELL(SALT, COL_SALT + (v->timer >> 2 & 3)));
  if (v->timer < 84) return;
  foes_shatter(v->x, v->y + 2000, 36, 900, 0);
  scene_edit(EDIT_POUR, v->x >> 8, (v->y >> 8) + 20, 13, SALT, 150);
  scene_edit(EDIT_POUR, v->x >> 8, (v->y >> 8) + 44, 11, SALT, 150);
  sound_play(SFX_CRUMBLE, 160, 300);
  mote_add(MOTE_FLAME, v->x, v->y, game_bites() ? 4 : 5);
  v->state = VOICE_NONE;
}

/* One tick of a voice: it hovers, breathes in, sings, lets its head sink, or falls. The
 * ring of its first note comes from here, what else flies out of its mouth from whoever
 * lets it sing. */
static void tick_voice(struct Voice* v){
  if (v->state == VOICE_NONE) return;
  v->timer++;
  if (v->flash) v->flash--;
  if (v->rest) v->rest--;
  if (v->refuses) v->refuses--;
  if (v->spits) v->spits--;
  int bright = v->state == VOICE_BREATHES || v->state == VOICE_SINGS ? 256 : 110;
  if (v->light) v->light = num_toward(v->light, bright, 8);
  if (!v->still){
    /* What lives is never quite still, and what goes back into the wall has to be in
     * its place in time. */
    int back = v->state == VOICE_ENDS && v != &voices[NOVICE];
    int out = v->state == VOICE_BREATHES || v->state == VOICE_SINGS;
    int sways = back ? 0 : num_sin(play.time * 5 + v->hue * 120) >> 2;
    int slow = back ? 6 : v->out_y && out ? 12 : 24;
    int fast = back ? 1600 : v->out_y && out ? 700 : 300;
    v->x += num_clamp((v->gx + (out ? v->out_x : 0) - v->x) / slow, -fast, fast);
    v->y += num_clamp((v->gy + (out ? v->out_y : 0) + sways - v->y) / slow, -fast, fast);
  }
  /* The wounded weep salt. */
  if (v->life * 2 < v->most && v->state < VOICE_FALLS && v->timer % 14 == 0) spark_carry(v->x + (v->timer & 1 ? 900 : -900), v->y - 3600, num_spread(40), 0, CELL(SALT, COL_SALT + (v->timer & 3)));
  if (v->state == VOICE_BREATHES){
    int a = num_random(TURN);
    int x = v->x + (num_cos(a) * 34 >> 4);
    int y = v->y - MOUTH_UP + (num_sin(a) * 34 >> 4);
    spark_add(SPARK_GLINT, x, y, (v->x - x) / 18, (v->y - MOUTH_UP - y) / 18, 18, fire_tone(v->hue, 5), 1 + SPARK_ADD);
    if (v->timer >= v->breath) voice_go(v, VOICE_SINGS);
  } else if (v->state == VOICE_SINGS){
    if (v->timer % 62 == 1) sound_play(SFX_CHOIR, v->strong ? 230 : 160, foes_note(v->hue));
    if (v->timer == 3 && v->strong) foes_ring(v->x, v->y - MOUTH_UP, 20, v->strong > 1 ? 250 : 210, 390, v->hue, 10, v->strong > 1 ? 112 : 0);
    if (v->timer >= v->long_){
      voice_go(v, VOICE_ENDS);
      sound_play(SFX_CHOIR, 90, foes_note(v->hue) * 3 / 4);
    }
  } else if (v->state == VOICE_ENDS){
    if (v->timer > 24){
      voice_go(v, VOICE_WAITS);
      voice_stands(v);
    }
  } else if (v->state == VOICE_FALLS) voice_falls(v);
}

#define SIGN_ABOVE 50                /* cells from a neck to the salt above the wheel */
int choir_shakes(int ticks){ return ticks ? ticks & 4 ? 700 : -700 : 0; }

#define NEEDLES 9
#define NEEDLE_LONG 1900             /* 1/256 cells */
/* Something is about to fly out of a mouth or an eye in so many ticks: needles of light close on it from all sides, until
 * they meet there. They are dark around and white within, for the robe or the face behind them may be as bright as they. */
void choir_needles(int x, int y, int ticks, int hue){
  int in = 1000 + ticks * 300 >> 4;
  int out = in + (NEEDLE_LONG >> 4);
  if (!ticks) return;
  skin_open();
  for (int i = 0; i < NEEDLES; i++){
    int a = i * TURN / NEEDLES + ticks * 5;
    int c = num_cos(a);
    int s = num_sin(a);
    skin_layer = 0;
    skin_limb(x + (c * in >> 8), y + (s * in >> 8), 120 + RIM, x + (c * out >> 8), y + (s * out >> 8), 220 + RIM, SKIN_FIRE(hue, 0));
    skin_layer = 1;
    skin_limb(x + (c * in >> 8), y + (s * in >> 8), 120, x + (c * out >> 8), y + (s * out >> 8), 260, SKIN_FIRE(hue, ticks < 12 ? 7 : 5));
  }
  skin_close(0);
  fire_lamp(x, y, 22, hue, (CHOIR_GATHERS - ticks) * 40);
}

/* That begins, and can be heard. */
int choir_gathers(int hue){
  sound_play(SFX_CHOIR, 70, foes_note(hue) * 3 / 2);
  return CHOIR_GATHERS;
}

/* The wheel behind its head, which burns while it sings, the painted figure in front of it, and above both the salt that
 * it sings. While it is silent there is not much light on it. */
static void draw_voice(struct Voice* v){
  int time;
  int px;
  int py;
  int turned;
  if (v->state == VOICE_NONE || v->light < 8 || !game_near(v->x, v->y, 90)) return;
  int move = voice_move(v, &time);
  int mirror = v == &voices[NOVICE] ? v->x > wick.x : v->turned;
  int loud = v->state == VOICE_SINGS ? 256 + v->flash * 12 : v->state == VOICE_BREATHES ? v->timer * 256 / v->breath : v->state == VOICE_ENDS ? 256 - v->timer * 10 : 0;
  int at = v->x + trembles(v->flash);
  if (act_where(move, time, at, v->y, 0, mirror, 256, part_halo, &px, &py, &turned)){
    /* Behind its head: a wheel of light in the hue it sings, stone while it is
     * silent. */
    int n = 16;
    skin_open();
    if (loud < 40) skin_most = 40 + v->light / 5;
    for (int i = 0; i < n; i++){
      int a = i * TURN / n + turned + (loud ? play.time * 3 : play.time);
      int c = num_cos(a);
      int s = num_sin(a);
      int out = 24 + (i & 1) * 5 + (loud * (4 + (num_sin(play.time * 40 + i * 300) >> 10)) >> 8);
      int colour = loud < 40 ? (i & 1 ? SKIN_STONE : SKIN_SPORE) : SKIN_FIRE(v->hue, num_clamp(1 + (loud >> 6) + (i & 1), 0, 7));
      skin_limb(px + (c * 21 >> 4), py + (s * 21 >> 4), 420, px + (c * out >> 4), py + (s * out >> 4), 160, colour);
    }
    skin_close(0);
    if (loud > 20) fire_lamp(px, py, 34, v->hue, loud * 5);
  }
  skin_open();
  if (loud < 128) skin_most = 34 + (v->light >> 2) + (loud >> 1);
  act_swap(part_halo, -1);
  act_draw(move, time, at, v->y, 0, mirror, 256);
  if (v->state == VOICE_SINGS){
    skin_layer = 9;
    /* What is about to fly out of its mouth grows in it. */
    int grows = v->spits ? (CHOIR_GATHERS - v->spits) * 26 : 0;
    skin_ball(at, v->y - MOUTH_UP - 300, 420 + grows + (num_sin(play.time * 50) >> 5), SKIN_FIRE(v->hue, grows ? 5 : 7));
    skin_layer = 10;
    if (grows) skin_ball(at, v->y - MOUTH_UP - 300, 300 + grows / 2, SKIN_FIRE(v->hue, 7));
  }
  skin_tint = shine_through(v->hue, v->flash * 3);
  skin_close(v->flash * 3 / 4);
  choir_needles(at, v->y - MOUTH_UP - 300, v->spits, v->hue);
  if (v->strong && (v->state == VOICE_BREATHES || v->state == VOICE_SINGS)) sign_show(v->x + choir_shakes(v->refuses), v->y - (SIGN_ABOVE << 8), v->hue);
}

/* Which voice of from..to is at a place, or -1. */
static int voice_at(int from, int to, int x, int y, int r){
  for (int i = from; i < to; i++){
    struct Voice* v = &voices[i];
    if (v->state == VOICE_NONE || v->state == VOICE_FALLS) continue;
    int dy = y - v->y;
    if (num_abs(x - v->x) < r + 4600 && dy > -9000 - r && dy < 15000 + r) return i;
  }
  return -1;
}

#define REFUSES 24                   /* ticks for which its salt shakes after a hit with another */
void choir_returns(int hue, int x, int y){
  int a = angle_to_wick(x, y);
  volley_number = foes_number();
  note_add(NOTE_FLIES, hue, x + (num_cos(a) >> 1), y + (num_sin(a) >> 1), num_cos(a) * 9 >> 6, num_sin(a) * 9 >> 6, 200, 6);
}

/* Fire meets a voice, which may be one of a Choir (else NULL). Returns what it takes from it. */
static int voice_struck(struct Voice* v, struct Beast* all, int points, int hue, int x, int y){
  if (hue >= HUES || v->state == VOICE_FALLS) return 0;
  if (is_singing(v) && hue == v->hue){
    if (all) points = beast_bears(all, points);
    points = num_min(points, v->life);
    v->life -= points;
    if (points > 2) v->flash = 12;
    tell(x, y, hue, points);
    if (v->life <= 0){
      v->spits = 0;
      voice_go(v, VOICE_FALLS);
    }
    return points;
  }
  if (points < 4) return 0;
  if (v->rest) return 0;
  v->rest = is_singing(v) ? 14 : 6;
  spark_fire(SPARK_SPARK, x, y, 4, 600, 0, 0, hue);
  sound_play(SFX_GLASS, 70, 480);
  if (!is_singing(v)) return 0;
  /* It is given back. */
  v->refuses = REFUSES;
  choir_returns(hue, x, y);
  sound_play(SFX_CHOIR, 120, foes_note(v->hue) * 15 / 16);
  return 0;
}

/* The light of the whole nave goes with whoever sings. */
static void light_of(struct Voice* v, int dim){
  if (v->state == VOICE_BREATHES) sky_want(v->hue, v->timer * 256 / v->breath, dim);
  else if (v->state == VOICE_SINGS) sky_want(v->hue, 256, dim);
}

/* ---- The novice: sings alone in the last hall, a note at a time ---- */

#define NOVICE_WAITS 0
#define NOVICE_SINGS 1
#define NOVICE_ENDS 2
#define NOVICE_LIFE 480
#define NOVICE_ROOM (150 << 8)       /* to either side of its place, 1/256 cells */
#define NOVICE_VAIN 5                /* so many songs in a row has he answered with nothing that helps: now he is told what does */
static int novice_thing;             /* number in the map, -1 for none */
static int novice_id;                /* the signal that it is silent */

/* Whether it has been silenced for good. */
static int novice_is_done(struct Beast* b){ return b->thing >= 0 && game_done(b->thing); }

/* It takes the last place among the voices. */
static void novice_begin(struct Beast* b){
  voice_place(&voices[NOVICE], HUE_CRYOLITE, 2, b->x, b->y, b->life);
  voices[NOVICE].light = 100;
}

/* A song is over, and with it the silence before it. b: so many in a row has he answered in vain; c: his fire has met it
 * since the last one, 1 without doing anything to it, 2 so that it felt it. */
static void novice_judges(struct Beast* b){
  if (b->c) b->b = b->c == 1 ? b->b + 1 : 0;
  b->c = 0;
  if (b->b < NOVICE_VAIN || !nave_may_say()) return;
  b->b = 0;
  game_teach("A voice yields only to the salt that hangs above it, and only while it sings.");
}

/* It sings for whoever is in its hall, every song in another hue, and after each it goes
 * to another place under the vault. */
static void novice_think(struct Beast* b){
  static int score[6] = {HUE_CRYOLITE, HUE_STRONTIUM, HUE_POTASSIUM, HUE_COPPER, HUE_SODIUM, HUE_SULPHUR};
  struct Voice* v = &voices[NOVICE];
  if (novice_is_done(b)){
    v->state = VOICE_NONE;
    b->kind = NULL;
    return;
  }
  b->x = v->x;
  b->y = v->y - 1200;
  if (v->most != b->most){
    /* It was made stronger after it had begun (deep.c). */
    v->life = b->life;
    v->most = b->most;
  }
  if (!game_near(v->x, v->y, 60) || play.died) return;
  /* It does not sing for whoever is still behind the wall of its hall. */
  if (b->state == NOVICE_WAITS && num_abs(wick.x - b->home_x) > NOVICE_ROOM) return;
  if (b->state == NOVICE_WAITS){
    /* a: how many songs it has sung. */
    if (b->timer < 90 || v->state != VOICE_WAITS) return;
    v->hue = score[b->a % 6];
    voice_sing(v, 1, BREATH, 250);
    b->a++;
    beast_go(b, NOVICE_SINGS);
  } else if (b->state == NOVICE_SINGS){
    int often = v->life * 2 < v->most ? 56 : 76;
    light_of(v, 6);
    int left = (30 - v->timer % often + often) % often;
    if (v->state == VOICE_SINGS && v->timer + left < v->long_ - 20){
      if (left == CHOIR_GATHERS) v->spits = choir_gathers(v->hue);
      if (left == 0) volley(v->hue, v->x, v->y - MOUTH_UP, 1, 0);
    }
    if (v->state != VOICE_WAITS) return;
    /* On to another place under the vault. */
    v->gx = b->home_x + (b->a % 3 - 1) * (62 << 8);
    v->gy = b->home_y + (b->a % 2) * (18 << 8);
    novice_judges(b);
    beast_go(b, NOVICE_WAITS);
  }
}

/* It takes nothing but the hue it sings, as those of the Choir do. */
static int novice_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points >= 1000) return points;                       /* whatever gives that much means its end */
  int took = voice_struck(&voices[NOVICE], NULL, points, hue, x, y);
  if (points >= 4) b->c = num_max(b->c, took ? 2 : 1);
  return took;
}

/* It can be hit wherever its robe is. */
static int novice_touches(struct Beast* b, int x, int y, int r){ return voice_at(NOVICE, NOVICE + 1, x, y, r) + 1 > 0; }

/* It is silent for good, and what it has sung goes out with it. */
static void novice_dies(struct Beast* b){
  if (b->thing >= 0) game_do(b->thing);
  voice_go(&voices[NOVICE], VOICE_FALLS);
  for (int i = 0; i < NOTES; i++) if (notes[i].way) note_ends(&notes[i]);
  mote_embers(b->x, b->y, 40);
  mote_add(MOTE_FLAME, b->x, b->y, 8);
  game_stop(6);
}

/* Nothing: choir_draw shows it, also while it falls. */
static void novice_draw(struct Beast* b){ }

/* ---- The Choir ---- */

#define CHOIR_ENTERS 0
#define CHOIR_SINGS 1                /* one alone, later two at a time */
#define CHOIR_RESTS 2
#define CHOIR_JOINS 3
#define FACE_RESTS 4
#define FACE_LOOKS 5                 /* its eyes sing */
#define FACE_STRIKES 6
#define FACE_BREATHES 7
#define FACE_SINGS 8
#define FACE_HOLDS 9                 /* its last note, which it does not mean to end */
#define FACE_CALLS 10                /* it calls the seven back, */
#define FACE_CHORDS 11               /* and they sing together, once; */
#define FACE_SPENT 12                /* after that it hangs there with nothing left to sing with */
#define CHOIR_ENDS 13

#define VOICE_LIFE 88                /* of the whole Choir's 1480 */
#define CHOIR_LIFE 1480
#define LAST_VOICES 2
#define FACE_SIZE 218                /* of 256: it has to leave room for Wick */
#define FACE_HIGH 100                /* cells from the floor to its middle */

static int hall_x;                   /* middle of the hall and its floor, 1/256 cells */
static int hall_y;
static int silent;                   /* so many voices are */
static int singer_a;                 /* those whose turn it is, or -1 */
static int singer_b;
static int last_singer;
static int face_x;
static int face_y;
static int face_light;               /* 0 it is not there .. 256 */
static int face_flash;
static int face_by;                  /* the hue of the last blow against it or its hands */
static int face_white;               /* 0..60: how far it has turned into light and snow */
static int eye_hue[2];
static int eye_rest;
static int eye_left[2];              /* flash of each */
static int face_refuses;             /* ticks for which the salts above them shake: it has been hit with another */
static int face_vain;                /* so often that has been in this fight */
/* This and all else that is said about the Choir the core writes only for whoever has lost to it twice (game_teach). */
static char* face_line = "The face yields only to the salts above its eyes. When a palm or its mouth is open, that can be hurt too.";
static int act;                      /* which of its deeds comes next */
static int face_most;                /* its life when it woke */
static int lids;                     /* 0: its eyes are shut .. LIDS_UP */
static int sunk;                     /* 1/256 cells by which it hangs lower than it does by itself */
static int eye_spits[2];             /* ticks until something flies out of each, 0 if nothing is about to */
static int eye_had[2];               /* what the fire of each has taken from it since its crystal has been whole, */
static int eye_burst;                /* and the eye whose crystal has burst, or -1 */
#define SHARES 8                     /* an eighth of face_most, and it bursts */
#define CRYSTAL_GIVES 1              /* pieces of flame that fall out of it */
static int called;                   /* it has called the seven back in this fight, */
static int songs;                    /* and so many of them have joined in */
#define EYE_SIGN 24                  /* cells from an eye to the salt above it */
#define LIDS_UP 76                   /* ticks of the painted move in which its eyes open, */
#define LIDS_SEE 44                  /* from here on one looks into them, and can hurt them, */
#define LIDS_FAST 4                  /* and so many of these go by in a tick */
#define CALLS_AT 4                   /* with less than a quarter of face_most it calls them */
#define LAST_PART 6                  /* with less than a sixth of that it begins its last note */
#define LAST_TICKS 840               /* and even so it has to breathe at some time */
#define LAST_RINGS 46                /* ticks from ring to ring */

#define HAND_WAITS 0
#define HAND_COMES 1
#define HAND_HITS 2                  /* it stays where it is, and strikes at HAND_FALLS */
#define HAND_LIES 3                  /* its light is open */
/* One of the face's two hands. */
struct Hand {
  int state;
  int timer;
  int side;                          /* -1 left of the face, 1 right */
  int x;                             /* its wrist, 1/256 cells */
  int y;
  int aim_x;                         /* where its palm goes */
  int aim_y;
  int flash;
  int number;                        /* of its blow, see foes_sees */
  int leads;                         /* it goes to where Wick will be, if he runs on as he does */
};
static struct Hand hands[2];
#define HAND_LEADS 24                /* so many ticks further on */
#define PALM (30 << 8)               /* from the wrist to the light in it */
#define HAND_FALLS 31                /* ticks of its move: now it hits */
#define HAND_WIDE 30                 /* cells around the light that it covers */

/* How many of the seven can still sing. */
static int left_voices(void){
  int n = 0;
  for (int i = 0; i < 7; i++) n += voices[i].state != VOICE_NONE && voices[i].state != VOICE_FALLS;
  return n;
}

/* The hue of the voice at a place in the half circle, 0..6. Whoever meets the Choir in the
 * deep shaft has perhaps not found every salt on his way down: then those that he could
 * not answer sing in the hues that he has. */
static int hue_of(int i){
  int hue = foes_rainbow(i);
  int has = 0;
  if (saved.salts >> hue & 1) return hue;
  for (int h = 0; h < HUES; h++) has += saved.salts >> h & 1;
  int pick = i % num_max(has, 1);
  for (int h = 0; h < HUES; h++) if (saved.salts >> h & 1 && pick-- == 0) return h;
  return HUE_CARBON;
}

/* One of the seven takes its place under the vault, in the dark: they stand in a half circle in the order of the rainbow, the
 * highest voice on the right. */
static void take_place(int i){
  static short across[7] = {-138, -99, -51, 0, 51, 99, 138};
  static short above[7] = {90, 124, 147, 157, 147, 124, 90};
  voice_place(&voices[i], hue_of(i), i % 3, hall_x + across[i] * 256, hall_y - above[i] * 256, 1);
  voices[i].turned = i > 3;
}

/* The hall is empty but for the seven. */
static void choir_begin(struct Beast* b){
  hall_x = b->x;
  hall_y = land_floor(b->x >> 8, b->y >> 8) << 8;
  for (int i = 0; i < 7; i++) take_place(i);
  silent = 0;
  singer_a = -1;
  singer_b = -1;
  last_singer = -1;
  face_light = 0;
  face_white = 0;
  face_refuses = 0;
  face_vain = 0;
  act = 0;
  called = 0;
  sunk = 0;
  eye_burst = -1;
  for (int i = 0; i < 2; i++){
    eye_spits[i] = 0;
    eye_had[i] = 0;
    hands[i].leads = 0;
    hands[i].state = HAND_WAITS;
    hands[i].timer = 0;
    hands[i].side = i ? 1 : -1;
    hands[i].flash = 0;
    eye_left[i] = 0;
  }
  b->state = CHOIR_ENTERS;
}

#define IN_SIGHT (150 << 8)
/* Who sings next: often one that is already wounded, never the same twice, and hardly
 * ever one that Wick would not see from his corner. */
static int choose(int but){
  int best = -1;
  int least = 1 << 20;
  for (int i = 0; i < 7; i++){
    struct Voice* v = &voices[i];
    if (v->state != VOICE_WAITS || i == but || i == last_singer) continue;
    int cost = num_random(200) + v->life * 200 / v->most + (num_max(num_abs(v->x - wick.x) - IN_SIGHT, 0) >> 6);
    if (cost >= least) continue;
    least = cost;
    best = i;
  }
  return best;
}

/* Each of the seven gets its share of the life that the whole Choir has today. What that
 * is can still have been changed after choir_begin (deep.c). */
static void share_out(struct Beast* b){
  for (int i = 0; i < 7; i++){
    voices[i].life = b->life * VOICE_LIFE / CHOIR_LIFE;
    voices[i].most = voices[i].life;
  }
}

/* Where its mouth and its two eyes are while it hovers. */
static int mouth_x(void){ return face_x; }
static int mouth_y(void){ return face_y + (43 << 8); }
static int eye_x(int i){ return face_x + (i ? 27 : -27) * 256; }
static int eye_y(void){ return face_y - (6 << 8); }

/* Whether the face is there, whether its mouth is open to the hues of both eyes, and whether so little
 * is left of it that it begins its last note. */
static int is_face(struct Beast* b){ return b->state >= FACE_RESTS; }
static int is_open(struct Beast* b){ return b->state == FACE_SINGS || b->state == FACE_HOLDS || b->state == FACE_SPENT; }
static int is_ending(struct Beast* b){ return b->life * LAST_PART < face_most; }

/* Whether its eyes can be hurt: at its slower pace always, at its full one only while they are open. */
static int is_looking(struct Beast* b){ return !game_bites() || (lids >= LIDS_SEE && b->state != FACE_BREATHES && !is_open(b)); }

/* The light in a hand lies towards the middle of the hall from its wrist, and has the hue of the eye on its side. */
static int palm_x(struct Hand* h){ return h->x - h->side * PALM; }
static int palm_hue(struct Hand* h){ return eye_hue[h->side > 0]; }

/* Whether the face yields to the fire of an eye now: not while the crystal above that has burst. */
static int is_whole(int i){ return i != eye_burst; }

/* So much has the fire of one eye taken. When that is a share its crystal bursts, and from then on only the other fire does
 * anything, until that has taken its share as well: then this one has grown again. */
static void eye_bears(int i, int points){
  eye_had[i] += points;
  if (eye_hue[0] == eye_hue[1] || eye_had[i] < face_most / SHARES) return;
  int x = eye_x(i);
  int y = eye_y() - (EYE_SIGN << 8);
  eye_burst = i;
  eye_had[!i] = 0;
  spark_burst(SPARK_FLAKE, x, y, 20, 900, 0, -100, 50, fire_tone(eye_hue[i], 5), 2);
  spark_fire(SPARK_GLINT, x, y, 16, 1100, 0, 0, eye_hue[i]);
  spark_fire(SPARK_GLINT, eye_x(!i), y, 24, 700, 0, 0, eye_hue[!i]);
  sound_play(SFX_GLASS, 220, 260);
  sound_play(SFX_CHOIR, 230, foes_note(eye_hue[!i]) * 2);
  mote_add(MOTE_FLAME, x, y, CRYSTAL_GIVES);
  game_stop(3);
}

/* Where an aim is taken: at whoever sings the hue that Wick burns, else at whoever
 * sings. */
static void show_target(struct Beast* b){
  int x = hall_x;
  int y = hall_y - (150 << 8);
  if (b->state == CHOIR_SINGS || b->state == CHOIR_RESTS){
    for (int k = 0; k < 2; k++){
      int i = k ? singer_a : singer_b;
      if (i < 0 || voices[i].state == VOICE_FALLS || voices[i].state == VOICE_NONE) continue;
      x = voices[i].x;
      y = voices[i].y - MOUTH_UP;
      if (voices[i].hue == saved.hue) break;
    }
  } else if (is_face(b)){
    int i = eye_hue[1] == saved.hue;
    if (!is_whole(i)) i = !i;
    x = eye_x(i);
    y = eye_y();
    if (is_open(b)){
      x = mouth_x();
      y = mouth_y();
    }
    for (int k = 0; k < 2; k++) if (hands[k].state == HAND_LIES && is_whole(k) && palm_hue(&hands[k]) == saved.hue){
      x = palm_x(&hands[k]);
      y = hands[k].y;
    }
  }
  b->x = x;
  b->y = y;
}

/* ---- The face ---- */

/* The hand begins to do something else. */
static void hand_go(struct Hand* h, int state){
  h->state = state;
  h->timer = 0;
}

/* It floats beside the face until it is sent. Then it goes after Wick, stays above him
 * while he can still get away, and strikes; and for a while it lies there with its light
 * open. */
static void tick_hand(struct Hand* h, int angry){
  int soon = angry || game_bites();
  h->timer++;
  if (h->flash) h->flash--;
  int gx = face_x + h->side * (112 << 8);
  int gy = face_y + (24 << 8) + num_sin(play.time * 6 + h->side * 200) / 3;
  int fast = 900;
  if (h->state == HAND_COMES){
    h->aim_x = h->leads ? num_clamp(wick.x + wick.vx * HAND_LEADS, play.arena[0] + 24 << 8, play.arena[2] - 24 << 8) : wick.x;
    h->aim_y = wick.y;
    gx = h->aim_x + h->side * PALM;
    gy = h->aim_y - 1500;
    fast = 1900;
    if (h->timer > (soon ? 24 : 34)){
      hand_go(h, HAND_HITS);
      h->number = foes_number();
      sound_play(SFX_WARN, 230, 180);
    }
  } else if (h->state == HAND_HITS){
    gx = h->x;
    gy = h->y;
    if (h->timer == HAND_FALLS){
      int px = palm_x(h);
      int floor = land_floor(px >> 8, h->y >> 8);
      if (beast_strike(px, h->y, (HAND_WIDE - 3) << 8, 15)) foes_wound(px, h->y, palm_hue(h));
      game_shake(2400);
      game_stop(2);
      sound_play(SFX_BLAST, 220, 170);
      sound_play(SFX_CRUMBLE, 200, 256);
      spark_burst(SPARK_DUST, px, h->y, 26, 1300, 0, -100, 40, skin_tone[SKIN_STONE], 3);
      scene_edit(EDIT_BLAST, px >> 8, (h->y >> 8) + 12, 14, 52, HUE_MAGNESIUM);
      if (floor - (h->y >> 8) < 46) for (int way = -1; way <= 1; way += 2){
        struct Note* n = note_add(NOTE_CREEPS, HUE_MAGNESIUM, px, (floor << 8) - 700, 0, 0, 46, 9);
        n->a = way;
      }
    }
    if (act_over(hand_hits, h->timer)) hand_go(h, HAND_LIES);
  } else if (h->state == HAND_LIES){
    gx = h->x;
    gy = h->y;
    if (h->timer > (game_bites() ? 60 : angry ? 50 : 80)) hand_go(h, HAND_WAITS);
  }
  h->x += num_clamp((gx - h->x) / 7, -fast, fast);
  h->y += num_clamp((gy - h->y) / 7, -fast, fast);
}

/* It draws everything to its mouth that is not held: Wick, dust, and the light. */
static void inhale(int strong){
  int dx = num_clamp(mouth_x() - wick.x, -30000, 30000);
  int dy = num_clamp(mouth_y() - wick.y, -30000, 30000);
  int l = num_length(dx, dy) + 1;
  int pull = wick.mode == HERO_HOLDS ? 0 : 26 * strong >> 8;
  wick.vx += dx * pull / l;
  wick.vy += dy * pull / l;
  for (int i = 0; i < 4; i++){
    int a = num_random(TURN);
    int far = 60 + num_random(120);
    int x = mouth_x() + (num_cos(a) * far >> 4);
    int y = mouth_y() + (num_sin(a) * far >> 4);
    if (y > hall_y - 600) y = hall_y - 600 - num_random(2000);
    spark_add(SPARK_GLINT, x, y, (mouth_x() - x) / 26, (mouth_y() - y) / 26, 24, fire_tone(eye_hue[i & 1], 3 + num_random(3)), 1 + (i & 1) + SPARK_ADD);
  }
}

/* What is loose flies up before the song. */
static void blow(int time){
  for (int i = 0; i < 3; i++){
    int x = hall_x + num_spread(200 << 8);
    int floor = land_floor(x >> 8, (hall_y >> 8) - 60);
    if (CELL_MAT(world_at(x >> 8, floor)) != SALT) continue;
    scene_edit(EDIT_DIG, x >> 8, floor, 4, x < face_x ? -5 : 5, -5);
  }
  spark_add(SPARK_DUST, mouth_x() + num_spread(4000), mouth_y() + num_spread(2000), num_spread(1500), num_spread(900), 40, skin_tone[SKIN_WHITE], 2);
}

/* The crystal that is nearest to Wick begins to ring with its note. */
static void ring_out(int hue){
  int best = -1;
  int least = 1 << 28;
  int x;
  int y;
  for (int i = 0; ; i++){
    int whole = salt_spire(i, &x, &y);
    if (whole < 0) break;
    if (!whole || num_abs(x - wick.x) >= least) continue;
    least = num_abs(x - wick.x);
    best = i;
  }
  if (best >= 0) salt_burst(best, hue);
}

/* One note, held until it cannot bear it any longer. It climbs, and one after the
 * other the crystals burst that somebody could stand behind; but its mouth stays
 * open. */
static void hold_on(int gone){
  int climbs = 256 + num_min(gone, 800) / 8;
  if (gone == 1){
    game_shake(1800);
    game_flash(60);
  }
  if (gone % LAST_RINGS == 1) for (int i = 0; i < 2; i++) sound_play(SFX_CHOIR, 240, foes_note(eye_hue[i]) * climbs / 256 / (1 + i));
  if (gone % LAST_RINGS == 6) foes_ring(mouth_x(), mouth_y(), 24, 260, 430, eye_hue[gone / LAST_RINGS & 1], 10, 112);
  if (gone % (LAST_RINGS * 2) == 60) ring_out(eye_hue[gone / LAST_RINGS / 2 & 1]);
  if (gone % 2 == 0) blow(gone);
  if (gone % 16 == 0) game_shake(300);
}

/* A hand goes after him, or to where he will be. */
static void send(struct Hand* h, int leads){
  h->leads = leads;
  hand_go(h, HAND_COMES);
}

#define SLURS 14                     /* ticks after which the other eye answers when it is angry */
/* Its eyes sing in turn, and only for that it opens them. Every second volley is meant for where he runs to. Returns the eye
 * whose turn it is. */
static int look_at_him(struct Beast* b, int angry){
  int gone = b->timer;
  int quick = game_bites();
  int often = quick ? angry ? 38 : 44 : angry ? 44 : 64;
  int turn = gone / often & 1;
  int ends = quick ? 232 : 250;
  if (gone == 2) sound_play(SFX_CHOIR, 200, foes_note(eye_hue[0]));
  if (gone == 20) sound_play(SFX_CHOIR, 200, foes_note(eye_hue[1]));
  if (gone > 16 && gone < 240){
    int left = often - 1 - gone % often;
    int pairs = quick && angry;
    /* What an eye announces comes as well: not when its song will be over by then. */
    if (gone + left < num_min(ends, 240)){
      if (left == CHOIR_GATHERS) eye_spits[turn] = choir_gathers(eye_hue[turn]);
      if (left == CHOIR_GATHERS - SLURS && pairs) eye_spits[!turn] = choir_gathers(eye_hue[!turn]);
    }
    if (left == 0) volley(eye_hue[turn], eye_x(turn), eye_y(), angry ? 3 : 2, quick && gone / often & 2);
    if (gone % often == SLURS - 1 && pairs && gone > often && gone < ends) volley(eye_hue[turn], eye_x(turn), eye_y(), 1, 0);
  }
  if (gone > ends) beast_go(b, FACE_RESTS);
  return turn;
}

/* A hand strikes, and while he still runs from it the other one comes down on the way that he has taken. */
static void strike(struct Beast* b, int angry){
  int gone = b->timer;
  int quick = game_bites();
  if (gone == 1) send(&hands[wick.x > face_x], 0);
  if (gone == (quick ? 26 : 62) && (quick || angry)) send(&hands[hands[0].state == HAND_WAITS ? 0 : 1], quick);
  if (gone > (quick ? 156 : angry ? 190 : 150)) beast_go(b, FACE_RESTS);
}

#define CALL_FIRST 26                /* ticks after its call until the first of the seven is there, */
#define CALL_STEP 13                 /* and from one to the next */
#define CALL_TICKS 160
/* It breaks off whatever it was doing and calls: its eyes fall shut, the hall grows dark, and one after the other those who have
 * been silenced are in their places again, from the lowest to the highest, as at the beginning. The crystals burst that
 * somebody could stand behind. */
static void call_them(struct Beast* b){
  int gone = b->timer;
  int i = (gone - CALL_FIRST) / CALL_STEP;
  int x;
  int y;
  if (gone == 1){
    foes_quiet();
    for (int n = 0; n < NOTES; n++) if (notes[n].way) note_ends(&notes[n]);
    for (int k = 0; k < 2; k++){
      eye_spits[k] = 0;
      if (hands[k].state != HAND_WAITS) hand_go(&hands[k], HAND_WAITS);
    }
    glass_blow_out(hall_x, hall_y, 300);
    sound_play(SFX_CRY + 5, 256, 160);
    game_shake(2000);
    songs = 0;
  }
  sky_want(HUE_POTASSIUM, 160, num_min(gone, 74));
  for (int n = 0; n < 4; n++){
    /* The salt of the others rises. */
    int from = hall_x + num_spread(190 << 8);
    spark_add(SPARK_FLAKE, from, hall_y - 500 - num_random(5000), (hall_x - from) / 90, -300 - num_random(400), 80, skin_tone[SKIN_WHITE], 1 + num_random(2));
  }
  if (gone >= CALL_FIRST && (gone - CALL_FIRST) % CALL_STEP == 0 && i < 7){
    struct Voice* v = &voices[i];
    take_place(i);
    v->light = 60;
    sound_play(SFX_CHOIR, 220, foes_note(v->hue));
    spark_fire(SPARK_GLINT, v->x, v->y - 5000, 20, 900, 0, 0, v->hue);
    if (salt_spire(i, &x, &y) > 0) salt_burst(i, v->hue);
  }
  if (gone > CALL_TICKS) beast_go(b, FACE_CHORDS);
}

#define SONGS 7
/* They sing together, once: with each song another of them joins in, and the arches of the thread between the walls stand
 * closer and come sooner. The last one is sung by all, and is as wide as the first. */
static void sing_together(struct Beast* b){
  static short wide[7] = {148, 140, 130, 120, 112, 104, 150};     /* cells from crown to crown */
  static short warns[7] = {72, 56, 50, 46, 43, 40, 58};           /* ticks */
  if (arcade_rests()){
    if (songs == SONGS){
      beast_go(b, FACE_SPENT);
      return;
    }
    int soon = game_bites() ? warns[songs] : warns[songs] * 3 / 2;
    voice_sing(&voices[songs], 0, soon, 2000);
    arcade_begin(play.arena[0], play.arena[2], hall_y >> 8, voices[songs].hue, wide[songs], soon);
    songs++;
  }
  sky_want(voices[songs - 1].hue, 220, 30);
}

#define SPENT_TICKS 270
#define SPENT_SINKS (14 << 8)        /* 1/256 cells */
#define SPENT_WIDE (134 << 8)        /* from its middle to a wrist: nothing lies before its mouth */
/* That was all they had. The seven go out one after the other, and the face hangs there with its mouth open and its hands on
 * the ground. */
static void hang_open(struct Beast* b){
  int gone = b->timer;
  int i = gone / 9;
  if (gone == 1){
    eye_burst = -1;
    for (int k = 0; k < 2; k++){
      eye_had[k] = 0;
      hand_go(&hands[k], HAND_LIES);
    }
  }
  if (gone % 9 == 0 && i > 0 && i <= 7){
    struct Voice* v = &voices[7 - i];
    if (v->state != VOICE_NONE){
      foes_shatter(v->x, v->y, 22, 800, 0);
      spark_fire(SPARK_GLINT, v->x, v->y - 4000, 16, 900, 0, 0, v->hue);
      sound_play(SFX_GLASS, 130, 220 + i * 20);
      sound_play(SFX_CHOIR, 110, foes_note(v->hue) / 2);
      v->state = VOICE_NONE;
    }
  }
  if (gone < SPENT_TICKS - 20) for (int k = 0; k < 2; k++){
    struct Hand* h = &hands[k];
    h->timer = 1;
    h->x += num_clamp((hall_x + h->side * SPENT_WIDE - h->x) / 9, -900, 900);
    h->y += num_clamp((hall_y - (18 << 8) - h->y) / 9, -900, 900);
  }
  if (gone % 5 == 0) spark_carry(face_x + num_spread(60 << 8), face_y + num_spread(50 << 8), num_spread(60), 0, CELL(SALT, COL_SALT + (gone & 3)));
  if (gone % 70 == 20) sound_play(SFX_CHOIR, 120, 70);
  if (gone > SPENT_TICKS) beast_go(b, FACE_RESTS);
}

/* One tick of the face. Its deeds come in a fixed order, with a pause after each: its eyes
 * sing in turn, its hands strike, or it breathes in, and what it has breathed in comes out
 * as a song that shakes the hall. Once, when little is left of it, it calls the others for help. */
static void face_think(struct Beast* b){
  int angry = b->life * 2 < face_most;
  int quick = game_bites();
  int gone = b->timer;
  int dim = 14;
  int hue = eye_hue[play.time >> 6 & 1];
  int calls = b->state == FACE_CALLS || b->state == FACE_CHORDS;
  sunk = num_toward(sunk, b->state == FACE_SPENT ? SPENT_SINKS : 0, 90);
  lids = num_toward(lids, b->state == FACE_LOOKS || (!quick && !calls) ? LIDS_UP : 0, LIDS_FAST);
  /* It steps back into the dark while the others sing. */
  face_light = num_toward(face_light, calls ? 120 : 256, 4);
  face_x = hall_x + num_sin(play.time * 3) * 2;
  face_y = hall_y - (FACE_HIGH << 8) + (num_sin(play.time * 5) >> 1) + sunk;
  if (eye_rest) eye_rest--;
  if (face_refuses) face_refuses--;
  for (int i = 0; i < 2; i++){
    if (eye_left[i]) eye_left[i]--;
    if (eye_spits[i]) eye_spits[i]--;
  }
  tick_hand(&hands[0], angry);
  tick_hand(&hands[1], angry);
  if (calls){
    if (b->state == FACE_CALLS) call_them(b);
    else sing_together(b);
    return;
  }
  if (b->state == FACE_RESTS){
    static int deeds[6] = {FACE_STRIKES, FACE_LOOKS, FACE_BREATHES, FACE_STRIKES, FACE_BREATHES, FACE_LOOKS};
    int rests = quick ? angry ? 14 : 22 : angry ? 50 : 80;
    if (gone > rests) beast_go(b, is_ending(b) ? FACE_BREATHES : deeds[act++ % 6]);
  } else if (b->state == FACE_LOOKS){
    hue = eye_hue[look_at_him(b, angry)];
    dim = 6;
  } else if (b->state == FACE_STRIKES) strike(b, angry);
  else if (b->state == FACE_BREATHES){
    if (gone == 1) sound_play(SFX_CHOIR, 200, 100);
    if (gone == 1) sound_play(SFX_WARN, 200, 150);
    dim = 14 + num_min(gone, 70);
    if (gone > 20) inhale(num_min((gone - 20) * 5, 256));
    if (gone == 34) glass_blow_out(mouth_x(), mouth_y(), 260);
    if (gone > 90) beast_go(b, is_ending(b) ? FACE_HOLDS : FACE_SINGS);
  } else if (b->state == FACE_SINGS){
    int often = angry ? 30 : 38;
    dim = num_max(12, 84 - gone * 7);
    if (gone == 1){
      game_shake(1800);
      game_flash(60);
    }
    if (gone % 58 == 1) for (int i = 0; i < 2; i++) sound_play(SFX_CHOIR, 240, foes_note(eye_hue[i]) / (1 + i));
    if (gone % often == 6 && gone < 130) foes_ring(mouth_x(), mouth_y(), 24, 260, 430, gone / often & 1 ? eye_hue[1] : eye_hue[0], 12, 112);
    if (gone < 130 && gone % 2 == 0) blow(gone);
    if (gone > 160) beast_go(b, FACE_RESTS);
  } else if (b->state == FACE_HOLDS){
    dim = num_max(6, 84 - gone * 7);
    hold_on(gone);
    if (gone > LAST_TICKS) beast_go(b, FACE_RESTS);
  } else if (b->state == FACE_SPENT) hang_open(b);
  sky_want(hue, b->state == FACE_RESTS ? 90 : 200, dim);
}

/* ---- How it goes ---- */

#define CANON 34                     /* ticks by which the second of two begins later: a dash for the ring of each */
/* One of them sings, or two when two have been silenced already, and the light of the nave
 * goes with them. Every second volley is meant for where he runs to. When they have ended, everybody rests. */
static void sing_on(struct Beast* b){
  int two = silent >= 2;
  int quick = game_bites();
  int often = quick ? two ? 88 : 50 : two ? 104 : 72;                 /* ticks from volley to volley of the same voice, */
  int first = quick ? 30 : 36;                                        /* and to its first; */
  int second = quick ? 44 : 88;                                       /* that of the other of two */
  if (b->timer == 1){
    singer_a = choose(-1);
    singer_b = two ? choose(singer_a) : -1;
    if (singer_a >= 0) voice_sing(&voices[singer_a], two ? 2 : 1, BREATH, two ? 260 : 240);
    if (singer_b >= 0) voice_sing(&voices[singer_b], 2, quick ? BREATH + CANON : BREATH, 260);
  }
  int busy = 0;
  for (int k = 0; k < 2; k++){
    int i = k ? singer_b : singer_a;
    if (i < 0) continue;
    struct Voice* v = &voices[i];
    busy |= v->state == VOICE_BREATHES || v->state == VOICE_SINGS || v->state == VOICE_ENDS;
    /* Two of them take turns. */
    int left = ((k ? second : first) - v->timer % often + often) % often;
    if (v->state != VOICE_SINGS || v->timer + left >= v->long_ - 24) continue;
    if (left == CHOIR_GATHERS) v->spits = choir_gathers(v->hue);
    if (left == 0) volley(v->hue, v->x, v->y - MOUTH_UP, two ? 2 : 1, quick && v->timer / often & 1);
  }
  if (singer_a >= 0 && (singer_b < 0 || play.time >> 5 & 1 || voices[singer_b].state == VOICE_FALLS)) light_of(&voices[singer_a], 4);
  else if (singer_b >= 0) light_of(&voices[singer_b], 4);
  if (b->timer > 4 && !busy){
    last_singer = singer_a;
    beast_go(b, CHOIR_RESTS);
  }
}

/* What is left of them comes together in the dark. One face needs two eyes: if the
 * last song silenced both who sang it, the later of them is heard once more. */
static void join(struct Beast* b){
  int gone = b->timer;
  int first = -1;
  int second = -1;
  if (gone == 1 && left_voices() < LAST_VOICES){
    struct Voice* v = &voices[fallen];
    v->life = 1;
    v->light = 24;
    voice_go(v, VOICE_WAITS);
  }
  for (int i = 0; i < 7; i++) if (voices[i].state != VOICE_NONE && voices[i].state != VOICE_FALLS){
    if (first < 0) first = i;
    else second = i;
  }
  sky_want(HUE_POTASSIUM, 160, gone < 250 ? num_min(gone, 78) : num_max(0, 78 - (gone - 250) * 2));
  if (first >= 0 && second >= 0){
    voices[first].gx = hall_x - (27 << 8);
    voices[second].gx = hall_x + (27 << 8);
    voices[first].gy = hall_y - ((FACE_HIGH + 6) << 8);
    voices[second].gy = voices[first].gy;
    eye_hue[0] = voices[first].hue;
    eye_hue[1] = voices[second].hue;
  }
  if (gone == 30 && first >= 0) voice_sing(&voices[first], 0, BREATH, 400);
  if (gone == 60 && second >= 0) voice_sing(&voices[second], 0, BREATH, 400);
  if (gone > 40 && gone < 200){
    /* The salt of the others rises. */
    for (int i = 0; i < 5; i++){
      int x = hall_x + num_spread(190 << 8);
      int y = hall_y - 500 - num_random(7000);
      spark_add(SPARK_FLAKE, x, y, (hall_x - x) / 60, -420 - num_random(300), 90, skin_tone[SKIN_WHITE], 1 + num_random(2));
    }
  }
  /* He has seen that before. */
  if (gone == 90 && game_tries() > 0) b->timer = 148;
  if (gone == 150){
    for (int i = 0; i < 7; i++) if (voices[i].state != VOICE_NONE){
      foes_shatter(voices[i].x, voices[i].y, 24, 800, 0);
      voices[i].state = VOICE_NONE;
      still_take(i);
    }
    foes_quiet();
    face_x = hall_x;
    face_y = hall_y - (FACE_HIGH << 8);
    for (int i = 0; i < 2; i++){
      hands[i].x = face_x + hands[i].side * (112 << 8);
      hands[i].y = hall_y - (20 << 8);
    }
    game_shake(1500);
  }
  if (gone > 150) face_light = num_min((gone - 150) * 3, 256);
  if (gone == 240){
    sound_play(SFX_CRY + 5, 256, 200);
    game_teach(face_line);
  }
  if (gone > 250 && gone % 20 == 0 && gone < 330) sound_play(SFX_CHOIR, 200, foes_note(foes_rainbow((gone - 250) / 20 * 2)));
  if (gone > (game_tries() > 0 ? 290 : 330)){
    face_most = b->life;
    lids = LIDS_UP;
    beast_go(b, FACE_RESTS);
  }
}

#define DRAUGHT 13                   /* cells further in every tick */
#define FLOOR_WIDE 432               /* cells */
/* Burning sulphur leaves poison on the ground, and this hall has no draught that would
 * carry it away. Seven mouths that breathe in do: here and there some of it rises. at
 * goes round and round over the floor; the poison may also lie in holes that songs have
 * torn into it. */
static void clear_air(int at){
  int x = (hall_x >> 8) - FLOOR_WIDE / 2 + at % FLOOR_WIDE;
  int floor = hall_y >> 8;
  int y = floor + 10;
  while (y > floor - 20 && CELL_MAT(world_at(x, y)) != MIASMA) y -= 2;
  if (y <= floor - 20) return;
  scene_edit(EDIT_TURN, x, y - 4, 9, MIASMA, AIR);
  for (int i = 0; i < 3; i++) spark_add(SPARK_DUST, (x + num_spread(7)) << 8, y << 8, (hall_x - (x << 8)) / 70, -300 - num_random(200), 60, fire_tone(HUE_SULPHUR, 2 + i), 1);
}

/* Ticks of its end, from the last blow on. */
#define END_NOTES 90
#define END_STEP 32
#define END_CHORD (END_NOTES + 7 * END_STEP)
#define END_FALLS (END_CHORD + 56)
#define END_GONE (END_FALLS + 124)
#define END_PALES 56                 /* ticks in which the light goes out of it */
#define END_WORDS (END_GONE + 16)
#define END_FADES (END_WORDS + 130)
#define END_OVER (END_FADES + 90)
/* Its end: seven notes, one after the other, then all of them; it falls like snow, and
 * when nothing is left of it but seven lights, the words can be read. */
static void end_quietly(struct Beast* b){
  int gone = b->timer;
  int i = gone >= END_NOTES ? num_min((gone - END_NOTES) / END_STEP, 6) : -1;
  play.safe = 60;
  play.shake = 0;
  /* Nobody goes out any more now, and nothing is to be left that could do it later. */
  if (gone % 8 == 0) flame_gain(1);
  for (int k = 1; k < 4; k++) clear_air(play.time * DRAUGHT + k * FLOOR_WIDE / 4);
  if (gone == 1){
    foes_quiet();
    for (int n = 0; n < NOTES; n++) if (notes[n].way) note_ends(&notes[n]);
    for (int k = 0; k < 2; k++) if (hands[k].state != HAND_WAITS) hand_go(&hands[k], HAND_WAITS);
    for (int k = 0; k < 7; k++) voices[k].state = VOICE_NONE;
    arcade_clear();
    sound_music(MUSIC_NONE);
  }
  tick_hand(&hands[0], 0);
  tick_hand(&hands[1], 0);
  /* Note by note the light comes back, but not all of it before the end. */
  if (i < 0) sky_want(0, 0, num_min(gone, 70));
  else if (gone < END_CHORD) sky_want(foes_rainbow(i), 240, 60 - i * 5);
  else sky_want(foes_rainbow(i), num_max(0, 240 - (gone - END_CHORD) * 4), num_clamp(gone - END_CHORD - 20, 12, 62));
  if (i >= 0 && gone < END_CHORD && (gone - END_NOTES) % END_STEP == 0) sound_play(SFX_CHOIR, 220, foes_note(foes_rainbow(i)));
  if (gone == END_CHORD) for (int k = 0; k < 7; k += 2) sound_play(SFX_CHOIR, 180, foes_note(foes_rainbow(k)));
  if (gone == END_WORDS) game_note("Verse three is for whoever comes after.");
  if (gone >= END_FALLS){
    /* It grows white; then the light goes out of it, and what is left is snow, which
     * begins to fall below where the words will be. */
    int left = END_GONE - gone;
    int thick = left < 0 ? 2 : left < END_PALES ? 5 : 2;
    int high = left > 0 && left < END_PALES ? 84 : 62;
    face_white = num_min((gone - END_FALLS) * 3 / 4, 50);
    if (left < END_PALES){
      face_light = num_max(left, 0) * 256 / END_PALES;
      face_white = face_white * face_light >> 8;
    }
    if (gone >= END_FADES) thick = 1;
    for (int k = 0; k < thick; k++) spark_add(SPARK_FLAKE, face_x + num_spread(76 << 8), face_y + ((86 - high) << 8) + num_spread(high << 8), num_spread(130), num_random(90), 150 + num_random(120), skin_tone[SKIN_WHITE], 1 + num_random(3));
    if (gone % 6 == 0) spark_carry(face_x + num_spread(70 << 8), face_y + num_spread(60 << 8), num_spread(80), 0, CELL(SALT, COL_SALT + (gone & 3)));
  }
  if (gone > END_OVER){
    b->life = 1;
    beast_harm(b, 2, HUES + 1, b->x, b->y, 0, 0);
  }
}

#define SEEN_FROM (104 << 8)         /* the middle of a picture in which all of them are, above the floor */

/* One tick of the Choir, from the dark at the beginning to its end. Whoever comes back to it sees them come in less than half
 * the time. */
static void choir_think(struct Beast* b){
  int again = game_tries() > 0;
  int apart = again ? 6 : 15;        /* ticks from one that comes to the next, */
  int all = again ? 74 : 170;        /* and until the first of them draws breath */
  clear_air(play.time * DRAUGHT);
  game_watch(hall_x, hall_y - SEEN_FROM);
  silent = 7 - left_voices();
  if (b->state == CHOIR_ENTERS){
    /* They come out of the dark, from the lowest to the highest. */
    int i = (b->timer - 12) / apart;
    if (b->timer == 1) share_out(b);
    sky_want(foes_rainbow(num_clamp(i, 0, 6)), b->timer < all - 40 ? 200 : 60, 20);
    if (b->timer >= 12 && (b->timer - 12) % apart == 0 && i < 7){
      voices[i].light = 60;
      sound_play(SFX_CHOIR, 200, foes_note(voices[i].hue));
      spark_fire(SPARK_GLINT, voices[i].x, voices[i].y - 5000, 20, 900, 0, 0, voices[i].hue);
    }
    for (int k = 0; k < 7; k++) if (b->timer == 12 + k * apart + 14) voice_stands(&voices[k]);
    if (b->timer == all - 42){
      sound_play(SFX_CRY + 5, 200, 256);
      game_teach("Each voice yields only to the salt above its head, and only while it sings.");
    }
    if (b->timer > all) beast_go(b, CHOIR_SINGS);
  } else if (b->state == CHOIR_SINGS) sing_on(b);
  else if (b->state == CHOIR_RESTS){
    sky_want(0, 0, 8);
    if (b->timer > (game_bites() ? 18 : 60)){
      if (silent >= 7 - LAST_VOICES) beast_go(b, CHOIR_JOINS);
      else beast_go(b, CHOIR_SINGS);
    }
  } else if (b->state == CHOIR_JOINS) join(b);
  else if (b->state == CHOIR_ENDS) end_quietly(b);
  else face_think(b);
  if (b->kind) show_target(b);
}

/* Parts for blows: 1 to 7 the voices, 8 and 9 the eyes, open or shut, 10 the mouth, 11 and 12
 * the hands. */
static int choir_part(struct Beast* b, int x, int y, int r){
  if (!is_face(b)){
    int i = b->state == CHOIR_SINGS || b->state == CHOIR_RESTS ? voice_at(0, 7, x, y, r) : -1;
    return i + 1;
  }
  if (b->state == CHOIR_ENDS) return 0;
  for (int i = 0; i < 2; i++){
    struct Hand* h = &hands[i];
    if (h->state == HAND_LIES && num_abs(x - palm_x(h)) < r + (24 << 8) && num_abs(y - h->y) < r + (24 << 8)) return 11 + i;
    if (num_abs(x - eye_x(i)) < r + (15 << 8) && num_abs(y - eye_y()) < r + (9 << 8)) return 8 + i;
  }
  if (is_open(b) && num_abs(x - mouth_x()) < r + (24 << 8) && num_abs(y - mouth_y()) < r + (16 << 8)) return 10;
  return 0;
}

/* It can be hit wherever one of its parts is. */
static int choir_touches(struct Beast* b, int x, int y, int r){ return choir_part(b, x, y, r); }

#define FACE_SAYS 3                  /* fruitless hits before its line is said again */

/* What a blow takes from the whole of it: that depends on what it hits, and in which hue. Each eye and each palm yields to
 * its own, the mouth to those of both eyes, and all else is given back, as ever. The last blow does not kill it but lets
 * its end begin. */
static int choir_struck(struct Beast* b, int points, int hue, int x, int y){
  if (hue > HUES) return points;                           /* its end */
  int part = choir_part(b, x, y, 1200);
  if (!part || b->state == CHOIR_ENDS) return 0;
  if (part <= 7) return voice_struck(&voices[part - 1], b, points, hue, x, y);
  if (part <= 9 && !is_looking(b)){
    /* Lids of salt. */
    if (points < 4 || eye_rest) return 0;
    eye_rest = 6;
    spark_fire(SPARK_SPARK, x, y, 4, 600, 0, 0, hue);
    sound_play(SFX_GLASS, 70, 480);
    return 0;
  }
  int eye = part >= 11 ? part - 11 : part >= 8 && part < 10 ? part - 8 : hue == eye_hue[1];      /* whose fire is wanted there */
  int fits = hue == eye_hue[eye] && is_whole(eye);
  int through = 0;
  if (fits || hue == HUES){
    through = b->state == FACE_SPENT ? points * 2 : part == 10 ? points * 3 / 2 : points;
    if (points > 2 && part >= 11) hands[part - 11].flash = 12;
    else if (points > 2) face_flash = part == 10 ? 10 : 8;
    if (points > 2 && part < 10) eye_left[part - 8] = 12;
  } else if (!eye_rest && points > 3){
    eye_rest = 16;
    face_refuses = REFUSES;
    if (++face_vain % FACE_SAYS == 0) game_teach(face_line);
    choir_returns(hue, x, y);
    sound_play(SFX_GLASS, 90, 480);
  }
  if (hue < HUES) through = beast_bears(b, through);
  if (fits && game_bites() && b->state != FACE_SPENT) eye_bears(eye, through);
  if (!called && (game_bites() || !deep_floor) && b->life - through < face_most / CALLS_AT){
    /* No blow takes it past the moment in which it calls for help. */
    through = num_max(b->life - face_most / CALLS_AT, 0);
    called = 1;
    beast_go(b, FACE_CALLS);
  }
  if (through > 2) face_by = hue < HUES ? hue : HUE_CARBON;
  tell(x, y, face_by, through);
  if (through >= b->life){
    /* It does not burst: it stops. */
    b->life = 1;
    game_taught();
    beast_go(b, CHOIR_ENDS);
    return 0;
  }
  return through;
}

/* The core's own end comes after end_quietly and has nothing left to do. */
static void choir_dies(struct Beast* b){ face_light = 0; }

/* ---- Looks ---- */

#define PALM_SIGN 26                 /* cells from the light in it to the salt above that */
/* The hand, the light in it and its salt, and around the place where it is about to strike a circle that closes. */
static void draw_hand(struct Hand* h){
  int move = h->state == HAND_HITS ? hand_hits : hand_lies;
  int time = h->state == HAND_HITS ? h->timer : play.time + h->side * 30;
  int px = palm_x(h);
  skin_open();
  skin_most = face_light * SKIN_ANY >> 8;
  skin_tint = (TONE(face_white, face_white, face_white) << 2) + shine_through(face_by, h->flash * 3);
  act_draw(move, time, h->x + trembles(h->flash), h->y, 0, h->side > 0, FACE_SIZE);
  skin_layer = 9;
  int open = h->state == HAND_LIES && is_whole(h->side > 0);
  int hue = palm_hue(h);
  skin_ball(px, h->y - 200, open ? 1300 + (num_sin(play.time * 30) >> 4) : 500, SKIN_FIRE(hue, 4));
  skin_layer = 10;
  if (open) skin_ball(px, h->y - 200, 800 + (num_sin(play.time * 30) >> 5), SKIN_FIRE(hue, 7));
  skin_close(h->flash);
  fire_lamp(px, h->y, open ? 26 : 12, hue, open ? 1000 : 400);
  if (open) sign_show(px + choir_shakes(face_refuses), h->y - (PALM_SIGN << 8), hue);
  if (h->state == HAND_HITS && h->timer < HAND_FALLS){
    /* Where it will hit: a circle that closes. */
    int r = HAND_WIDE + (HAND_FALLS - h->timer);
    for (int i = 0; i < 32; i++){
      int a = i * 32 + play.time * 4;
      scene_speck(px + (num_cos(a) * r >> 4), h->y + (num_sin(a) * r >> 4), h->timer > 18 ? 2 : 1, fire_tone(HUE_STRONTIUM, 3 + h->timer / 8));
    }
  }
}

#define TONGUES 7
/* The light that it has breathed in burns far down in its throat, on either side in
 * the hue of the eye above. */
static void draw_throat(void){
  static short wide[4] = {4500, 3300, 2100, 1000};
  static short high[4] = {1500, 1240, 900, 560};
  static char tone[4] = {2, 4, 6, 7};
  int x = mouth_x();
  int y = mouth_y();
  /* Tongues of it stand up from the floor of the mouth, the longest in the middle. */
  for (int i = 0; i < TONGUES; i++){
    int k = i - TONGUES / 2;
    int beat = num_sin(play.time * (41 + (i * 5 & 7) * 3) + i * 300);
    int up = 2500 - num_abs(k) * 420 + (beat >> 3);
    skin_layer = 10;
    skin_limb(x + k * 1150, y + 100, 820, x + k * 1000 + (beat >> 4), y - up, 130, SKIN_FIRE(eye_hue[k > 0], 2 + (i & 1)));
  }
  for (int i = 0; i < 4; i++){
    int h = high[i] + (num_sin(play.time * (31 + i * 9)) >> 5);
    skin_layer = 11 + i;
    for (int side = 0; side < 2; side++){
      int w = wide[i] + (num_sin(play.time * (23 + i * 7) + side * 400) >> 4);
      skin_limb(x, y, h, x + (side ? w : -w), y - 60, h / 4, SKIN_FIRE(eye_hue[side], tone[i]));
    }
  }
}

/* The face as it sleeps, wakes, sings or breaks, the fire in its eyes and its throat, the salts to which it yields, and
 * both hands. */
static void draw_face(struct Beast* b){
  int move = great_sleeps;
  int time = play.time;
  int gone = b->timer;
  int mouth = 0;
  int eyes = 1;
  if (b->state == CHOIR_JOINS){
    eyes = gone > 262;
    if (gone > 230){
      move = great_opens;
      time = gone - 230;
    }
  } else if (b->state == CHOIR_ENDS){
    move = great_opens;
    time = num_max(0, 70 - gone);
    eyes = gone < 50;
    if (gone > END_FALLS){
      move = great_breaks;
      time = num_min((gone - END_FALLS) / 3, 44);
    }
  } else if (b->state == FACE_BREATHES){
    move = great_sings;
    time = gone < 25 ? gone : 25;
    eyes = is_looking(b);
  } else if (b->state == FACE_SPENT){
    move = great_sings;
    time = 32 + gone / 4 % 19;
    mouth = 1;
    eyes = 0;
  } else if (is_open(b)){
    /* The note goes on for as long as it sings. */
    int end = b->state == FACE_HOLDS ? LAST_TICKS - 32 : 128;
    move = great_sings;
    time = gone < 7 ? 25 + gone : gone < end ? 32 + (gone - 7) % 19 : gone - end + 52;
    mouth = gone > 5 && gone < end + 12;
    eyes = 0;                        /* half shut, and nobody looks at them now */
  } else {
    move = great_opens;
    time = lids;
    eyes = lids >= LIDS_SEE;
  }
  skin_open();
  skin_most = face_light >= 256 ? SKIN_ANY : face_light * (b->state == CHOIR_ENDS ? SKIN_ANY : 110) >> 8;
  skin_tint = (TONE(face_white, face_white, face_white) << 2) + shine_through(face_by, face_flash * 3);
  act_draw(move, time, face_x + trembles(face_flash), face_y, 0, 0, FACE_SIZE);
  skin_layer = 9;
  if (eyes) for (int i = 0; i < 2; i++){
    /* Its hue has to be seen, so only its pupil is white hot. */
    int big = !is_whole(i) ? 700 : b->state == FACE_LOOKS ? 1700 + (num_sin(play.time * 40 + i * 512) >> 4) : 1150;
    if (eye_spits[i]) big += (CHOIR_GATHERS - eye_spits[i]) * 36;
    int x = eye_x(i) + num_clamp((wick.x - eye_x(i)) / 40, -900, 900);
    int y = eye_y() + num_clamp((wick.y - eye_y()) / 60, -300, 300);
    skin_layer = 9;
    skin_ball(x, y, big + eye_left[i] * 40, SKIN_FIRE(eye_hue[i], 3));
    skin_layer = 10;
    skin_ball(x, y, big * 3 / 4, SKIN_FIRE(eye_hue[i], 4));
    skin_layer = 11;
    skin_ball(x, y, big / 4, SKIN_FIRE(eye_hue[i], 7));
  }
  if (mouth) draw_throat();
  skin_close(face_flash);
  if (face_flash) face_flash--;
  for (int i = 0; i < 2; i++) choir_needles(eye_x(i), eye_y(), eye_spits[i], eye_hue[i]);
  if (eyes) for (int i = 0; i < 2; i++) fire_lamp(eye_x(i), eye_y(), b->state == FACE_LOOKS ? 40 : 24, eye_hue[i], b->state == FACE_LOOKS ? 1300 : 700);
  if (b->state != CHOIR_ENDS && (eyes || is_open(b) || (is_face(b) && is_looking(b)))) for (int i = 0; i < 2; i++) if (is_whole(i)) sign_show(eye_x(i) + choir_shakes(face_refuses), eye_y() - (EYE_SIGN << 8), eye_hue[i]);
  if (mouth) for (int i = 0; i < 2; i++) fire_lamp(mouth_x() + (i ? 14 : -14) * 256, mouth_y(), 44, eye_hue[i], 1300 + (num_sin(play.time * 37 + i * 500) >> 5));
  draw_hand(&hands[0]);
  draw_hand(&hands[1]);
}

/* Those of the seven who have left the wall, or the face; and at its end a light for each
 * of the seven. */
static void choir_draws(struct Beast* b){
  /* Those whom it has called stand in front of it. */
  int called_back = b->state >= FACE_CALLS && b->state <= FACE_SPENT;
  if (called_back) draw_face(b);
  for (int i = 0; i < 7; i++) if (!still_shows(i)) draw_voice(&voices[i]);
  if (face_light > 0 && !called_back) draw_face(b);
  if (b->state == CHOIR_ENDS && b->timer >= END_NOTES){
    /* A light for each of them, in the half circle they stood in. */
    int n = num_min((b->timer - END_NOTES) / END_STEP + 1, 7);
    int fades = b->timer > END_FADES ? num_max(0, 256 - (b->timer - END_FADES) * 3) : 256;
    for (int i = 0; i < n; i++){
      int a = 512 + 60 + i * 65;
      int x = hall_x + (num_cos(a) * 128 >> 4);
      int y = hall_y - (70 << 8) + (num_sin(a) * 118 >> 4);
      int r = (560 + (num_sin(play.time * 11 + i * 140) >> 5)) * fades >> 8;
      skin_open();
      for (int k = 0; k < 8; k++){
        int far = k & 1 ? r / 2 : r;
        skin_limb(x, y, r * 2 / 3, x + (num_cos(k * 128) * far >> 10), y + (num_sin(k * 128) * far >> 10), 50, SKIN_FIRE(foes_rainbow(i), 4));
      }
      skin_layer = 2;
      skin_ball(x, y, r * 2 / 3, SKIN_FIRE(foes_rainbow(i), 7));
      skin_close(0);
      fire_lamp(x, y, 26, foes_rainbow(i), 900 * fades >> 8);
    }
  }
}

/* ---- For stratum6.c ---- */

/* Tell beast.c about the Choir and the novice. */
void choir_init(void){
  struct Kind* k = beast_kind("choir", CHOIR_LIFE, 20 << 8, 0, choir_think, choir_draws);
  k->flags = KIND_BOSS | KIND_PACED;
  k->begin = choir_begin;
  k->struck = choir_struck;
  k->touches = choir_touches;
  k->dies = choir_dies;
  k = beast_kind("novice", NOVICE_LIFE, 20 << 8, 0, novice_think, novice_draw);
  k->flags = KIND_BOSS | KIND_PACED;
  k->begin = novice_begin;
  k->struck = novice_struck;
  k->touches = novice_touches;
  k->dies = novice_dies;
}

/* Find their moves by name. */
void choir_dress(void){
  voice_waits[0] = act_find("choir-waits");
  voice_waits[1] = act_find("choir-b-waits");
  voice_waits[2] = act_find("choir-c-waits");
  voice_sings[0] = act_find("choir-sings");
  voice_sings[1] = act_find("choir-b-sings");
  voice_sings[2] = act_find("choir-c-sings");
  voice_weeps[0] = act_find("choir-weeps");
  voice_weeps[1] = act_find("choir-b-weeps");
  voice_weeps[2] = act_find("choir-c-weeps");
  great_sleeps = act_find("great-sleeps");
  great_opens = act_find("great-opens");
  great_sings = act_find("great-sings");
  great_breaks = act_find("great-breaks");
  hand_lies = act_find("great-hand-lies");
  hand_hits = act_find("great-hand-hit");
  part_halo = skin_figure("choir-halo");
}

/* Nobody sings, and nothing that was sung is left. */
void choir_clear(void){
  for (int i = 0; i < NOTES; i++) notes[i].way = 0;
  for (int i = 0; i < VOICES; i++) voices[i].state = VOICE_NONE;
  still_clear();
  arcade_clear();
  face_light = 0;
  cold = 0;
}

/* The cold of an icicle leaves him only slowly, and as long as it is there his steps are
 * short. */
void choir_steer(void){
  if (!cold) return;
  cold--;
  wick.slow = num_max(wick.slow, 20 + cold / 4);
  if (cold % 8 == 0) spark_add(SPARK_FLAKE, wick.x + num_spread(1500), wick.y + num_spread(900), 0, -40, 30, skin_tone[SKIN_ICE], 1);
}

/* What one note would do to somebody who is at a place in so many ticks. */
static int note_danger(struct Note* n, int x, int y, int ticks){
  int px = n->x + n->vx * ticks;
  int py = n->y + n->vy * ticks;
  int r = 1500;
  if (n->way == NOTE_AIMS || n->way == NOTE_BEAM){
    if (n->age < BEAM_LOCKS || n->way == NOTE_BEAM) return 0;
    int comes = BEAM_COMES - n->age;
    return ticks >= comes - 2 && ticks < comes + 4 && off_beam(n, x, y) < 2300 ? n->points : 0;
  }
  if (n->way == NOTE_SWELLS){
    /* A ring of 58 cells. */
    int gone = ticks - n->life;
    int far = num_length(num_clamp(x - n->x, -90000, 90000), num_clamp(y - n->y, -90000, 90000));
    return gone > -4 && gone < 24 && far < 62 << 8 && num_abs(far - gone * 700) < 2600 ? 13 : 0;
  }
  if (n->way == NOTE_HANGS){
    int gone = num_max(ticks - n->life, 0);
    py = n->y + gone * 120 + gone * gone * 15;
  } else if (n->way == NOTE_DROPS){
    py += ticks * ticks * 15;
    if (n->hue == HUE_STRONTIUM) r = 2200;               /* it burns there afterwards */
  }
  else if (n->way == NOTE_BURNS) r = 2200;
  else if (n->way == NOTE_CREEPS){
    int runs = n->hue == HUE_SULPHUR ? ticks - num_max(CREEP_WAKES - n->age, 0) : ticks;
    if (runs < 0) return 0;
    r = 1700;
    /* It goes up and down whatever stands in its way: close to it that is all one can say. */
    if (ticks < 9 && num_abs(n->x - x) < 3000 && num_abs(n->y - y) < 3600) return n->points;
    px = n->x + n->a * 460 * runs;
    py = n->y;
  }
  return num_abs(px - x) < r && num_abs(py - y) < r ? n->points : 0;
}

int choir_danger(int x, int y, int ticks){
  int points = arcade_danger(x, y, ticks);
  for (int i = 0; i < NOTES; i++) if (notes[i].way && (notes[i].way == NOTE_BURNS || foes_sees(notes[i].number, notes[i].flown + notes[i].age))) points += note_danger(&notes[i], x, y, ticks);
  for (int i = 0; i < 2; i++){
    struct Hand* h = &hands[i];
    if (!face_light || h->state != HAND_HITS || !foes_sees(h->number, h->timer) || ticks < HAND_FALLS - h->timer - 3 || ticks > HAND_FALLS - h->timer + 3) continue;
    if (num_abs(x - palm_x(h)) < (HAND_WIDE + 6) << 8 && num_abs(y - h->y) < (HAND_WIDE + 6) << 8) points += 15;
  }
  return points;
}

#define CRYSTAL_READ 20              /* ticks of a breath after which somebody can know which salt hangs above that head */
int choir_yields(int early){
  int best = -1;
  if (face_light){
    int i = eye_hue[1] == saved.hue;
    return eye_hue[is_whole(i) ? i : !i];
  }
  for (int i = 0; i < VOICES; i++){
    struct Voice* v = &voices[i];
    if (v->state != VOICE_SINGS && (!early || v->state != VOICE_BREATHES || v->timer < CRYSTAL_READ)) continue;
    if (best < 0 || v->life < voices[best].life) best = i;
  }
  return best < 0 ? -1 : voices[best].hue;
}

/* Look for the novice on the map, and tell the statues where the Choir's hall is. */
void choir_enter(void){
  novice_thing = -1;
  for (int i = 0; i < land->things; i++) if (thing_same(land->thing[i].word, "novice")){
    novice_thing = i;
    novice_id = land->thing[i].value;
  } else if (thing_same(land->thing[i].word, "choir")) still_enter(land->thing[i].x, land_floor(land->thing[i].x, land->thing[i].y), voice_waits, part_halo);
}

/* Notes and voices move here and not with the beasts: the novice still falls when its
 * beast is gone already. And from then on the door knows that it is silent. */
void choir_tick(void){
  if (heard) heard--;
  if (novice_thing >= 0 && game_done(novice_thing)) thing_send(novice_id, 1);
  for (int i = 0; i < NOTES; i++) if (notes[i].way) tick_note(&notes[i]);
  for (int i = 0; i < VOICES; i++) tick_voice(&voices[i]);
  arcade_tick();
  still_tick();
}

void choir_draw(void){
  /* The novice is drawn here, so that it can still be seen when it falls. */
  draw_voice(&voices[NOVICE]);
  ground_lit = 0;
  for (int i = 0; i < NOTES; i++) if (notes[i].way) draw_note(&notes[i]);
  arcade_draw();
}
