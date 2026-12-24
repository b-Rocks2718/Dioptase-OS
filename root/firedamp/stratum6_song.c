/* What the Salt Cathedral holds for those who leave the way: a horn of brass, which keeps what is sung to it while it
 * cools and says it back once it is hot again, and splinters of salt in little houses, which hum back the note of any
 * fire and ring as soon as they have three; stratum6.h. Main process.
 *
 * Like the harp they are creatures as far as the rest of the game is concerned, so that every kind of fire can reach
 * them. Nobody has to have done anything here to get on. */
#include "plat.h"
#include "num.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "beast.h"
#include "mote.h"
#include "sound.h"
#include "thing.h"
#include "land.h"
#include "stratum6.h"

#define LINGERS 3                    /* points: what burns on is no note */
#define ONE_NOTE 16                  /* ticks in which all fire that arrives is the same note */
#define HEARD 170                    /* cells: whoever is nearer than that is spoken to */

/* What key E does beside either of them: a text about it. That it does so is only to be seen by whoever ponders over it. */
static char* tells(int now, char* text){
  if (now){
    sound_play(SFX_MENU_MOVE, 160, 200);
    game_tell(text);
  }
  return now || play.still >= THING_PONDERS ? "E" : NULL;
}

/* ---- The horn ---- */

#define HORN_COLD 0
#define HORN_SINGS 1
#define HORN_SPEAKS 2                /* its mouth is free for the first time, and a voice comes out of it */
#define HORN_COOLS 3                 /* and listens */

#define HOT 256                      /* so warm has it to be to sing */
#define TEPID 100                    /* and so warm does it get if Wick only stands beside it */
#define BESIDE 34                    /* cells */
#define WARMS 7                      /* what each point of a blow adds */
#define STAYS_WARM 50                /* ticks after a blow before it cools again */
#define SONG_TICKS 24                /* from note to note */
#define CALLS 330                    /* ticks: so often is it to be heard from afar as long as its mouth is shut */

#define SONG 8                       /* it has room for so many notes */
static int song[SONG];               /* their hues */
static int song_length;
static int own;                      /* they are Wick's */
static int thanked;                  /* and it has sung a song of his before */
static int flares[SONG];             /* 0..256: how brightly each of them shines on its rim */

/* From the middle of its coil, cells: the middle of its mouth, and the ground. */
#define MOUTH_X 17
#define MOUTH_Y -31
#define MOUTH_R 11
#define COIL_R 11
#define HORN_FOOT 23

void song_clear(void){
  song_length = 0;
  while (song_length < SONG && organ_psalm(song_length) >= 0){
    song[song_length] = organ_psalm(song_length);
    song_length++;
  }
  own = 0;
  thanked = 0;
  for (int i = 0; i < SONG; i++) flares[i] = 0;
}

/* It stands on the ground below its place in the map. */
static void horn_begin(struct Beast* b){ b->y = (land_floor(b->x >> 8, b->y >> 8) - HORN_FOOT) << 8; }

/* Light flies out of its mouth. */
static void blows(struct Beast* b, int count, int speed, int hue){
  spark_fire(SPARK_GLINT, b->x + (MOUTH_X << 8), b->y + (MOUTH_Y << 8), count, speed, speed * 3 / 4, -speed * 3 / 4, hue);
}

/* Note k of what it holds. As long as salt fills its mouth it is a muffled one, and the last of them drives that out. */
static void horn_note(struct Beast* b, int k){
  int muffled = !game_done(b->thing);
  int hue = song[k];
  flares[k] = 256;
  sound_play(SFX_CHOIR, muffled ? 130 : 230, foes_note(hue) / 2);
  sound_play(SFX_BELL, muffled ? 60 : 130, foes_note(hue) * 3 / 8);
  blows(b, muffled ? 5 : 16, muffled ? 260 : 520, hue);
  if (!muffled) return;
  foes_shatter(b->x + (MOUTH_X << 8), b->y + (MOUTH_Y << 8), 3, 300, k % 3);
  if (k < song_length - 1) return;
  game_do(b->thing);
  foes_shatter(b->x + (MOUTH_X << 8), b->y + (MOUTH_Y << 8), 34, 800, 0);
  sound_play(SFX_CHOIR, 240, foes_note(hue));
  sound_play(SFX_BLAST_SMALL, 130, 200);
  game_shake(500);
  mote_embers(b->x + (MOUTH_X << 8), b->y + (MOUTH_Y << 8), b->e);
}

