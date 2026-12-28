/* What is played and hummed in the sandbox, and when (sand.h).
 *
 * Music comes and goes: a piece for the place and the hour plays for some minutes, then there
 * is silence for as long again, in which one hears the wind and the water. It changes at once
 * only when one has gone somewhere quite different. The room around one, small, stony or none
 * at all, is felt out by looking at a few blocks in every tick. */
#include "game.h"
#include "sand.h"

/* Where one is, as far as the music cares. */
#define MOOD_DAY 0
#define MOOD_NIGHT 1
#define MOOD_CAVE 2
#define MOOD_DEEP 3
#define MOOD_WATER 4
#define MOOD_HIGH 5
#define MOOD_HOLLOW 6
#define MOOD_EDGE 7
#define MOODS 8
struct Mood {
  short piece;
  short layers;
};
static struct Mood moods[MOODS] = {
  {MUSIC_ISLAND, 0x1F}, {MUSIC_ISLAND, 0x01}, {MUSIC_UNDERWOOD, 0x03}, {MUSIC_OBSIDIAN, 0x03},
  {MUSIC_STILL_SEA, 0x07}, {MUSIC_DRIFT, 0x0F}, {MUSIC_EMBER, 0x07}, {MUSIC_RIND, 0x0F}};

#define PLAYS 9600                   /* ticks a piece goes on: 160 seconds */
#define RESTS 10800                  /* and the silence after it */
#define SETTLES 420                  /* so long one has to be somewhere else until the music follows */
#define CAVE_DEEP 24                 /* below this height the rock is dark */
#define HIGH 92
static int mood = -1;
static int wants;                    /* the mood of where one is now, and for how long */
static int wants_for;
static int phase;                    /* ticks since the piece has begun */

/* What the blocks around say, each 0 .. 4096, going up and down slowly. */
static int roof;                     /* there is something over one's head */
static int stone;                    /* and the walls are of stone */
static int water;                    /* it runs somewhere near */
static int fire;
static int room = -1;

static int mood_here(void){
  if (win_realm == SB_HOLLOW) return MOOD_HOLLOW;
  if (win_realm == SB_EDGE) return MOOD_EDGE;
  if (pl.wet == 2) return MOOD_WATER;
  int y = pl.y >> FIX_SHIFT;
  if (roof > 3000 && stone > 1200) return y < CAVE_DEEP ? MOOD_DEEP : MOOD_CAVE;
  if (y > HIGH) return MOOD_HIGH;
  return sky_night() > 128 ? MOOD_NIGHT : MOOD_DAY;
}

/* Look at a few places around the player. */
static void feel_around(void){
  int px = pl.x >> FIX_SHIFT;
  int py = (pl.y + FIX_ONE) >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  int over = 0;
  for (int k = 1; k < 26 && !over; ++k){
    int type = world_get(px, py + k, pz);
    over = (g_blocks[type].flags & BF_SOLID) && !(g_blocks[type].flags & BF_CLIMB);
  }
  roof += ((over ? 4096 : 0) - roof) >> 6;
  int stony = 0;
  int runs = 0;
  int burns = 0;
  for (int k = 0; k < 12; ++k){
    int x = px + fx_random(&g_seed, 15) - 7;
    int y = py + fx_random(&g_seed, 9) - 4;
    int z = pz + fx_random(&g_seed, 15) - 7;
    int type = world_get(x, y, z);
    stony += g_blocks[type].dig >= DIG_STONE;
    runs += type == BLOCK_FALL || type == BLOCK_SPRING;
    burns += type == BLOCK_LAVA || type == BLOCK_EMBER || type == BLOCK_KILN;
  }
  stone += (stony * 341 - stone) >> 6;
  water += ((runs ? 4096 : 0) - water) >> 5;
  fire += ((burns ? 4096 : 0) - fire) >> 5;
}

void sound_begin(void){
  mood = -1;
  wants_for = 0;
  roof = 0;
  stone = 0;
  water = 0;
  fire = 0;
  room = -1;
  audio_music(MUSIC_NONE);
}

void sound_tick(void){
  feel_around();
  if (guard_plays()){
    /* When it is over there is silence, and then whatever belongs to the place. */
    mood = -1;
    wants_for = 0;
    return;
  }
  int now = mood_here();
  if (now != wants){
    wants = now;
    wants_for = 0;
  }
  wants_for += 1;
  phase += 1;
  if (wants != mood && wants_for > SETTLES){
    /* Out of a silence music does not begin at once; into another mood it does. */
    mood = wants;
    phase = 0;
    audio_music(moods[mood].piece);
    audio_layers(moods[mood].layers);
  } else if (mood >= 0 && phase == PLAYS) audio_music(MUSIC_NONE);
  else if (mood >= 0 && phase > PLAYS + RESTS){
    phase = 0;
    audio_music(moods[mood].piece);
    audio_layers(moods[mood].layers);
  }
  if (g_ticks % 32) return;
  int in = win_realm != SB_SURFACE ? ROOM_RIND : roof < 2200 ? (pl.y >> FIX_SHIFT > HIGH ? ROOM_DRIFT : ROOM_ISLAND) : stone > 1200 ? ROOM_UNDERWOOD : ROOM_SMALL;
  if (in != room){
    room = in;
    audio_room(in);
  }
  audio_hum(HUM_WATER, water * 150 >> 12);
  audio_hum(HUM_FIRE, fire * 170 >> 12);
}
