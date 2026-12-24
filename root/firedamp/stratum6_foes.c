/* The creatures of the Salt Cathedral: singers, whose song runs outwards in rings, and
 * the cantors among them, salt crabs, prism spiders and censers; stratum6.h. The Choir
 * and its novice are in stratum6_choir.c. Main process. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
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
#include "land.h"
#include "stratum6.h"

/* Moves of the painted creatures. */
static int singer_waits;
static int singer_sings;
static int singer_hurt;
static int prism_walks;
static int prism_turns;
static int salter_walks;
static int salter_snaps;
static int part_censer;               /* a part, not a move: it swings by itself */

/* ---- Sound that can be seen ---- */

#define RINGS 12
#define WAYS 64
#define RING_WAY (TURN / WAYS)       /* an angle's worth of one direction */
/* A ring runs outwards from where somebody sings. It is felt for in 64 directions,
 * and goes on in each until something firm stops it there: behind a pillar there
 * is a gap in it. */
struct Ring {
  int x;                             /* 1/256 cells */
  int y;
  int r;                             /* how far it has come, 1/256 cells */
  int reach;                         /* and how far it goes; 0: a free place */
  int speed;
  int hue;
  int points;
  int force;                         /* breaks what is not harder (edit.h), 0 for nothing */
  int open[2];                       /* a bit for each direction in which it still runs */
  int number;                        /* see foes_sees */
  int age;
};
static struct Ring rings[RINGS];

/* A nova answers: for a moment no song gets into it. */
#define ANSWER_REACH 76              /* cells */
#define ANSWER_TICKS 16
static int answer_x;
static int answer_y;
static int answer_time;

#define IS_OPEN(r, i) ((r)->open[((i) & (WAYS - 1)) >> 5] >> ((i) & 31) & 1)

/* It runs no further in this direction. */
static void shut(struct Ring* r, int i){ r->open[(i & (WAYS - 1)) >> 5] &= ~(1 << (i & 31)); }

int foes_note(int hue){
  /* Seven notes that climb with the rainbow, and a deep one for plain fire. The voice
   * was recorded on A; these are the white keys from there to the next G, which the
   * music of the Cathedral and the song of the Choir are made of as well. */
  static int note[9] = {128, 304, 256, 287, 456, 342, 384, 406, 192};
  return note[num_clamp(hue, 0, 8)];
}

int foes_rainbow(int i){
  static int hues[7] = {HUE_STRONTIUM, HUE_SODIUM, HUE_COPPER, HUE_MAGNESIUM, HUE_CRYOLITE, HUE_SULPHUR, HUE_POTASSIUM};
  return hues[num_clamp(i, 0, 6)];
}

int foes_answered(int x, int y){
  if (!answer_time || num_abs(x - answer_x) > ANSWER_REACH << 8 || num_abs(y - answer_y) > ANSWER_REACH << 8) return 0;
  return num_length(x - answer_x, y - answer_y) < ANSWER_REACH << 8;
}

void foes_ring(int x, int y, int from, int reach, int speed, int hue, int points, int force){
  int at = 0;
  for (int i = 0; i < RINGS; i++){
    if (!rings[i].reach){
      at = i;
      break;
    }
    if (rings[i].r > rings[at].r) at = i;
  }
  struct Ring* r = &rings[at];
  r->x = x;
  r->y = y;
  r->r = from << 8;
  r->reach = reach << 8;
  r->speed = speed;
  r->hue = hue;
  r->points = points;
  r->force = force;
  r->open[0] = -1;
  r->open[1] = -1;
  r->number = foes_number();
  r->age = 0;
}

/* Whoever has just been hurt by a song of the Choir, and sees a crystal that would have stopped it, is told so; but not
 * before he has lost to it twice (game_teach). */
static void tell_cover(void){
  static int told;
  int x;
  int y;
  if (told || play.died || thing_boss < 0) return;
  for (int i = 0; ; i++){
    int whole = salt_spire(i, &x, &y);
    if (whole < 0) return;
    if (!whole || !game_near(x, y, 0)) continue;
    told = game_teach("Behind a crystal no song reaches you. One that begins to shine will burst. What lies about in heaps is only salt.");
    return;
  }
}

/* It meets Wick. Who is quicker than the song goes through it, and tears it. */
static void meet_wick(struct Ring* r){
  int dx = wick.x - r->x;
  int dy = wick.y - r->y;
  int most = r->r + 1200;
  if (num_abs(dx) > most || num_abs(dy) > most) return;
  int off = num_length(dx, dy) - r->r;
  if (num_abs(off) > 700 + r->speed / 2) return;
  int i = num_angle(dx, dy) / RING_WAY;
  if (!IS_OPEN(r, i) || !IS_OPEN(r, i + 1)) return;
  if (wick.dash){
    for (int k = -1; k < 3; k++) shut(r, i + k);
    spark_fire(SPARK_GLINT, wick.x, wick.y, 10, 700, 0, 0, r->hue);
    sound_play(SFX_CHOIR, 90, foes_note(r->hue) * 2);
    return;
  }
  if (!flame_hurt(r->points, r->x, r->y)) return;
  foes_wound(r->x, r->y, r->hue);
  for (int k = -2; k < 4; k++) shut(r, i + k);
  tell_cover();
}

#define BITE_SIDE 6                  /* cells into the walls of an arena, and up to 6 more, */
#define BITE_UP 14                   /* and into its ceiling, and up to 4 more */
/* A song tears at the hall in which it is sung, but not through its walls, however often
 * somebody comes back to hear it. */
static int may_bite(int x, int y){
  int out = num_max(play.arena[0] - x, x - play.arena[2]);
  return out < BITE_SIDE + num_random(6) && play.arena[1] - y < BITE_UP + num_random(4);
}

/* One tick of a ring. Where it meets something firm it ends, takes a bite of it if it has
 * the force, and shoves loose salt aside; and it ends where it has been answered. */
static void tick_ring(struct Ring* r){
  r->age++;
  r->r += r->speed;
  if (r->r > r->reach){
    r->reach = 0;
    return;
  }
  meet_wick(r);
  int left = 0;
  for (int i = 0; i < WAYS; i++){
    if (!IS_OPEN(r, i)) continue;
    int x = r->x + (num_cos(i * RING_WAY) * (r->r >> 2) >> 10);
    int y = r->y + (num_sin(i * RING_WAY) * (r->r >> 2) >> 10);
    int mat = CELL_MAT(world_at(x >> 8, y >> 8));
    if (IS_FIRM(mat)){
      shut(r, i);
      if (r->force && edit_hard[mat] <= r->force && may_bite(x >> 8, y >> 8)){
        /* Somewhere on its part of the ring, so that a wall does not get teeth. */
        int a = i * RING_WAY + num_spread(RING_WAY / 2);
        int bite_x = r->x + (num_cos(a) * (r->r >> 2) >> 10);
        int bite_y = r->y + (num_sin(a) * (r->r >> 2) >> 10);
        scene_edit(EDIT_BLAST, bite_x >> 8, bite_y >> 8, 3 + num_random(5), r->force, r->hue);
      } else if (r->force && mat == SALT) scene_edit(EDIT_SWEEP, x >> 8, y >> 8, 6, num_cos(i * RING_WAY) >> 9, -2);
      if (i & 1) spark_add(SPARK_GLINT, x, y, 0, -40, 14, fire_tone(r->hue, 5), 1 + SPARK_ADD);
      continue;
    }
    if (foes_answered(x, y)){
      shut(r, i);
      spark_fire(SPARK_SPARK, x, y, 1, 500, 0, 0, r->hue);
      continue;
    }
    left++;
  }
  if (!left) r->reach = 0;
}

#define BAND_FROM 96                 /* cells to go until it meets Wick: from here on it grows together, */
#define BAND_SIDE 44                 /* so far to either side of the place where it will */
#define PER_CELL 163                 /* TURN / (2 * pi): the angle that is one cell wide, times the radius in cells */
/* Where a ring is about to meet Wick, and shortly after, its beads close to a band without a gap: here it hurts. */
static void draw_band(struct Ring* r){
  int cells = num_max(r->r >> 8, 1);
  int dx = wick.x - r->x;
  int dy = wick.y - r->y;
  int off = num_length(num_clamp(dx, -90000, 90000), num_clamp(dy, -90000, 90000)) - r->r >> 8;
  if (off < -12 || off > BAND_FROM) return;
  int a = num_angle(dx, dy);
  int near = off < 0 ? 4 : 4 - off * 4 / BAND_FROM;
  for (int k = -BAND_SIDE; k <= BAND_SIDE; k += 2){
    int at = a + k * PER_CELL / cells;
    if (!IS_OPEN(r, at / RING_WAY)) continue;
    int c = num_cos(at);
    int s = num_sin(at);
    int fades = num_abs(k) * 4 / BAND_SIDE;
    if (fades > near) continue;
    /* Its hue on both sides and white within, so that it can be seen in front of light and dark. */
    scene_speck(r->x + (c * (r->r - 700 >> 2) >> 10), r->y + (s * (r->r - 700 >> 2) >> 10), 3, fire_tone(r->hue, 2));
    scene_speck(r->x + (c * (r->r + 500 >> 2) >> 10), r->y + (s * (r->r + 500 >> 2) >> 10), 3, fire_tone(r->hue, 1));
    scene_speck(r->x + (c * (r->r >> 2) >> 10), r->y + (s * (r->r >> 2) >> 10), 2, fire_tone(r->hue, 3 + near - fades));
  }
}

#define WOUND_TICKS 18
/* What has hurt him last, in the hue that it had: it flares up once more where it met him. */
struct Wound {
  int time;                          /* ticks left */
  int hue;
};
static struct Wound wound;

void foes_wound(int x, int y, int hue){
  int dx = num_clamp(wick.x - x, -30000, 30000);
  int dy = num_clamp(wick.y - y, -30000, 30000);
  int l = num_length(dx, dy) + 1;
  wound.time = WOUND_TICKS;
  wound.hue = hue;
  /* Its light goes on in the direction in which it came. */
  for (int i = 0; i < 3; i++) spark_fire(SPARK_GLINT, wick.x, wick.y, 7, 500, dx * (400 + i * 400) / l, dy * (400 + i * 400) / l, hue);
}