/* It has nothing more to say, and listens. */
static void cools(struct Beast* b){
  b->c = 0;
  beast_go(b, HORN_COOLS);
}

/* Cold brass is silent; hot brass says what is in it, and then listens for as long as it takes to cool. */
static void horn_think(struct Beast* b){
  int near = b->far < HEARD && !play.died && !play.held;
  for (int i = 0; i < SONG; i++) flares[i] = num_toward(flares[i], 0, 5);
  if (b->b) b->b--;
  if (b->state == HORN_COLD){
    if (b->a >= HOT) beast_go(b, HORN_SINGS);
    else if (b->far < BESIDE && b->a < TEPID) b->a += b->timer & 1;
    else if (b->a > (b->far < BESIDE ? TEPID : 0) && !b->b && b->timer % 4 == 0) b->a--;
    if (b->timer % CALLS == CALLS - 1 && !game_done(b->thing) && !near) sound_play(SFX_CHOIR, 60, foes_note(song[0]) / 2);
  } else if (b->state == HORN_SINGS){
    int k = b->timer / SONG_TICKS - 1;
    if (b->timer % SONG_TICKS == 0 && k >= 0 && k < song_length){
      int first = !game_done(b->thing);
      horn_note(b, k);
      if (first && game_done(b->thing)) beast_go(b, HORN_SPEAKS);
    }
    if (k <= song_length) return;
    /* Behind the first song that Wick has sung to it all others can be heard. */
    if (own && !thanked && song_length > 2){
      thanked = 1;
      for (int i = 0; i < 7; i += 2) sound_play(SFX_CHOIR, 110, foes_note(foes_rainbow(i)) / 2);
      for (int i = 0; i < 7; i++) blows(b, 6, 300 + i * 40, foes_rainbow(i));
      if (near) game_note("Your song. And behind it, very softly, everybody who ever sang here.");
    }
    cools(b);
  } else if (b->state == HORN_SPEAKS){
    if (b->timer < 90 || (!game_quiet() && b->timer < 500)) return;
    if (near) game_note("A voice in the brass: \"Again, from the red one. And slower: we have time.\"");
    cools(b);
  } else {
    /* It begins to cool once nothing is to be read any more. */
    if (!b->c && ((game_quiet() && b->timer > 40) || b->timer > 400)) b->c = 1;
    if (b->c && b->timer % 2 == 0) b->a--;
    if (b->a > 0) return;
    b->a = 0;
    beast_go(b, HORN_COLD);
  }
}

/* Cold it takes the warmth of a blow; and while it cools the note of it. */
static int horn_struck(struct Beast* b, int points, int hue, int x, int y){
  if (b->state == HORN_COLD){
    b->a = num_min(b->a + points * WARMS, HOT);
    b->b = STAYS_WARM;
    if (points > LINGERS) sound_play(SFX_BELL, 90, 60 + b->a / 4);
    return 0;
  }
  if (b->state != HORN_COOLS || points <= LINGERS || b->b || hue >= HUES) return 0;
  b->b = ONE_NOTE;
  if (b->c < 2){
    b->c = 2;
    own = 1;
    song_length = 0;
  }
  sound_play(SFX_CHOIR, 150, foes_note(hue) / 2);
  if (song_length == SONG){
    /* It has no room for more: all that it has flares up instead. */
    for (int i = 0; i < SONG; i++) flares[i] = 256;
    return 0;
  }
  song[song_length] = hue;
  flares[song_length++] = 256;
  return 0;
}

/* All of it can be hit, and whatever flies past above its foot. */
static int horn_touches(struct Beast* b, int x, int y, int r){
  int dx = x - b->x;
  int dy = y - b->y;
  return dx > -(COIL_R + 6 << 8) - r && dx < (MOUTH_X + MOUTH_R << 8) + r && dy > (MOUTH_Y - MOUTH_R << 8) - r && dy < (HORN_FOOT << 8) + r;
}

/* What key E says beside it. */
static char* horn_use(struct Beast* b, int now){
  return tells(now, b->state == HORN_COOLS ? "It ticks as it cools, and listens." :
                    b->state != HORN_COLD ? "For a horn it has a very good memory." :
                    !game_done(b->thing) ? "A horn of brass, cold, and its mouth is full of salt. What was sung to it last is still in it." :
                    "A horn of brass. It has a very good memory, and no taste at all.");
}

