/* What the seven of the Choir sing together; stratum6.h. Main process.
 *
 * It is one thread of sound from wall to wall, and it swings as a string does: in arches, between places where it lies
 * still. Whoever is under an arch when the song comes is hit by it. Where the thread lies still the salt in the air
 * gathers and sinks to the ground, as sand does on a plate that sounds, and nobody is hurt there.
 *
 * Every song is meant for Wick: the crown of one arch is where he stands when it begins. So the next quiet place is
 * equally far from him wherever he is, on one side at least, and on both unless a wall is near. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "flame.h"
#include "sound.h"
#include "stratum6.h"

#define ARCH_HIGH 66                 /* cells from the thread at rest up to a crown */
#define THREAD_UP 5                  /* cells above the ground at which it rests */
#define QUIET 14                     /* cells to either side of a place in which it lies still */
#define LOUD 14                      /* ticks for which it swings with all its force, */
#define FADES 12                     /* and for which it comes to rest */
#define SONG_HARM 12
/* The song that is on its way, or sounds. */
struct Arcade {
  int time;                          /* ticks since it began */
  int warns;                         /* and until it hurts */
  int hue;
  int crown;                         /* the middle of the arch that is meant for Wick, cells */
  int wide;                          /* cells from crown to crown; 0: no song */
  int left;                          /* the walls and the ground, cells */
  int right;
  int floor;
  int number;                        /* see foes_sees */
};
static struct Arcade arcade;

void arcade_clear(void){ arcade.wide = 0; }

int arcade_rests(void){ return !arcade.wide; }

void arcade_begin(int left, int right, int floor, int hue, int wide, int warns){
  arcade.time = 0;
  arcade.warns = warns;
  arcade.hue = hue;
  arcade.crown = wick.x >> 8;
  arcade.wide = wide;
  arcade.left = left;
  arcade.right = right;
  arcade.floor = floor;
  arcade.number = foes_number();
}

/* How high the thread can rise at a place, cells: nothing where it lies still, most at a crown. */
static int rises(int x){
  int off = num_abs(num_abs(x - arcade.crown) % arcade.wide - arcade.wide / 2) - QUIET;
  if (off <= 0) return 0;
  return num_sin(off * (TURN / 4) / (arcade.wide / 2 - QUIET)) * ARCH_HIGH >> 12;
}

/* Is a place, 1/256 cells, below an arch? */
static int is_under(int x, int y){
  int high = rises(x >> 8);
  return high > 0 && y >> 8 > arcade.floor - THREAD_UP - high;
}

/* The nearest place to x, cells, at which the thread lies still between the walls. */
static int still_near(int x){
  int best = -1;
  int k = (arcade.left - arcade.crown) / arcade.wide - 1;
  for (int at = arcade.crown + k * arcade.wide + arcade.wide / 2; at < arcade.right; at += arcade.wide)
    if (at > arcade.left + QUIET / 2 && at < arcade.right - QUIET / 2 && (best < 0 || num_abs(at - x) < num_abs(best - x))) best = at;
  return best;
}

/* While it comes the salt in the air sinks where it is quiet. When it is there it shakes the hall, and what lies loose under
 * the arches hops. */
void arcade_tick(void){
  struct Arcade* a = &arcade;
  if (!a->wide) return;
  a->time++;
  int since = a->time - a->warns;
  if (since < LOUD){
    int at = a->crown + a->wide / 2 + (scene->view.x + SCREEN_W / 2 - a->crown) / a->wide * a->wide;
    for (int k = -2; k < 2; k++){
      int x = at + k * a->wide;
      if (x < a->left || x > a->right) continue;
      spark_add(SPARK_FLAKE, (x << 8) + num_spread(QUIET * 200), a->floor - 10 - num_random(ARCH_HIGH) << 8, 0, 90 + num_random(120), 30, skin_tone[SKIN_WHITE], 1 + (num_random(3) == 0));
    }
  }
  if (since == 0){
    game_shake(1700);
    game_flash(36);
    sound_play(SFX_CHOIR, 256, foes_note(a->hue));
    sound_play(SFX_BLAST_SMALL, 120, 200);
  }
  if (since >= 0 && since < LOUD){
    if (is_under(wick.x, wick.y) && flame_hurt(SONG_HARM, wick.x, a->floor << 8)) foes_wound(wick.x, a->floor << 8, a->hue);
    for (int k = 0; k < 2; k++){
      int x = scene->view.x + num_random(SCREEN_W);
      int high = x > a->left && x < a->right ? rises(x) : 0;
      if (high < ARCH_HIGH / 3) continue;
      scene_edit(EDIT_DIG, x, a->floor - 3, 4, num_spread(3), -6);
      spark_fire(SPARK_GLINT, x << 8, a->floor - num_random(high) << 8, 2, 500, 0, -200, a->hue);
    }
  }
  if (since > LOUD + FADES) a->wide = 0;
}