/* A circle in the hue that hurt him opens around him. */
static void draw_wound(void){
  int r = 6 + (WOUND_TICKS - wound.time) * 5 / 3;
  if (!wound.time) return;
  for (int i = 0; i < 24; i++){
    int a = i * TURN / 24;
    scene_speck(wick.x + (num_cos(a) * r >> 4), wick.y + (num_sin(a) * r >> 4), wound.time > 9 ? 3 : 2, fire_tone(wound.hue, 2 + wound.time / 4));
  }
}

/* Beads of light on a thread, bright where the song is loudest; they wander along
 * it, and are further apart the further it has gone. */
static void draw_ring(struct Ring* r){
  int cells = r->r >> 8;
  int beads = num_clamp(cells / 34 + 1, 1, 4);
  int fades = num_clamp((r->reach - r->r) / (r->speed * 3), 0, 4);       /* the last ticks */
  int shift = play.time * 3 % RING_WAY;
  for (int i = 0; i < WAYS; i++){
    if (!IS_OPEN(r, i) || !IS_OPEN(r, i + 1)) continue;
    int c = num_cos(i * RING_WAY);
    int s = num_sin(i * RING_WAY);
    if (!game_near(r->x + (c * (r->r >> 2) >> 10), r->y + (s * (r->r >> 2) >> 10), 16)) continue;
    for (int k = 0; k < beads; k++){
      int a = i * RING_WAY + (k * RING_WAY + shift) / beads;
      c = num_cos(a);
      s = num_sin(a);
      int big = (i * beads + k) % 3 == 0;
      scene_speck(r->x + (c * (r->r >> 2) >> 10), r->y + (s * (r->r >> 2) >> 10), big && fades > 1 ? 3 : 2, fire_tone(r->hue, big ? 1 + fades / 2 : 2 + fades));
      if (big){
        scene_speck(r->x + (c * (r->r >> 2) >> 10), r->y + (s * (r->r >> 2) >> 10), 1, fire_tone(r->hue, 7));
        continue;
      }
      int in = r->r - 1300;
      scene_speck(r->x + (c * (in >> 2) >> 10), r->y + (s * (in >> 2) >> 10), 257, fire_tone(r->hue, 1 + fades / 2));
    }
  }
}

/* ---- Where they can be hit ---- */

#define BODY_FAR 48                  /* cells from the middle of a body: all of it is closer */
/* Much more of them is painted than their radius covers, so their bodies are circles, each of
 * them three numbers in cells: how far ahead of the middle, how far above it, how wide
 * around. Up is where nx, ny point to. Returns 0 if a circle touches none of them. */
static int in_body(struct Beast* b, signed char* body, int circles, int x, int y, int r){
  int dx = x - b->x;
  int dy = y - b->y;
  int most = r + (BODY_FAR << 8);
  if (num_abs(dx) > most || num_abs(dy) > most) return 0;
  int ahead = (b->nx * dy - b->ny * dx >> 8) * b->facing;
  int up = b->nx * dx + b->ny * dy >> 8;
  for (int i = 0; i < circles; i++){
    int all = r + body[i * 3 + 2] * 256;
    int out = num_abs(ahead - body[i * 3] * 256);
    int over = num_abs(up - body[i * 3 + 1] * 256);
    if (out < all && over < all && num_length(out, over) < all) return i + 1;
  }
  return 0;
}

/* ---- Singer: a face over a robe that touches nothing ---- */

#define SINGER_WAITS 0
#define SINGER_SINGS 1
#define SINGER_HURT 2
#define MOUTH_OPENS 29               /* ticks of its song */
#define MOUTH_SHUTS 88
#define RINGS_APART 24               /* from its first ring to the second */
#define RING_REACH 150               /* cells: so far they go, */
#define RING_FAR 200                 /* and those of whoever asks for more, so that no song is in vain */
#define RING_LOW 290                 /* 1/256 cells a tick: the first ring of a twin, */
#define RING_HIGH 470                /* and the second */
#define SONG_BREAKS 34               /* points it takes with its mouth open before its voice does */
#define SILENT 70                    /* ticks from its song to the next, and up to 60 more, */
#define NEXT 46                      /* and from the song of one to that of another; */
#define SILENT_ASKS 40               /* both for those who ask for more */
#define NEXT_ASKS 34
static int last_song;                /* so that they answer each other */

/* The hue of its song: as the map has it in e, or else one that comes from its place. */
static int singer_hue(struct Beast* b){ return b->e ? b->e & 7 : 1 + (b->home_x >> 12) % 7; }

#define SINGER_WIDE 36               /* cells from its middle to the tips of its arms, */
#define SINGER_UP 31                 /* to the top of its hood, */
#define SINGER_DOWN 40               /* and to the end of its robe */

static struct Kind* cantor;

/* Does it ask him for more? Those do who have come for him behind bars, where a fight may (game_bites). */
static int asks(struct Beast* b){ return b->hunts && game_bites(); }

static int singer_touches(struct Beast* b, int x, int y, int r);
static int cantor_second(struct Beast* b);
/* Does it float about and sing as this kind does? Cantors are singers as well. */
static int is_singer(struct Beast* b){ return b->kind && b->kind->touches == singer_touches; }

#define SIGN_ROOM 96                 /* cells from the upper edge of the picture to the middle of a cantor: the salt above it is
                                      * in sight then, and below what is written at the top */
#define SINGS_HIGH 240               /* ticks for which it tries to come down from above that before it sings there */
/* Would the salt that he has to see be lost to him if it went any higher? */
static int is_high(struct Beast* b){ return b->kind == cantor && b->sees && b->y < scene->view.y + SIGN_ROOM << 8; }

/* Which way it has to go so that it is not where somebody else is, for there is much more
 * of it than can be hit: across and down get -1, 0 or 1. The shorter way out counts, but
 * not one into a wall or out of the picture. What hangs on a chain comes back again and
 * again: from that it does not flee. */
static void crowded(struct Beast* b, int* across, int* down){
  int high = is_high(b);
  *across = 0;
  *down = 0;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (o == b || !o->kind || (o->kind->flags & (KIND_CALM | KIND_FIRM)) || ((o->kind->flags & KIND_HIDDEN) && !o->shown)) continue;
    int same = is_singer(o);
    int half = o->kind->radius >> 7;                       /* of anybody else: twice what can be hit */
    int dx = (o->x >> 8) - (b->x >> 8);
    int dy = (o->y >> 8) - (b->y >> 8);
    int way = dx > 0 || (dx == 0 && o > b) ? -1 : 1;
    int beside = SINGER_WIDE + (same ? SINGER_WIDE : half) - num_abs(dx);
    int over = SINGER_DOWN + (same ? SINGER_UP : half) - dy;
    int under = SINGER_UP + (same ? SINGER_DOWN : half) + dy;
    if (beside <= 0 || over <= 0 || under <= 0) continue;
    int up = !same || over <= under;
    if ((num_min(over, under) < beside && !(up && high)) || grip_firm(b->x + way * (SINGER_WIDE << 8), b->y)) *down = up ? -1 : 1;
    else *across = way;
  }
}

/* How many singers have their place at Wick's side before this one. */
static int rank(struct Beast* b){
  int n = 0;
  for (struct Beast* o = beasts; o < b; o++) if (is_singer(o) && o->sees && !o->f) n++;
  return n;
}

#define ASIDE 220                    /* how fast it gets out of somebody's way */

/* It floats about its place, and near Wick once it has seen him. One with f does not
 * care for him: it stays where it is, and sings whether he is there or not. */
static void singer_drift(struct Beast* b, int fast){
  int gx = b->home_x + num_sin(b->age * 3) * 2;
  int gy = b->home_y + num_sin(b->age * 5 + 200);
  int across;
  int down;
  if (b->sees && !b->f){
    /* It would like to be a little above him and not too near, the first on one side, the
     * second on the other, the third behind the first. */
    int n = rank(b);
    gx = wick.x + (n & 1 ? 1 : -1) * (84 + n / 2 * (SINGER_WIDE * 2 + 4) << 8);
    gy = wick.y - (40 << 8) + num_sin(b->age * 5);
  }
  crowded(b, &across, &down);
  if (is_high(b)) down = 1;
  /* Its robe is long. */
  if (grip_firm(b->x, b->y + (SINGER_DOWN + 2 << 8))){
    gy = num_min(gy, b->y - 5000);
    down = num_min(down, 0);
  }
  int dx = num_clamp(gx - b->x, -20000, 20000);
  int dy = num_clamp(gy - b->y, -20000, 20000);
  beast_fly(b, across ? across * ASIDE : num_clamp(dx / 40, -fast, fast), down ? down * ASIDE : num_clamp(dy / 40, -fast, fast), 9, 2200);
}

/* It drifts, stands still to draw breath, and sings two rings; or is silent for a while
 * because its voice has broken. */