/* Its mouth, seen from the side: a ring, and in it darkness, or the light of what it sings. */
static void draw_mouth(struct Beast* b, int x, int y){
  int lit = -1;
  for (int i = 0; i < song_length; i++) if (b->state == HORN_SINGS && flares[i] > 60) lit = lit < 0 || flares[i] > flares[lit] ? i : lit;
  skin_layer = 4;
  for (int i = -3; i <= 3; i++){
    int at = i * MOUTH_R * 56;                             /* along the wider axis, which leans to the right */
    skin_ball(x + at * 181 / 256, y + at * 181 / 256, 1150 - num_abs(i) * 180, lit < 0 ? SKIN_COAL : SKIN_FIRE(song[lit], 3 + (flares[lit] >> 7)));
  }
  skin_layer = 5;
  for (int i = 0; i < 20; i++){
    int c = num_cos(i * TURN / 20) * MOUTH_R >> 4;
    int s = num_sin(i * TURN / 20) * MOUTH_R * 7 / 16 >> 4;
    skin_ball(x + (c + s) * 181 / 256, y + (c - s) * 181 / 256, 380, SKIN_BRASS);
  }
  if (lit >= 0) fire_lamp(x + 1500, y - 1500, 26, song[lit], flares[lit] * 5);
}

/* The salt that has grown in its mouth. It trembles once the brass gets warm. */
static void draw_plug(struct Beast* b, int x, int y){
  static int way[7] = {-200, 120, -40, 40, -120, 200, 0};
  int shakes = b->a > TEPID ? b->a : 0;
  for (int i = 0; i < 7; i++){
    int a = TURN * 7 / 8 + way[i];
    int from = way[i] * MOUTH_R * 181 / 240;
    int long_ = 3300 - num_abs(way[i]) * 6 + (i & 1) * 600;
    int x0 = x + from + num_spread(shakes);
    int y0 = y + from + num_spread(shakes);
    int x1 = x0 + (num_cos(a) * long_ >> 12);
    int y1 = y0 + (num_sin(a) * long_ >> 12);
    skin_layer = 6 + (i & 1) * 2;
    skin_limb(x0, y0, 820, x1, y1, 330, SKIN_SALT + 3);
    skin_layer++;
    skin_limb(x0, y0, 600, x1, y1, 130, SKIN_SALT + i % 3);
  }
}

#define TUBE_RIM 220                 /* 1/256 cells that its outline is wider */
/* A piece of tube. Its outline, the brass and the light along its upper edge have a layer each, so that all pieces grow
 * together. */
static void tube(int x0, int y0, int r0, int x1, int y1, int r1){
  skin_layer = 1;
  skin_limb(x0, y0, r0 + TUBE_RIM, x1, y1, r1 + TUBE_RIM, SKIN_COAL);
  skin_layer = 2;
  skin_limb(x0, y0, r0, x1, y1, r1, SKIN_BRASS);
  skin_layer = 3;
  skin_limb(x0 - r0 * 3 / 8, y0 - r0 * 3 / 8, r0 / 4, x1 - r1 * 3 / 8, y1 - r1 * 3 / 8, r1 / 4, SKIN_BONE);
}

#define COIL_PARTS 20
/* A coil of brass on a foot, wide open to the upper right. Its inner side glows as far as it is warm, and on its rim there
 * is a bead for each note that Wick has sung to it. */