/* One point of the thread or of an arch, if it is between the walls. */
static void bead(int x, int up, int size, int tone){
  scene_speck(x << 8, arcade.floor - THREAD_UP - up << 8, size, fire_tone(arcade.hue, tone));
}

#define PILLAR 3                     /* cells between two grains in the light of a quiet place */
/* The arches as far as they will reach, in points, from the beginning on. In them the thread, which swings wider and wider;
 * and light and falling salt where it lies still. */
void arcade_draw(void){
  struct Arcade* a = &arcade;
  if (!a->wide) return;
  int since = a->time - a->warns;
  int from = num_max(scene->view.x, a->left);
  int to = num_min(scene->view.x + SCREEN_W, a->right);
  int loud = since >= 0 && since < LOUD;
  /* 0..256: how far it swings out */
  int swings = since < 0 ? 30 + a->time * a->time / a->warns * 90 / a->warns : loud ? 256 : num_max(0, 256 - (since - LOUD) * 256 / FADES);
  int comes = num_min(a->time * 6 / a->warns, 5);
  int beat = loud ? since * 170 : a->time * (22 + a->time / 3);
  for (int x = from + 2 & ~3; x < to; x += 4){
    int high = rises(x);
    if (!high){
      /* It lies there without moving, white. */
      scene_speck(x << 8, a->floor - THREAD_UP << 8, 2, fire_tone(HUE_MAGNESIUM, 3 + comes / 2));
      continue;
    }
    int out = num_abs(num_sin(beat)) * swings >> 12;
    bead(x, high * out >> 8, loud ? 3 : 2, loud ? 7 : 3 + comes / 2);
    if (loud){
      bead(x, high * num_abs(num_sin(beat + 170)) >> 12, 2, 6);
      bead(x, high * num_abs(num_sin(beat + 340)) >> 12, 2, 5);
    }
    /* The points of its arch run upwards. */
    if (loud || ((x >> 2) + (x < a->crown ? -a->time : a->time) / 4 & 3) < 2) bead(x, high, loud ? 3 : 2, loud ? 6 : 1 + comes);
  }
  int at = still_near(wick.x >> 8);
  for (int k = -1; k <= 1; k++){
    int x = at + k * a->wide;
    if (at < 0 || x < a->left || x > a->right || since > LOUD) continue;
    fire_lamp(x << 8, a->floor - 16 << 8, 20, HUE_MAGNESIUM, 300 + comes * 110);
    for (int up = 0; up < ARCH_HIGH; up += PILLAR){
      int n = up * 37 + x & 63;
      int sinks = (a->time * (3 + (n & 3)) >> 2) % PILLAR;
      scene_speck((x - QUIET / 2 + n % QUIET) << 8, a->floor - THREAD_UP - up + sinks << 8, 257, fire_tone(HUE_MAGNESIUM, num_max(1, 2 + comes / 2 - up / 24)));
    }
  }
}

int arcade_danger(int x, int y, int ticks){
  struct Arcade* a = &arcade;
  int then = a->time + ticks - a->warns;
  return a->wide && foes_sees(a->number, a->time) && then >= 0 && then < LOUD && is_under(x, y) ? SONG_HARM : 0;
}

int arcade_still(int x){ return arcade.wide && arcade.time < arcade.warns + LOUD && foes_sees(arcade.number, arcade.time) ? still_near(x) : -1; }