static void singer_think(struct Beast* b){
  if (num_abs(wick.x - b->x) > 1500) b->facing = wick.x < b->x ? -1 : 1;
  /* It hangs upright, whatever it has been thrown against. */
  b->nx = 0;
  b->ny = -256;
  beast_strike(b->x, b->y, b->kind->radius, b->kind->touch);
  if (b->state == SINGER_WAITS){
    singer_drift(b, 150);
    int soon = asks(b);
    int ready = b->timer > (soon ? SILENT_ASKS + b->a / 2 : SILENT + b->a) && play.time - last_song > (soon ? NEXT_ASKS : NEXT);
    if (ready && (b->f || (b->sees && b->far < 170)) && (!is_high(b) || b->timer > SINGS_HIGH)){
      last_song = play.time;
      b->a = num_random(60);
      b->c = 0;
      sound_play(SFX_CHOIR, game_near(b->x, b->y, 0) ? 110 : 40, foes_note(singer_hue(b)) / 2);
      beast_go(b, SINGER_SINGS);
    }
  } else if (b->state == SINGER_SINGS){
    int hue = singer_hue(b);
    beast_fly(b, 0, 0, 14, 3400);
    if (b->timer < MOUTH_OPENS && b->timer > 6){
      /* It draws breath: everything near its mouth goes there. */
      int a = num_random(TURN);
      int x = b->x + (num_cos(a) * 26 >> 4);
      int y = b->y - 4000 + (num_sin(a) * 26 >> 4);
      spark_add(SPARK_GLINT, x, y, (b->x - x) / 16, (b->y - 4000 - y) / 16, 16, fire_tone(hue, 5), 1 + SPARK_ADD);
    }
    if (b->timer == MOUTH_OPENS) sound_play(SFX_CHOIR, game_near(b->x, b->y, 20) ? 230 : 70, foes_note(hue));
    if (b->timer == MOUTH_OPENS + 1 || b->timer == MOUTH_OPENS + 1 + RINGS_APART){
      int late = b->timer > MOUTH_OPENS + 1;
      int second = cantor_second(b);
      /* The two voices of a twin: the high one overtakes the low one, and close to him they are one. */
      foes_ring(b->x, b->y - 3000, 15, asks(b) ? RING_FAR : RING_REACH, !second ? 360 : late ? RING_HIGH : RING_LOW, second && late ? second : hue, 10, 0);
    }
    if (act_over(singer_sings, b->timer)) beast_go(b, SINGER_WAITS);
  } else {
    beast_fly(b, 0, 60, 12, 3400);
    if (act_over(singer_hurt, b->timer)) beast_go(b, SINGER_WAITS);
  }
}

/* Head, chest, shoulders and robe. */
static int singer_touches(struct Beast* b, int x, int y, int r){
  static signed char body[18] = {0, 18, 11,   0, 2, 15,   12, 1, 8,   -12, 1, 8,   0, -15, 11,   0, -27, 6};
  return in_body(b, body, 6, x, y, r);
}

/* Its voice breaks, and for a while it is silent. */
static void singer_breaks(struct Beast* b){
  sound_play(SFX_GLASS, 150, 330);
  sound_play(SFX_CHOIR, 160, foes_note(singer_hue(b)) * 3 / 4);
  spark_burst(SPARK_FLAKE, b->x, b->y - 3000, 14, 700, 0, -100, 40, skin_tone[SKIN_SALT], 1);
  b->a = 60;
  beast_go(b, SINGER_HURT);
}

/* With its mouth open it can be hurt from inside, by whatever hits its head or bursts close
 * to it, but not through its robe. */
static int singer_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state != SINGER_SINGS || b->timer < MOUTH_OPENS || b->timer > MOUTH_SHUTS || singer_touches(b, x, y, 1000) > 1) return points;
  points *= 2;
  b->c += points;
  if (points > 4){
    /* So that nobody has to guess whether that did more than usual. */
    spark_burst(SPARK_FLAKE, b->x, b->y - 4000, 7, 620, 0, -80, 34, skin_tone[SKIN_SALT + 1], 1);
    spark_fire(SPARK_GLINT, b->x, b->y - 4000, 9, 900, 0, 0, singer_hue(b));
    sound_play(SFX_GLASS, 90, 460);
  }
  if (b->c > SONG_BREAKS) singer_breaks(b);
  return points;
}

void foes_shatter(int x, int y, int count, int speed, int salt){
  for (int i = 0; i < count; i++){
    int a = num_random(TURN);
    int v = num_random(speed) + 100;
    spark_carry(x + num_spread(2200), y + num_spread(3000), num_cos(a) * v >> 12, (num_sin(a) * v >> 12) - 300, CELL(SALT, COL_SALT + (i & 3)));
  }
  spark_burst(SPARK_FLAKE, x, y, count / 2, speed / 2, 0, -60, 70, skin_tone[SKIN_SALT + salt], 2);
  sound_play(SFX_GLASS, 220, 256);
}

/* It comes apart, its last note sinks, and some of his flame that it has drunk is free. */
static void singer_dies(struct Beast* b){
  int hue = singer_hue(b);
  mote_add(MOTE_FLAME, b->x, b->y, asks(b) ? 1 : b->kind == cantor ? 3 : 2);
  foes_shatter(b->x, b->y, 26, 900, 1);
  for (int i = 0; i < 14; i++) spark_add(SPARK_FLAKE, b->x + num_spread(4000), b->y + num_random(9000), num_spread(120), -60 - num_random(200), 90 + num_random(60), skin_tone[SKIN_SALT + 1 + (i & 1)], 2);
  spark_fire(SPARK_GLINT, b->x, b->y - 3000, 16, 800, 0, 0, hue);
  sound_play(SFX_CHOIR, 230, foes_note(hue) / 2);
}

/* The painted figure, which leans into its flight, and the light of its mouth. */
static void singer_draw(struct Beast* b){
  int hue = singer_hue(b);
  int move = b->state == SINGER_SINGS ? singer_sings : b->state == SINGER_HURT ? singer_hurt : singer_waits;
  int time = b->state == SINGER_WAITS ? b->age : b->timer;
  int lean = num_clamp(b->vx / 8, -24, 24);
  skin_open();
  act_draw(move, time, b->x, b->y - 2400, lean, b->facing < 0, 256);
  skin_close(b->flash);
  if (b->state == SINGER_SINGS && b->timer >= MOUTH_OPENS && b->timer < MOUTH_SHUTS) fire_lamp(b->x, b->y - 4200, 26, hue, 1100);
  else fire_lamp(b->x, b->y - 3000, 11, hue, 300);
}

#define SHINES_NEAR 700              /* 1/256 cells: it has not flown further since the last picture */
int foes_shines(int x, int y){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (is_singer(b) && num_abs(x - b->x) < SHINES_NEAR && (num_abs(y - b->y + 4200) < SHINES_NEAR || num_abs(y - b->y + 3000) < SHINES_NEAR)) return 1;
  }
  return 0;
}

/* ---- Cantor: a singer that yields to one salt only, as the voices of the Choir do ---- */

#define CANTOR_SIGN 47               /* cells from its middle up to that salt */
#define SIGN_TOP 44                  /* and from the upper edge of the picture down to it at the least */
#define CANTOR_HEAD 19               /* and to its head */
#define CANTOR_RAYS 12               /* of the wheel behind that */
#define CANTOR_REFUSES 24            /* ticks for which the salt shakes after a hit with another, */
#define CANTOR_RETURNS 45            /* and from one that comes back to him to the next */
#define TINT_GENTLE 8                /* its robe has this part of the colour of its fire, and no channel changes by more */
#define TINT_LIMIT 70                /* than this, see TINT_MOST in fire.c */

/* The last number of its wave on the map is the hue of its salt. Something can be added to that for those who ask for more
 * (see asks): 8 times a second hue, which makes a twin of it, or 64 for one that turns. And all of those spit once in every
 * song, in the way of their hue as the voices of the Choir do.
 *
 * A twin has two salts. Fire of one hue sets that salt alight for a while, and only while it burns does fire of the other
 * hue hurt the twin: whoever knows it burns one, then the other, or has an echo that does its part.
 *
 * The salt of one that turns moves on by one in the row in which Wick carries his: after each of its songs, and whenever a
 * third of its life is gone.
 *
 * Its b holds what that takes, from the lowest bit on: the second hue (3 bits, 0 for none), whether it turns (1), the counts
 * of ticks below (8 each), how many thirds are left after this one (2), and which salt of a twin it spits next (1). */
#define MORE_TWIN 3                  /* as a shift */
#define MORE_TURNS 64
#define KEEPS_TURNS 8
#define SPITS_AT 80                  /* ticks of its song: after both rings, and before the mouth shuts */
#define CANTOR_MOUTH 4200            /* 1/256 cells above its middle */
#define COUNT_FIRST 0                /* the first salt of a twin still burns, */
#define COUNT_SECOND 1               /* the second one, */
#define COUNT_TURN 2                 /* or a salt is on its way */
#define COUNT_SHIFT(i) (4 + (i) * 8)
#define THIRDS_SHIFT 28
#define KEEPS_OTHER (1 << 30)
#define TWIN_BURNS 140               /* ticks */
#define TWIN_LIFE 240                /* what others of them have is in foes_init */
#define TURNS_LIFE 180
#define TWIN_ASIDE 2600              /* 1/256 cells from the middle to each of its salts */
#define ALIGHT_RAYS 14
#define TURN_TICKS 36
#define TURN_STEP 170                /* 1/256 cells that a salt moves in a tick of that */
#define THIRDS 3

/* The ticks that are left of one of its counts, and to set them. */
static int cantor_count(struct Beast* b, int i){ return b->b >> COUNT_SHIFT(i) & 255; }
static void cantor_sets(struct Beast* b, int i, int ticks){ b->b = (b->b & ~(255 << COUNT_SHIFT(i))) | ticks << COUNT_SHIFT(i); }

/* The second hue of a twin; 0 for everybody else who sings. */
static int cantor_second(struct Beast* b){ return b->kind == cantor ? b->b & 7 : 0; }

/* A hue, or if Wick has come without that salt the next one that he has. */
static int cantor_salt(int hue){
  for (int i = 1; i < HUES && !(saved.salts >> hue & 1); i++) hue = hue % 7 + 1;
  return hue;
}

/* What the map says of it holds from its first tick on. */
static void cantor_begins(struct Beast* b){
  int more = b->thing >= 0 ? land->thing[b->thing].more : HUE_COPPER;
  int second = more >> MORE_TWIN & 7;
  b->e = cantor_salt(more & 7);
  b->b = 0;
  if (!asks(b)) return;
  if (second){
    second = cantor_salt(second);
    if (second == b->e) second = cantor_salt(second % 7 + 1);
    if (second != b->e) b->b = second;
  }
  if (more & MORE_TURNS) b->b = KEEPS_TURNS | THIRDS - 1 << THIRDS_SHIFT;
  if (b->b) b->most = b->b & KEEPS_TURNS ? TURNS_LIFE : TWIN_LIFE;
  if (b->b) b->life = b->most;
}

/* The next salt is on its way, and until it is there nothing hurts it. */
static void cantor_turns(struct Beast* b){
  if (cantor_count(b, COUNT_TURN)) return;
  cantor_sets(b, COUNT_TURN, TURN_TICKS);
  sound_play(SFX_GLASS, 130, 380);
}