static void horn_draw(struct Beast* b){
  int x = b->x;
  int y = b->y;
  int mouth_x = x + (MOUTH_X << 8);
  int mouth_y = y + (MOUTH_Y << 8);
  int heat = 3 + (b->a > TEPID) + (b->a > HOT * 3 / 4);
  int hot = COIL_PARTS * b->a / HOT;
  int foot = y + (HORN_FOOT << 8);
  skin_open();
  skin_limb(x - 2300, foot - 300, 680, x + 2300, foot - 300, 680, SKIN_LEATHER);
  skin_limb(x, foot - 300, 560, x, y + (COIL_R << 8), 440, SKIN_LEATHER);
  for (int i = 0; i < COIL_PARTS; i++){
    int a = TURN / 4 + i * TURN / COIL_PARTS;
    int c = a + TURN / COIL_PARTS;
    int x0 = x + (num_cos(a) * COIL_R >> 4);
    int y0 = y + (num_sin(a) * COIL_R >> 4);
    int x1 = x + (num_cos(c) * COIL_R >> 4);
    int y1 = y + (num_sin(c) * COIL_R >> 4);
    tube(x0, y0, 600, x1, y1, 600);
    if (i >= hot) continue;
    skin_layer = 4;
    skin_limb(x0, y0, 360, x1, y1, 360, SKIN_FIRE(HUE_CARBON, heat));
  }
  for (int i = -1; i <= 1; i++) tube(x + i * 1000, y - 1100, 330, x + i * 1000, y + 1300, 330);
  /* It leaves the coil at the upper left and gets wider and wider. */
  tube(x - 2000, y - 2000, 600, x + 1000, y - 5000, 860);
  tube(x + 1000, y - 5000, 860, mouth_x - 1300, mouth_y + 1300, 1450);
  tube(mouth_x - 1300, mouth_y + 1300, 1450, mouth_x - 250, mouth_y + 250, 2350);
  draw_mouth(b, mouth_x, mouth_y);
  if (!game_done(b->thing)) draw_plug(b, mouth_x, mouth_y);
  skin_close(0);
  if (b->a) fire_lamp(x, y, 22, HUE_CARBON, b->a * 5);
  if (!own) return;
  for (int i = 0; i < song_length; i++){
    int c = num_cos(TURN / 2 - i * TURN / 16) * MOUTH_R >> 4;
    int s = num_sin(TURN / 2 - i * TURN / 16) * MOUTH_R * 7 / 16 >> 4;
    int at_x = mouth_x + (c + s) * 181 / 256;
    int at_y = mouth_y + (c - s) * 181 / 256;
    skin_open();
    skin_ball(at_x, at_y, 640, SKIN_COAL);
    skin_layer = 2;
    skin_ball(at_x, at_y, 460 + flares[i], SKIN_FIRE(song[i], 4 + (flares[i] >> 7)));
    skin_close(0);
  }
}

/* ---- The splinters ---- */

#define CHIME_WAITS 0
#define CHIME_RINGS 1                /* it has three notes */
#define CHIME_SUNG 2
#define CHORD 3
#define HUMS 120                     /* ticks from one of its notes to the next */
#define HUM_NEAR 130                 /* cells from which that can be heard */
#define HUM_ALONG 70                 /* and from which it notices what somebody burns */
#define CHORD_TICKS 14

/* So many notes has it got. Each is a hue and one more. */
static int notes_of(struct Beast* b){ return (b->a > 0) + (b->b > 0) + (b->c > 0); }

/* The hue of note i of those that it has. */
static int chime_hue(struct Beast* b, int i){ return (i == 0 ? b->a : i == 1 ? b->b : b->c) - 1; }

/* What has rung before rings still, and takes no more fire. */
static void chime_begin(struct Beast* b){
  if (!game_done(b->thing)) return;
  b->a = foes_rainbow(0) + 1;
  b->b = foes_rainbow(2) + 1;
  b->c = foes_rainbow(4) + 1;
  b->state = CHIME_SUNG;
  b->spent = 1;
}

/* It hums a note, and is alight with it for a moment. */
static void hum(struct Beast* b, int hue, int loud){
  b->f = hue;
  b->d = num_max(b->d, num_min(loud + 40, 256));
  sound_play(SFX_CHOIR, loud, foes_note(hue));
  if (loud > 100) spark_fire(SPARK_GLINT, b->x, b->y, loud / 14, 240, 0, -160, hue);
}

#define FOE_NEAR 60                  /* cells: an enemy as close to it as that is meant, and not the splinter */
/* Is somebody being fought right beside it? One that swings far above it does not count, for those never leave. */
static int is_fought_at(struct Beast* b){
  for (int i = 0; i < BEASTS; i++){
    struct Beast* o = &beasts[i];
    if (!o->kind || o->doomed || o->kind->flags & KIND_CALM) continue;
    if (num_abs(o->x - b->x) < FOE_NEAR << 8 && num_abs(o->y - b->y) < FOE_NEAR << 8) return 1;
  }
  return 0;
}

/* Has it this note already? */
static int has_note(struct Beast* b, int hue){ return b->a == hue + 1 || b->b == hue + 1; }

/* It hums what it has, one after the other, for whoever is quiet beside it, and after that, as long as it has room for more,
 * the note of the fire that he has brought along: so it answers before anybody has sung to it. With the third note all of
 * them ring. */