/* How many thirds of its life are left whole after the one that it is losing now. */
static int thirds_left(struct Beast* b){ return num_max(b->life - 1, 0) / (b->most / THIRDS); }

/* One of them that turns: is it time? */
static void cantor_wheels(struct Beast* b, int sang){
  int left = thirds_left(b);
  int thirds = b->b >> THIRDS_SHIFT & 3;
  if (left < thirds){
    b->b -= thirds - left << THIRDS_SHIFT;
    if (b->state == SINGER_SINGS) singer_breaks(b);
  }
  if (left < thirds || (sang && b->state != SINGER_SINGS)) cantor_turns(b);
  if (cantor_count(b, COUNT_TURN) == TURN_TICKS / 2){
    b->e = cantor_salt(b->e % 7 + 1);
    sound_play(SFX_CHOIR, 130, foes_note(b->e));
  }
}

/* The hue of what it spits next: a twin's two take turns, song by song. */
static int cantor_spits(struct Beast* b){
  int second = cantor_second(b);
  return second && b->b & KEEPS_OTHER ? second : b->e;
}

/* The ticks until then, as long as that is to be seen; or 0. */
static int cantor_gathers(struct Beast* b){
  int left = SPITS_AT - b->timer;
  return asks(b) && b->state == SINGER_SINGS && left > 0 && left <= CHOIR_GATHERS ? left : 0;
}

/* A tick of a cantor: that of any singer, what it spits after its rings, and the turning of its salts. */
static void cantor_think(struct Beast* b){
  int sang = b->state == SINGER_SINGS;
  if (!b->e) cantor_begins(b);
  if (b->d) b->d--;
  for (int i = COUNT_FIRST; i <= COUNT_TURN; i++) if (cantor_count(b, i)) cantor_sets(b, i, cantor_count(b, i) - 1);
  singer_think(b);
  if (cantor_gathers(b) == CHOIR_GATHERS) choir_gathers(cantor_spits(b));
  if (asks(b) && b->state == SINGER_SINGS && b->timer == SPITS_AT){
    choir_spits(cantor_spits(b), b->x, b->y - CANTOR_MOUTH);
    b->b ^= KEEPS_OTHER;
  }
  if (b->b & KEEPS_TURNS) cantor_wheels(b, sang);
}

/* What is frozen does nothing, but the next salt has to come when a third of its life is gone: then the ice bursts. */
static void cantor_thaws(void){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* b = &beasts[i];
    if (b->kind != cantor || !(b->b & KEEPS_TURNS) || b->chill < CHILL_FROZEN || thirds_left(b) >= (b->b >> THIRDS_SHIFT & 3)) continue;
    b->chill = 0;
    spark_burst(SPARK_SPARK, b->x, b->y, 16, 900, 0, 0, 30, skin_tone[SKIN_ICE], 1);
    sound_play(SFX_GLASS, 230, 256);
  }
}

int foes_yields(struct Beast* b){
  int second = cantor_second(b);
  if (b->kind != cantor) return -1;
  if (!second) return b->e;
  /* One after the other: with the fire that he has, as long as the other salt burns. */
  int has = saved.hue == second;
  int burns = cantor_count(b, has);
  int other = cantor_count(b, !has);
  return burns && !other ? (has ? b->e : second) : has ? second : b->e;
}

/* Fire of one of its two hues meets a twin. Returns how much of it hurts. */
static int twin_struck(struct Beast* b, int which, int points, int hue){
  int x = b->x + (which ? TWIN_ASIDE : -TWIN_ASIDE);
  int y = b->y - (CANTOR_SIGN << 8);
  int burnt = cantor_count(b, which);
  cantor_sets(b, which, TWIN_BURNS);
  if (!burnt){
    spark_fire(SPARK_SPARK, x, y, 14, 800, 0, -100, hue);
    sound_play(SFX_CHOIR, 170, foes_note(hue));
    sound_play(SFX_WHOOSH, 120, 340);
  }
  if (cantor_count(b, !which)) return points * 2;
  /* This one burns already: it is the other that is wanted, and that shakes. */
  if (burnt && points > 3 && !b->d) b->d = CANTOR_RETURNS;
  return 0;
}

/* Its own salt does it double harm, and twice as much again with its mouth open; what is no fire does what it does to
 * anybody; and all other fire is given back. d: ticks until it can do that again. */
static int cantor_struck(struct Beast* b, int points, int hue, int x, int y){
  int second = cantor_second(b);
  if (hue >= HUES || points >= 1000) return singer_struck(b, points, hue, x, y);
  if (second && (hue == b->e || hue == second)){
    points = twin_struck(b, hue == second, points, hue);
    return points ? singer_struck(b, points, hue, x, y) : 0;
  }
  if (cantor_count(b, COUNT_TURN) || (b->b & KEEPS_TURNS && thirds_left(b) < (b->b >> THIRDS_SHIFT & 3))) return 0;
  if (hue == b->e){
    points = singer_struck(b, points * 2, hue, x, y);
    if (!(b->b & KEEPS_TURNS)) return points;
    /* Whatever hits it, each salt takes a third at most; out of the ice every blow counts three times (beast.c). */
    int third = num_max(b->life - 1, 0) % (b->most / THIRDS) + 1;
    return num_min(points, b->chill >= CHILL_FROZEN ? (third + 2) / 3 : third);
  }
  if (points < 4 || b->d) return 0;
  b->d = CANTOR_RETURNS;
  choir_returns(hue, x, y);
  spark_fire(SPARK_SPARK, x, y, 5, 700, 0, 0, hue);
  sound_play(SFX_GLASS, 90, 480);
  sound_play(SFX_CHOIR, 110, foes_note(b->e) * 15 / 16);
  return 0;
}

/* Fire around the salt of a twin that is alight: it burns down with the time that is left. */
static void draw_alight(int x, int y, int hue, int ticks){
  int high = 1500 + ticks * 3600 / TWIN_BURNS >> 4;
  if (!ticks) return;
  skin_open();
  for (int i = 0; i < ALIGHT_RAYS; i++){
    int a = i * TURN / ALIGHT_RAYS + play.time * 5;
    int c = num_cos(a);
    int s = num_sin(a);
    int out = 118 + high + (num_sin(play.time * 60 + i * 700) >> 7);
    skin_limb(x + (c * 118 >> 8), y + (s * 118 >> 8), 460, x + (c * out >> 8), y + (s * out >> 8), 120, SKIN_FIRE(hue, 5 + (i & 1)));
  }
  skin_close(0);
}

/* The salts that it yields to; wherever a blow has thrown it, they stay in the picture. */
static void cantor_signs(struct Beast* b){
  int y = num_max(b->y - (CANTOR_SIGN << 8), scene->view.y + SIGN_TOP << 8);
  int shakes = choir_shakes(num_max(b->d - CANTOR_RETURNS + CANTOR_REFUSES, 0));
  int second = cantor_second(b);
  if (second){
    for (int i = 0; i < 2; i++){
      int burns = cantor_count(b, i);
      int x = b->x + (i ? TWIN_ASIDE : -TWIN_ASIDE);
      draw_alight(x, y, i ? second : b->e, burns);
      sign_show(x + (burns ? 0 : shakes), y, i ? second : b->e);
    }
    return;
  }
  /* What turns goes off to the left, and the next one comes from the right, as in the row that he chooses from. */
  int left = cantor_count(b, COUNT_TURN);
  int aside = left > TURN_TICKS / 2 ? left - TURN_TICKS : left;
  sign_show(b->x + shakes + aside * TURN_STEP, y, b->e);
}

/* A singer in a robe of its own colour, with a wheel of light behind its head, and above that the salt that it yields to;
 * a twin's wheel has both its colours. */
static void cantor_draw(struct Beast* b){
  int hue = b->e;
  int second = cantor_second(b);
  int x = b->x;
  int y = b->y - (CANTOR_HEAD << 8);
  int sings = b->state == SINGER_SINGS ? num_min(b->timer * 8, 256) : 0;
  if (!hue) return;
  skin_open();
  for (int i = 0; i < CANTOR_RAYS; i++){
    int a = i * TURN / CANTOR_RAYS + b->age * 2;
    int c = num_cos(a);
    int s = num_sin(a);
    int out = 17 + (i & 1) * 4 + (sings * (3 + (num_sin(play.time * 40 + i * 300) >> 11)) >> 8);
    skin_limb(x + (c * 13 >> 4), y + (s * 13 >> 4), 380, x + (c * out >> 4), y + (s * out >> 4), 150, SKIN_FIRE(second && i & 2 ? second : hue, 3 + (i & 1) + (sings >> 7)));
  }
  skin_close(0);
  unsigned tone = fire_tone(hue, 5);
  int part[3];
  for (int i = 0; i < 3; i++) part[i] = tone >> 20 - i * 10 & 1023;
  int middle = (part[0] + part[1] + part[2]) / 3;
  for (int i = 0; i < 3; i++) part[i] = num_clamp((part[i] - middle) / TINT_GENTLE, -TINT_LIMIT, TINT_LIMIT);
  skin_tint = (part[0] << 20) + (part[1] << 10) + part[2] & ~3;
  singer_draw(b);
  choir_needles(b->x, b->y - CANTOR_MOUTH, cantor_gathers(b), cantor_spits(b));
  cantor_signs(b);
}

/* ---- Salt crab: small, never alone, and gone in water ---- */

#define SALTER_HIDES 0
#define SALTER_WALKS 1
#define SALTER_SNAPS 2
#define SALTER_FALLS 3
#define SALTER_BURSTS 4
#define SNAP_AT 26                   /* ticks of its move */
#define BURST_TICKS 12
#define SALTER_RIDE 1000

/* One whose place is in loose salt hides there; any other falls to the ground. */
static void salter_begin(struct Beast* b){
  int mat = CELL_MAT(world_at(b->x >> 8, b->y >> 8));
  b->shown = mat != SALT;
  b->state = mat == SALT ? SALTER_HIDES : SALTER_FALLS;
}

/* The cells it stands on, or that run down on it. */
static int feels_water(struct Beast* b){
  int n = 0;
  for (int i = -1; i <= 1; i++){
    int mat = CELL_MAT(world_at((b->x >> 8) + i * 3, (b->y >> 8) + (i & 1)));
    n += mat == WATER || mat == GLOW;
  }
  return n;
}

/* Is there something at a place (1/256 cells) that a salter cannot get through? */
static int is_hard(int x, int y){
  int mat = CELL_MAT(world_at(x >> 8, y >> 8));
  return IS_FIRM(mat) && mat >= LOOSE_END;
}

/* Out of its hiding place: loose salt neither holds it nor bears it. */
static void salter_bursts(struct Beast* b){
  int x = b->x + b->vx;
  int y = b->y + b->vy;
  if (is_hard(x + (b->vx > 0 ? 1800 : -1800), b->y)) b->vx = -b->vx / 2;
  else b->x = x;
  if (is_hard(b->x, y + (b->vy > 0 ? 1200 : -1200))) b->vy = -b->vy / 3;
  else b->y = y;
  b->vy += 46;
  if (b->timer % 3 == 1) scene_edit(EDIT_DIG, b->x >> 8, b->y >> 8, 7, b->vx >> 7, -4);
  if (b->timer > BURST_TICKS) beast_go(b, SALTER_FALLS);
}

/* The ground has closed around it, or it has been thrown into a wall: the nearest
 * way out. */
static void salter_frees_itself(struct Beast* b){
  for (int far = 4; far < 40; far += 4)
    for (int i = 0; i < 8; i++){
      int dx = num_cos(i * 128) * far >> 4;
      int dy = num_sin(i * 128) * far >> 4;
      if (is_hard(b->x + dx, b->y + dy)) continue;
      b->x += dx;
      b->y += dy;
      beast_go(b, SALTER_FALLS);
      return;
    }
}

/* Its shell and its claws. */
static int salter_touches(struct Beast* b, int x, int y, int r){
  static signed char body[9] = {0, 5, 9,   12, 5, 7,   -12, 5, 7};
  if (b->state == SALTER_HIDES || b->state >= SALTER_FALLS) return in_body(b, body, 1, x, y, r);
  return in_body(b, body, 3, x, y, r);
}

#define SALTER_ROOM 36               /* cells from the middle of one to that of the next */
#define PATIENCE 36                  /* ticks for which one waits behind another */
#define DETOUR 150                   /* and for which it then goes the other way round */

/* Is somebody else on foot right in front of it, or another crab in the same place and first
 * by its number? Returns 2 if that is somebody bigger, among whose legs it is. */
static int behind_another(struct Beast* b){
  int taken = 0;
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (o == b || !o->kind || o->kind->flags & (KIND_FLIES | KIND_CALM) || (o->kind->flags & KIND_HIDDEN && !o->shown)) continue;
    int same = o->kind == b->kind;
    int room = same ? SALTER_ROOM << 8 : (SALTER_ROOM << 7) + o->kind->radius * 2;
    int dx = o->x - b->x;
    int dy = o->y - b->y;
    if (num_abs(dx) > room || num_abs(dy) > room) continue;
    int ahead = ((-b->ny * dx + b->nx * dy) >> 8) * b->facing;       /* 1/256 cells */
    if (ahead > 700 || (same && ahead > -700 && o < b)) taken = num_max(taken, same || ahead > room * 3 / 4 ? 1 : 2);
  }
  return taken;
}

/* Is there water where it is about to set its feet? */
static int water_ahead(struct Beast* b){
  int x = b->x - (b->ny * b->facing + b->nx * 3 / 4) * 16;
  int y = b->y + (b->nx * b->facing - b->ny * 3 / 4) * 16;
  int mat = CELL_MAT(world_at(x >> 8, y >> 8));
  return mat == WATER || mat == GLOW;
}

/* One tick on foot. They do not climb over each other: one that finds the way taken waits,
 * and if that takes too long, or at once where somebody bigger stands over it, goes round the
 * other way, until somebody or water is in front of it there as well; only when it is after
 * Wick does it forget what water does to it.
 * Returns 0 if it has lost its hold. c: ticks it has waited; e: ticks of its detour that are
 * left; d: how far its feet have gone. */
static int salter_runs(struct Beast* b){
  int pace = b->burning ? 420 : b->sees ? 270 + (beast_number(b) & 3) * 24 : 150;
  int taken = behind_another(b);
  if (b->e){
    b->e--;
    if (taken || water_ahead(b)){
      b->e = 0;
      b->facing = -b->facing;
    }
  } else {
    if (b->timer % 16 == 1) beast_toward(b);
    b->c = taken ? b->c + 1 : 0;
    if (b->c > PATIENCE || taken > 1){
      b->c = 0;
      b->e = DETOUR;
      b->facing = -b->facing;
    }
  }
  if (taken && !(taken > 1 && b->e)) pace = 0;
  else b->d += 2;
  return beast_crawl(b, SALTER_RIDE, pace);
}

/* It waits in the salt until Wick is near, bursts out of it, runs after him over every
 * surface, drops on him from above, and snaps. Water dissolves it. */
static void salter_think(struct Beast* b){
  int wet = feels_water(b);
  if (is_hard(b->x, b->y)) salter_frees_itself(b);
  if (wet > 1 && b->age % 3 == 0){
    /* It goes up in white foam. */
    spark_burst(SPARK_FLAKE, b->x, b->y, 3, 260, 0, -160, 24, skin_tone[SKIN_SALT], 1);
    if (b->age % 12 == 0) sound_play(SFX_SPLASH, 60, 420);
    beast_harm(b, 3, HUES, b->x, b->y, 0, 0);
    if (!b->kind) return;
  }
  if (b->state != SALTER_HIDES) beast_strike(b->x, b->y, b->kind->radius, b->kind->touch);
  if (b->state == SALTER_HIDES){
    int loose = CELL_MAT(world_at(b->x >> 8, b->y >> 8)) == SALT;
    if (loose && !(b->sees && b->far < 44) && b->far > 26) return;
    b->vx = wick.x < b->x ? -520 : 520;
    b->vy = -560;
    b->shown = 1;
    sound_play(SFX_SKITTER, 170, 256);
    beast_go(b, SALTER_BURSTS);
  } else if (b->state == SALTER_BURSTS) salter_bursts(b);
  else if (b->state == SALTER_WALKS){
    if (!salter_runs(b)){
      beast_go(b, SALTER_FALLS);
      return;
    }
    if (b->age % 34 == 0 && b->sees) sound_play(SFX_SKITTER, 40, 330);
    int dx = wick.x - b->x;
    if (b->ny > 150 && b->sees && num_abs(dx) < 3000 && wick.y > b->y && b->timer > 30){
      /* On the ceiling right above him: it lets go. */
      b->vx = dx / 24;
      b->vy = 100;
      b->y += 500;
      sound_play(SFX_CHIRP, 130, 330);
      beast_go(b, SALTER_FALLS);
    } else if (b->sees && b->far < 30 && b->timer > 40){
      sound_play(SFX_WARN, 90, 420);
      beast_go(b, SALTER_SNAPS);
    }
  } else if (b->state == SALTER_SNAPS){
    if (b->timer == 1) beast_toward(b);
    if (b->timer < SNAP_AT - 4) return;
    if (b->timer < SNAP_AT + 5) if (!beast_crawl(b, SALTER_RIDE, 900)){
      beast_go(b, SALTER_FALLS);
      return;
    }
    int cx = b->x + (-b->ny * b->facing * 7) + b->nx * 3;
    int cy = b->y + (b->nx * b->facing * 7) + b->ny * 3;
    if (b->timer == SNAP_AT) sound_play(SFX_CLANG, 110, 520);
    if (b->timer >= SNAP_AT && b->timer < SNAP_AT + 7) beast_strike(cx, cy, 1700, 10);
    if (act_over(salter_snaps, b->timer)) beast_go(b, SALTER_WALKS);
  } else if (beast_fall(b, 900, 1) && b->timer > 2) beast_go(b, SALTER_WALKS);
}

/* It is salt again. */
static void salter_dies(struct Beast* b){
  for (int i = 0; i < 9; i++) spark_carry(b->x + num_spread(1200), b->y + num_spread(900), num_spread(500), -200 - num_random(500), CELL(SALT, COL_SALT + (i & 3)));
  spark_burst(SPARK_FLAKE, b->x, b->y, 8, 400, 0, -60, 40, skin_tone[SKIN_SALT + 1], 1);
  sound_play(SFX_GLASS, 130, 480);
}

/* Its eyes in the salt, or the painted crab, which tumbles while it is in the air. */
static void salter_draw(struct Beast* b){
  if (b->state == SALTER_HIDES){
    /* Two points that blink in the salt. */
    if (b->age % 90 < 6) return;
    skin_open();
    skin_dot(b->x - 700, b->y, SKIN_FIRE(HUE_STRONTIUM, 6));
    skin_dot(b->x + 700, b->y, SKIN_FIRE(HUE_STRONTIUM, 6));
    skin_close(0);
    return;
  }
  int angle = b->state >= SALTER_FALLS ? b->age * 40 * b->facing : num_angle(b->nx, b->ny) + 256;
  int foot_x = b->x - b->nx * 4;
  int foot_y = b->y - b->ny * 4;
  skin_open();
  if (b->state == SALTER_SNAPS) act_draw(salter_snaps, b->timer, foot_x, foot_y, angle, b->facing < 0, 256);
  else act_draw(salter_walks, b->state == SALTER_WALKS ? b->d : b->age * 2, foot_x, foot_y, angle, b->facing < 0, 256);
  skin_close(b->flash);
}

/* ---- Prism spider: what is spat at it flies on in other colours ---- */

#define PRISM_WALKS 0
#define PRISM_TURNS 1
#define PRISM_HIGH 20                /* cells from its feet to its middle */
#define PRISM_SHOOTS 36              /* ticks of its move */
#define PRISM_AIMS 8
#define PRISM_RAYS 5
#define SPLIT_LEAST 6                /* ticks between two spits that it splits */
#define BLAST_POINTS 22              /* a blow like this is no spit any more: it cracks the crystal, */
#define CRACK_POINTS 26              /* but never by more than this at once */
#define CLOUDED 300                  /* ticks for which frost makes it blind */
#define IN_VAIN 24                   /* so many spits it splits before Wick sees what would help, */
#define IN_VAIN_AGAIN 40             /* and so many more before he sees it again */