static void chime_think(struct Beast* b){
  int n = notes_of(b);
  b->d = num_toward(b->d, 0, 3);
  if (b->state != CHIME_RINGS){
    int along = b->state == CHIME_WAITS && b->far < HUM_ALONG && !has_note(b, saved.hue);
    if (n + along == 0 || b->far >= HUM_NEAR || b->age % HUMS || is_fought_at(b)) return;
    int k = b->age / HUMS % (n + along);
    if (k < n) hum(b, chime_hue(b, k), 60);
    else hum(b, saved.hue, 90);
    return;
  }
  int k = b->timer / CHORD_TICKS - 1;
  if (b->timer % CHORD_TICKS) return;
  if (k >= 0 && k < CHORD) hum(b, chime_hue(b, k), 200);
  if (k <= CHORD) return;
  for (int i = 0; i < CHORD; i++){
    hum(b, chime_hue(b, i), 240);
    sound_play(SFX_BELL, 150, foes_note(chime_hue(b, i)) * 3 / 4);
    spark_fire(SPARK_GLINT, b->x, b->y, 24, 700, 0, -300, chime_hue(b, i));
  }
  game_do(b->thing);
  mote_embers(b->x, b->y, b->e);
  b->spent = 1;
  beast_go(b, CHIME_SUNG);
}

/* Fire of a hue it has not got yet is another note. */
static int chime_struck(struct Beast* b, int points, int hue, int x, int y){
  if (points <= LINGERS || b->state != CHIME_WAITS || b->timer < ONE_NOTE || hue >= HUES) return 0;
  int n = notes_of(b);
  int has = has_note(b, hue);
  b->timer = 0;
  hum(b, hue, 210);
  if (has) return 0;
  if (n == 0) b->a = hue + 1;
  else if (n == 1) b->b = hue + 1;
  else b->c = hue + 1;
  if (n == CHORD - 1) beast_go(b, CHIME_RINGS);
  return 0;
}

#define HOUSE_HALF 14                /* cells: its house from the middle to either side, */
#define HOUSE_TOP 20                 /* up, */
#define HOUSE_FLOOR 29               /* and down to the ground: whoever stands before it hits it as well */
/* Not in a fight, or it would catch what is meant for somebody else. */
static int chime_touches(struct Beast* b, int x, int y, int r){
  return !is_fought_at(b) && num_abs(x - b->x) < (HOUSE_HALF << 8) + r && y - b->y > -(HOUSE_TOP << 8) - r && y - b->y < (HOUSE_FLOOR << 8) + r;
}

/* What key E says beside it. */
static char* chime_use(struct Beast* b, int now){
  return tells(now, b->state == CHIME_SUNG ? "A splinter that broke off when they carved the others. They were sorry, and built it this house. Now it sings again." :
                    notes_of(b) ? "A splinter in a little house. It hums, and stops, and seems to try to remember how it goes on." :
                    "A splinter in a little house. It hums along with whoever stands before it.");
}

#define SILL 15                      /* cells below its middle: there its beads lie */
#define BEAD_APART 8
#define BEAD_SIZE 150                /* of those on doors, 256 */
/* The house and the stone in it are painted on the wall: here are the light that it hums with, and a bead for each note. */
static void chime_draw(struct Beast* b){
  int n = notes_of(b);
  if (b->d > 12){
    skin_open();
    skin_limb(b->x, b->y + 2200, 700, b->x, b->y - 1500, 330, SKIN_FIRE(b->f, 2 + b->d / 64));
    skin_close(0);
    fire_lamp(b->x, b->y, 13, b->f, b->d * 4);
  }
  for (int i = 0; i < CHORD; i++)
    glass_bead(b->x + ((i - 1) * BEAD_APART << 8), b->y + (SILL << 8), i < n ? chime_hue(b, i) : -1, i < n, BEAD_SIZE);
}

/* Make both known as kinds of creatures. */
void song_init(void){
  struct Kind* k = beast_kind("horn", 99, 14 << 8, 0, horn_think, horn_draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_BOSS;
  k->begin = horn_begin;
  k->struck = horn_struck;
  k->touches = horn_touches;
  k->use = horn_use;
  k->top = 40;
  k = beast_kind("chime", 99, HOUSE_HALF << 8, 0, chime_think, chime_draw);
  k->flags = KIND_CALM | KIND_HIDDEN | KIND_BOSS;
  k->begin = chime_begin;
  k->struck = chime_struck;
  k->touches = chime_touches;
  k->use = chime_use;
  k->top = 28;
}