#define RAYS 24
/* A ray on its way: a spit of our side, so that it does to everybody else what fire
 * does, which is looked after here, since it does it to Wick as well. */
struct RayOf {
  struct Spit* spit;
  int age;                           /* the spit's in the last tick, -1 at first: if it is anything but a tick
                                      * older now, its place has been given to another */
};
static struct RayOf rays[RAYS];
static int next_ray;

/* A ray of light with a body. from: a beast it leaves alone. */
static void ray(int x, int y, int angle, int hue, int power, int from){
  int v = 1150;
  struct Spit* s = spit_add(SPIT_OURS, FLY_STRAIGHT, hue, x, y, num_cos(angle) * v >> 12, num_sin(angle) * v >> 12, power, 46);
  s->size = 420;
  s->glow = 13;
  if (from >= 0) s->mask[from >> 5] |= 1 << (from & 31);
  rays[next_ray].spit = s;
  rays[next_ray].age = -1;
  next_ray = (next_ray + 1) % RAYS;
}

/* Every ray leaves a line behind, and hurts Wick where it meets him. */
static void tick_rays(void){
  for (int i = 0; i < RAYS; i++){
    struct RayOf* r = &rays[i];
    if (!r->spit) continue;
    int age = r->spit->age;
    if (r->spit->side != SPIT_OURS || (r->age >= 0 && age != r->age + 1)){
      r->spit = NULL;
      continue;
    }
    r->age = age;
    /* Light leaves a line. */
    for (int k = 0; k < 4; k++){
      int bit = k * 64 + num_random(64);
      spark_add(SPARK_GLINT, r->spit->x - (r->spit->vx * bit >> 8), r->spit->y - (r->spit->vy * bit >> 8), 0, 0, 12 + num_random(8), fire_tone(r->spit->hue, 5), (k & 1) + 1 + SPARK_ADD);
    }
    /* It has a tick to get away from where it came from. */
    if (age > 2 && beast_strike(r->spit->x, r->spit->y, 500, 9)){
      r->spit->side = 0;
      r->spit = NULL;
    }
  }
}

/* Its feet are where the map has put it; the stone rises above them by itself. */
static void prism_begin(struct Beast* b){
  b->a = b->x;
  b->b = b->y;
}

/* It walks over every surface, towards Wick but not too near; now and then it stops,
 * turns its stone to him, and sends out light in five colours. */
static void prism_think(struct Beast* b){
  /* a, b: where its feet are; its place is the middle of the stone. */
  int x = b->x;
  int y = b->y;
  if (b->c) b->c--;
  if (b->d) b->d--;
  if (b->f){
    /* It has lost its hold. */
    b->x = b->a;
    b->y = b->b;
    if (beast_fall(b, 900, 1)) b->f = 0;
    b->a = b->x;
    b->b = b->y;
  } else if (b->state == PRISM_WALKS){
    if (b->timer % 24 == 1){
      beast_toward(b);
      if (b->sees && b->far < 60) b->facing = -b->facing;
    }
    b->x = b->a;
    b->y = b->b;
    if (!beast_crawl(b, 900, b->sees ? 150 : 90)){
      b->f = 1;
      b->vx = 0;
      b->vy = 0;
    }
    b->a = b->x;
    b->b = b->y;
    if (b->sees && b->far < 170 && b->timer > 130){
      sound_play(SFX_CHOIR, 150, foes_note(HUE_COPPER) * 2);
      beast_go(b, PRISM_TURNS);
    }
  } else {
    if (b->timer == PRISM_AIMS) b->e = num_angle(num_clamp(wick.x - x, -30000, 30000), num_clamp(wick.y - y, -30000, 30000)) + 1;
    if (b->timer == PRISM_AIMS) sound_play(SFX_WARN, 170, 300);
    if (b->timer == PRISM_SHOOTS){
      static int spectrum[5] = {HUE_STRONTIUM, HUE_SODIUM, HUE_COPPER, HUE_CRYOLITE, HUE_POTASSIUM};
      for (int i = 0; i < PRISM_RAYS; i++) ray(x, y, b->e - 1 + (i - 2) * 62, spectrum[i], 24, beast_number(b));
      sound_play(SFX_GLASS, 170, 420);
      sound_play(SFX_CHOIR, 200, foes_note(HUE_STRONTIUM) * 2);
    }
    if (act_over(prism_turns, b->timer)) beast_go(b, PRISM_WALKS);
  }
  int gx = b->a + b->nx * PRISM_HIGH;
  int gy = b->b + b->ny * PRISM_HIGH;
  b->x = x + (gx - x) / 3;
  b->y = y + (gy - y) / 3;
}

/* It splinters where it has been hit. */
static void prism_splinters(int x, int y, int points){
  if (points <= 2) return;
  spark_burst(SPARK_FLAKE, x, y, num_clamp(points / 3, 3, 9), 800, 0, -120, 40, skin_tone[SKIN_SALT + 2], 2);
  sound_play(SFX_GLASS, num_min(90 + points * 4, 200), 300 + num_random(80));
}

/* Clear stone lets light through, and turns one colour into the others. What
 * makes it burst, or takes the clearness from it, hurts. */
static int prism_struck(struct Beast* b, int points, int hue, int x, int y){
  int most = points < 1000 ? num_min(points, CRACK_POINTS) : points;
  if (hue == HUE_CRYOLITE){
    if (!b->d) sound_play(SFX_FREEZE, 160, 380);
    b->d = CLOUDED;
    prism_splinters(x, y, most);
    return most;
  }
  if (b->d || points >= BLAST_POINTS || hue == HUE_SODIUM || hue >= HUES || b->chill >= CHILL_FROZEN){
    prism_splinters(x, y, most);
    return most;
  }
  if (points <= 3) return 1;
  if (!b->c){
    static int vain;
    if (++vain >= IN_VAIN){
      vain = IN_VAIN - IN_VAIN_AGAIN;
      game_wants(HUE_CRYOLITE);
    }
    int angle = num_angle(b->x - x, b->y - y);
    for (int i = -1; i <= 1; i++) ray(b->x, b->y, angle + i * 90, 1 + (hue + 2 + i * 2 + 7) % 7, points, beast_number(b));
    b->c = SPLIT_LEAST;
    sound_play(SFX_CHOIR, 110, foes_note(foes_rainbow(num_random(7))) * 2);
  }
  return points / 5;
}

/* All the light that is in it comes out at once, a ray for each hue. */
static void prism_dies(struct Beast* b){
  for (int i = 0; i < 7; i++){
    ray(b->x, b->y, i * TURN / 7, 1 + i, 20, -1);
    spark_fire(SPARK_GLINT, b->x, b->y, 5, 900, 0, 0, 1 + i);
  }
  foes_shatter(b->x, b->y, 40, 1300, 2);
  game_shake(900);
  game_flash(40);
}

#define CRACKS 6
/* The light that is in it shows through its cracks, and the more it has been hurt the more
 * of them there are. angle: how it stands. */
static void draw_cracks(struct Beast* b, int angle){
  /* Four points of each, cells from the middle of the stone, for one that looks to the
   * right. */
  static signed char crack[48] = {
    -3, -17, -6, -11, 0, -8, -4, -1,   -17, -1, -12, 3, -9, -2, -4, 3,   9, -14, 4, -9, 8, -4, 3, 1,
    -11, 15, -7, 9, -12, 5, -5, 3,   -13, -13, -11, -7, -7, -9, -4, -1,   3, 16, -1, 11, 4, 7, 0, 2
  };
  int n = (b->most - b->life) * (CRACKS + 1) / (b->most + 1);
  int c = num_cos(angle) >> 4;
  int s = num_sin(angle) >> 4;
  for (int i = 0; i < n; i++){
    int colour = SKIN_FIRE(1 + (i * 3 + (b->age >> 4)) % 7, 5 + (b->age + i * 5 >> 3 & 1));
    int was_x = 0;
    int was_y = 0;
    for (int k = 0; k < 4; k++){
      int px = crack[i * 8 + k * 2] * (b->facing < 0 ? -1 : 1);
      int py = crack[i * 8 + k * 2 + 1];
      int x = b->x + px * c - py * s;
      int y = b->y + px * s + py * c;
      if (k){
        skin_layer = 40;
        skin_limb(was_x, was_y, 330, x, y, 330 - k * 50, SKIN_COAL);
        skin_layer = 41;
        skin_limb(was_x, was_y, 150, x, y, 130, colour);
      } else if (b->age % 50 == i * 7) spark_add(SPARK_GLINT, x, y, px * 9, py * 9 - 40, 34, fire_tone(1 + i, 5), 1 + SPARK_ADD);
      was_x = x;
      was_y = y;
    }
  }
}

/* The painted spider, white with frost while it is blind; and before it sends out its
 * rays, dots where they will go. */
static void prism_draw(struct Beast* b){
  int angle = num_angle(b->nx, b->ny) + 256;
  int move = b->state == PRISM_TURNS ? prism_turns : prism_walks;
  int time = b->state == PRISM_TURNS ? b->timer : b->age;
  skin_open();
  if (b->d) skin_tint = TONE(20, 26, 40) << 2;
  act_draw(move, time, b->x, b->y, angle, b->facing < 0, 256);
  draw_cracks(b, angle);
  skin_close(b->flash);
  skin_tint = 0;
  fire_lamp(b->x, b->y, 17, 1 + (b->age >> 5) % 7, 420);
  if (b->state == PRISM_TURNS && b->timer > PRISM_AIMS && b->timer < PRISM_SHOOTS){
    /* Where the rays will go, thin at first. */
    static int spectrum[5] = {HUE_STRONTIUM, HUE_SODIUM, HUE_COPPER, HUE_CRYOLITE, HUE_POTASSIUM};
    for (int i = 0; i < PRISM_RAYS; i++){
      int c = num_cos(b->e - 1 + (i - 2) * 62);
      int s = num_sin(b->e - 1 + (i - 2) * 62);
      int far = 40 + (b->timer - PRISM_AIMS) * 5;
      for (int k = 14 + (b->timer & 7); k < far; k += 8) scene_speck(b->x + (c * k >> 4), b->y + (s * k >> 4), 257, fire_tone(spectrum[i], 2 + (b->timer >> 3)));
    }
  }
}

/* ---- Censer: swings on its chain and fills the nave with blue smoke ---- */

#define CENSER_SWINGS 0
#define CENSER_FALLS 1
#define CHAIN_HOLDS 2                /* blows */
#define BEGINS 90                    /* how far to the side it begins, of a turn of 1024 */
#define CALM_SWING 150               /* how far it goes */
#define WILD_SWING 235
#define SPILLS_FROM 110              /* not before it is so far to the side, */
#define SPILLS_APART 90              /* nor sooner than so many ticks after the last time */

/* The bell each has inside, by the length of its chain, 3..8 characters: the longer,
 * the deeper, D C A G F D. */
static int censer_bell[6] = {256, 228, 192, 171, 152, 128};

#define BOWL_DOWN 3600               /* from the end of the chain to the middle of the bowl, 1/256 cells */
#define BOWL 2700                    /* half as wide as it is */
#define KNOCK 5                      /* points it costs somebody who is in its way */
#define SLOW 200                     /* 1/64 of an angle in a tick: it knocks nobody aside any more, and turns back */

/* The middle of its bowl, which goes on where the chain ends: beside that when it swings
 * high. Once it falls there is no chain, and the bowl is where it is itself. */
static int bowl_x(struct Beast* b){
  return b->state == CENSER_FALLS ? b->x : b->x + (num_sin(b->a >> 6) * (BOWL_DOWN >> 4) >> 8);
}

/* How high the bowl of a censer is, on its chain or in its fall. */
static int bowl_y(struct Beast* b){
  return b->state == CENSER_FALLS ? b->y : b->y + (num_cos(b->a >> 6) * (BOWL_DOWN >> 4) >> 8);
}

/* Put it where its angle says. */
static void hang(struct Beast* b){
  int x = b->home_x + (num_sin(b->a >> 6) * b->e);
  int y = b->home_y + (num_cos(b->a >> 6) * b->e);
  b->vx = x - b->x;
  b->vy = y - b->y;
  b->x = x;
  b->y = y;
}

/* Whether the bowl runs into something firm: ahead on its way round, or beside it, where
 * a wall is when it swings high. A grain that falls past is not enough, but bars are, which
 * are as much air as iron. */
static int meets_wall(struct Beast* b){
  int x = bowl_x(b) >> 8;
  int y = bowl_y(b) >> 8;
  int way = b->b > 0 ? 1 : -1;
  int ahead = 0;
  int beside = 0;
  for (int far = 9; far <= 13; far++){
    int step = way * far;
    ahead += IS_FIRM(CELL_MAT(world_at(x + (num_cos(b->a >> 6) * step >> 12), y - (num_sin(b->a >> 6) * step >> 12))));
    beside += IS_FIRM(CELL_MAT(world_at(x + step, y)));
  }
  return ahead > 1 || beside > 1;
}

/* Whether with a chain that long it gets to both sides as far as it begins, over ledges
 * and between walls. */
static int swings_free(struct Beast* b, int chain){
  b->e = chain;
  for (int angle = -BEGINS; angle <= BEGINS; angle += 6){
    b->a = angle << 6;
    b->b = angle;
    hang(b);
    if (meets_wall(b)) return 0;
  }
  return 1;
}

/* a: its angle from straight down, 1/64 of an angle. b: how fast that changes. c:
 * blows its chain has taken. d: where the last of them was, 0..255 along the chain. e:
 * how long the chain is, in characters: as the map says, or over half as long as the room
 * is high; and shorter where something is in the way. f: how old it was when it last spilled. */
static void censer_begin(struct Beast* b){
  int x = b->x >> 8;
  int y = b->y >> 8;
  int floor = y;
  while (y > WORLD_RIM && !IS_FIRM(CELL_MAT(world_at(x, y)))) y--;
  while (floor < world->height - WORLD_RIM && !IS_FIRM(CELL_MAT(world_at(x, floor)))) floor++;
  b->home_x = b->x;
  b->home_y = (y + 1) << 8;
  int chain = b->e < 3 || b->e > 12 ? num_clamp((floor - y) * 5 >> 7, 3, 8) : b->e;
  while (chain > 3 && !swings_free(b, chain)) chain--;
  b->e = chain;
  b->a = (x & 1 ? BEGINS : -BEGINS) << 6;
  b->b = 0;
  hang(b);
}

/* What swings knocks aside whoever is in its way, or where it hardly moves any more bumps
 * against him and turns back. Two of these ring, and each goes back with the speed of the
 * other. */
static void knock(struct Beast* b){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (o == b || !o->kind || o->kind->flags & (KIND_CALM | KIND_BOSS)) continue;
    int dx = o->x - bowl_x(b);
    int dy = o->y - bowl_y(b);
    if (num_abs(dx) > 40 << 8 || num_abs(dy) > 40 << 8) continue;
    if (o->kind == b->kind){
      dx = bowl_x(o) - bowl_x(b);
      if (o->state != CENSER_SWINGS || num_length(dx, bowl_y(o) - bowl_y(b)) > BOWL * 2 || (dx > 0) != (b->vx > o->vx)) continue;
      int speed = b->b;
      b->b = o->b;
      o->b = speed;
      sound_play(SFX_BELL, 130, censer_bell[num_clamp(b->e - 3, 0, 5)] * 2);
      continue;
    }
    int far = num_length(dx, dy);
    if ((dx > 0) != (b->vx > 0)) continue;
    if (num_abs(b->b) < SLOW && far < BOWL + o->kind->radius * 2){
      /* Or it leans on him, without a sound. */
      if (num_abs(b->b) > SLOW / 4) sound_play(SFX_CLANG, 50, 460);
      b->b = -b->b;
      continue;
    }
    if (o->flash || far > BOWL + o->kind->radius * 3 / 2) continue;
    sound_play(SFX_CLANG, 110, 420);
    beast_harm(o, KNOCK, HUES, bowl_x(b), bowl_y(b), b->vx * 3, b->vy * 2 - 900);
  }
}

/* Brass on stone: it goes back to the angle where it was, and comes back almost as fast
 * as it came. But what it is wedged into does not hold it. */
static void bounce(struct Beast* b, int was){
  int speed = b->b;
  int x = bowl_x(b) + (speed > 0 ? BOWL : -BOWL);
  b->a = was;
  b->b = -speed * 7 / 8;
  hang(b);
  if (meets_wall(b)){
    b->a = was + speed;
    b->b = speed;
    hang(b);
  } else if (num_abs(speed) > SLOW && game_near(b->x, b->y, 0)){
    sound_play(SFX_CLANG, 60 + num_abs(speed) / 5, 330);
    spark_burst(SPARK_SPARK, x, bowl_y(b), 5, 700, b->vx / 3, -200, 26, fire_tone(HUE_CARBON, 5), 2);
  }
}

/* It swings, further when it has seen Wick, rings at its lowest point and loses its
 * smoke; or it falls, once its chain has given way, and bursts on the ground. */
static void censer_think(struct Beast* b){
  if (b->state == CENSER_FALLS){
    if (beast_fall(b, BOWL, 1)) beast_harm(b, 9999, HUES, b->x, b->y, 0, 0);
    else if (b->timer > 3 && b->far < 40) beast_strike(b->x, b->y, BOWL, 14);
    return;
  }
  int long_ = b->e << 4;             /* cells */
  int was = b->a;
  int goal = b->sees && b->far < 150 ? WILD_SWING : CALM_SWING;
  /* A pendulum: g / L is 0.18 / long_ in cells and ticks, and there are 10430 of
   * our 1/64 angles to a radian. */
  int went = b->b;
  b->b -= num_sin(b->a >> 6) * 29 / (long_ << 6);
  /* One that asks for more swings so wild that some of its fire spills where it turns back, on that side on which he is. */
  if (asks(b) && (went < 0) != (b->b < 0) && num_abs(b->a) > SPILLS_FROM << 6 && (b->a > 0) == (wick.x > b->home_x) && b->age - b->f > SPILLS_APART){
    b->f = b->age;
    choir_drips(HUE_SULPHUR, bowl_x(b), bowl_y(b) + BOWL);
    sound_play(SFX_HIT + HUE_SULPHUR, 90, 300);
  }
  /* At its lowest point it is pushed on, or held back, until it has the speed that
   * carries it as far as it wants to go: 2 sin(goal / 2) root(g / L). */
  if ((was < 0) != (b->a + b->b < 0)){
    int top = num_sin(goal / 2) * 35 / num_root(long_ << 8);
    b->b = num_toward(b->b, b->b < 0 ? -top : top, 80);
    if (game_near(b->x, b->y, 0)) sound_play(SFX_BELL, 60, censer_bell[num_clamp(b->e - 3, 0, 5)]);
  }
  b->a += b->b;
  hang(b);
  if (meets_wall(b)) bounce(b, was);
  int x = bowl_x(b);
  int y = bowl_y(b);
  if (num_abs(b->b) > 60) beast_strike(x, y, BOWL, 12);
  knock(b);
  if (b->age % 2 == 0) spark_add(SPARK_FLAKE, x + num_spread(1500), y + num_spread(1800), b->vx / 6 + num_spread(50), 20 + num_random(60), 60 + num_random(50), fire_tone(HUE_SULPHUR, num_random(3)), 3 + (b->age & 2 ? SPARK_ADD : 0));
}

/* How far along its chain a place is, 1/256 cells from the hook; and in `aside` how far
 * from it. */
static int along_chain(struct Beast* b, int x, int y, int* aside){
  int c = num_cos(b->a >> 6);
  int s = num_sin(b->a >> 6);
  int dx = x - b->home_x >> 4;
  int dy = y - b->home_y >> 4;
  *aside = num_abs(dx * c - dy * s >> 8);
  return dx * s + dy * c >> 8;
}

/* Hit above the bowl it is the chain that gives way. */
static int censer_struck(struct Beast* b, int points, int hue, int x, int y){
  int aside;
  if (b->state == CENSER_FALLS || num_length(x - bowl_x(b), y - bowl_y(b)) < BOWL * 2) return points;
  sound_play(SFX_CLANG, 200, 330);
  if (points < 4) return 0;
  /* The link that was hit is bent, and glows from then on. */
  b->d = num_clamp(along_chain(b, x, y, &aside) / (b->e << 4), 20, 235);
  spark_burst(SPARK_SPARK, x, y, 12, 900, 0, -200, 34, fire_tone(HUE_CARBON, 5), 2);
  if (++b->c >= CHAIN_HOLDS){
    sound_play(SFX_GLASS, 200, 200);
    int down = bowl_y(b);
    b->x = bowl_x(b);
    b->y = down;
    beast_go(b, CENSER_FALLS);
  }
  return 0;
}

/* Its first part is the bowl, its second the chain. */
static int censer_touches(struct Beast* b, int x, int y, int r){
  int all = r + b->kind->radius;
  int dx = x - bowl_x(b);
  int dy = y - bowl_y(b);
  if (num_abs(dx) < all && num_abs(dy) < all && num_length(dx, dy) < all) return 1;
  if (b->state == CENSER_FALLS || num_abs(x - b->home_x) > 160 << 8 || num_abs(y - b->home_y) > 160 << 8) return 0;
  int aside;
  int along = along_chain(b, x, y, &aside);
  return along > 0 && along < b->e << 12 && aside < r + 500 ? 2 : 0;
}

/* It bursts, and all that is in it burns at once. */
static void censer_dies(struct Beast* b){
  int x = bowl_x(b);
  int y = bowl_y(b);
  scene_edit(EDIT_POUR, x >> 8, y >> 8, 9, MIASMA, 200);
  spit_blast(x, y, 9, 40, HUE_SULPHUR, 30);
  scene_edit(EDIT_FIRE, x >> 8, y >> 8, 12, HUE_SULPHUR, 200);
  for (int i = 0; i < 8; i++) spark_burst(SPARK_SPARK, x, y, 2, 1000, 0, -200, 40, skin_tone[SKIN_BRASS], 2);
  sound_play(SFX_CLANG, 230, 200);
}

/* The chain link by link, the painted vessel, and the glow in it. */
static void censer_draw(struct Beast* b){
  int angle = (b->a >> 6) + (b->state == CENSER_FALLS ? b->timer * 9 : 0);
  int x = bowl_x(b);
  int y = bowl_y(b);
  skin_open();
  if (b->state == CENSER_SWINGS){
    /* A chain hangs behind a little where it is fastest. */
    int n = b->e * 3;
    int lag = num_clamp(b->b * 5, -900, 900);
    int bent = b->c ? b->d * n >> 8 : -1;
    for (int i = 0; i < n; i++){
      int k = i * 256 / n;
      int bow = k * (256 - k) >> 6;
      int lx = b->home_x + ((b->x - b->home_x) * k >> 8) - (lag * bow >> 8);
      int ly = b->home_y + ((b->y - b->home_y) * k >> 8);
      if (i == bent){
        skin_limb(lx - 500, ly - 300, 300, lx + 600, ly + 400, 240, SKIN_FIRE(HUE_CARBON, 5 + (b->age >> 3 & 1)));
        if (b->age % 7 == 0) spark_add(SPARK_EMBER, lx, ly, num_spread(120), 40, 40, fire_tone(HUE_CARBON, 5), 1 + SPARK_ADD);
      } else skin_ball(lx, ly, i & 1 ? 420 : 300, i & 1 ? SKIN_BRASS : SKIN_LEATHER);
    }
  }
  skin_layer = 2;
  skin_part(part_censer, x - (num_sin(angle) * (BOWL_DOWN >> 4) >> 8), y - (num_cos(angle) * (BOWL_DOWN >> 4) >> 8), -angle, 0, 256, 256);
  skin_close(b->flash);
  fire_lamp(x, y, 19, HUE_SULPHUR, 620 + (num_sin(b->age * 19) >> 5));
}

/* ---- For stratum6.c ---- */

/* Tell beast.c about all five. */
void foes_init(void){
  struct Kind* k = beast_kind("singer", 130, 13 << 8, 8, singer_think, singer_draw);
  k->embers = 6;
  k->motes = 0;                      /* see singer_dies */
  k->weak = 1 << HUE_SODIUM;
  k->flags = KIND_FLIES;
  k->struck = singer_struck;
  k->touches = singer_touches;
  k->top = SINGER_UP + 5;
  k->dies = singer_dies;
  k->line = "A singer. It draws breath, and its song comes in rings: dash through them, and spit into its open mouth.";
  k = beast_kind("cantor", 120, 13 << 8, 8, cantor_think, cantor_draw);
  k->embers = 8;
  k->motes = 0;
  k->flags = KIND_FLIES;
  k->struck = cantor_struck;
  k->touches = singer_touches;
  k->top = SINGER_UP + 5;
  k->dies = singer_dies;
  k->line = "A cantor. Only what hangs above it hurts it. All other fire it gives back.";
  cantor = k;
  k = beast_kind("salter", 34, 8 << 8, 6, salter_think, salter_draw);
  k->flags = KIND_HIDDEN;
  k->begin = salter_begin;
  k->touches = salter_touches;
  k->top = 20;
  k->dies = salter_dies;
  k->line = "A salt crab. Two red points in the salt are one that waits. It lifts one claw, and then it snaps.";
  k->weak = 1 << HUE_SULPHUR;
  k = beast_kind("prismspider", 420, 15 << 8, 9, prism_think, prism_draw);
  k->top = 26;
  k->embers = 16;
  k->motes = 5;
  k->weak = 1 << HUE_SODIUM;
  k->begin = prism_begin;
  k->struck = prism_struck;
  k->dies = prism_dies;
  k->line = "A prism spider. It turns its stone to you and sends out five rays. Spits only split in it; pale blue fire clouds it.";
  k = beast_kind("censer", 110, 14 << 8, 0, censer_think, censer_draw);
  k->flags = KIND_FIRM;
  k->embers = 5;
  k->motes = 2;
  k->proof = 1 << HUE_SULPHUR;
  k->weak = 1 << HUE_COPPER;
  k->begin = censer_begin;
  k->struck = censer_struck;
  k->touches = censer_touches;
  k->dies = censer_dies;
  k->line = "A censer. It swings wider once it has seen you. Hit the chain above it, and it comes down.";
}

/* Find their moves by name, and mix the colours of salt that flies about. */
void foes_dress(void){
  singer_waits = act_find("singer-waits");
  singer_sings = act_find("singer-sings");
  singer_hurt = act_find("singer-hurt");
  prism_walks = act_find("prism-walks");
  prism_turns = act_find("prism-turns");
  salter_walks = act_find("salter-walks");
  salter_snaps = act_find("salter-snaps");
  part_censer = skin_figure("censer");
  skin_tone[SKIN_SALT] = skin_mix(244, 236, 240, 0);
  skin_tone[SKIN_SALT + 1] = skin_mix(236, 160, 190, 0);
  skin_tone[SKIN_SALT + 2] = skin_mix(176, 144, 226, 0);
  skin_tone[SKIN_SALT + 3] = skin_mix(84, 58, 118, 0);
}

/* No rings, no rays, and nobody has answered. */
void foes_clear(void){
  for (int i = 0; i < RINGS; i++) rings[i].reach = 0;
  for (int i = 0; i < RAYS; i++) rays[i].spit = NULL;
  answer_time = 0;
  last_song = 0;
  wound.time = 0;
}

/* No ring of sound goes on. */
void foes_quiet(void){
  for (int i = 0; i < RINGS; i++) rings[i].reach = 0;
}

int foes_late = 9;
int foes_misses;
static int threats;                  /* so many have been on their way to him */
int foes_number(void){ return ++threats; }

int foes_sees(int number, int age){
  unsigned dice = number * 2654435761u;
  dice = (dice ^ dice >> 15) * 2246822519u;
  dice ^= dice >> 13;
  if ((int)(dice & 0xffff) % 100 < foes_misses) return 0;
  return age > foes_late + (int)(dice >> 16) % (foes_late / 2 + 1);
}

int foes_danger(int x, int y, int ticks){
  int points = 0;
  for (int i = 0; i < RINGS; i++){
    struct Ring* r = &rings[i];
    int then = r->r + r->speed * ticks;
    if (!r->reach || then > r->reach || !foes_sees(r->number, r->age)) continue;
    int dx = num_clamp(x - r->x, -90000, 90000);
    int dy = num_clamp(y - r->y, -90000, 90000);
    if (num_abs(num_length(dx, dy) - then) < 700 + r->speed && IS_OPEN(r, num_angle(dx, dy) / RING_WAY)) points += r->points;
  }
  return points;
}

#define LIFTS 80                     /* cells to both sides of Wick */
/* What is left of burnt incense and sulphur is poison, heavier than air, and lies on the ground too thin to be seen.
 * But this house has a draught: here and there around Wick it rises and is gone. */
static void lift_poison(void){
  int x = (wick.x >> 8) + num_spread(LIFTS);
  int y = (wick.y >> 8) + 12;
  int top = y - 24;
  while (y > top && CELL_MAT(world_at(x, y)) != MIASMA) y--;
  if (y > top) scene_edit(EDIT_TURN, x, y, 9, MIASMA, AIR);
}

/* What the creatures have sent out moves here. And has Wick just answered with a nova? */
void foes_tick(void){
  if (answer_time) answer_time--;
  cantor_thaws();
  if (saved.form == FORM_NOVA && play.form_cool == 26){
    answer_x = wick.x;
    answer_y = wick.y;
    answer_time = ANSWER_TICKS;
  }
  if (wound.time) wound.time--;
  for (int i = 0; i < RINGS; i++) if (rings[i].reach) tick_ring(&rings[i]);
  tick_rays();
  lift_poison();
}

/* Only the rings: rays are spits, which are drawn with all others. */
void foes_draw(void){
  for (int i = 0; i < RINGS; i++) if (rings[i].reach){
    draw_ring(&rings[i]);
    draw_band(&rings[i]);
  }
  draw_wound();
}
