/* Bits of flame and embers lying about; see mote.h. */
#include "plat.h"
#include "num.h"
#include "world.h"
#include "grip.h"
#include "skin.h"
#include "scene.h"
#include "fire.h"
#include "spark.h"
#include "game.h"
#include "flame.h"
#include "sound.h"
#include "mote.h"

#define MOTES 90
/* One of them, at rest or on its way. Places in 1/256 cells, speeds per tick. */
struct Mote {
  int life;                          /* ticks left; 0 is a free place */
  int age;
  int kind;
  int x;
  int y;
  int vx;
  int vy;
};
static struct Mote motes[MOTES];
static int next;
static int row;                      /* picked up in quick succession: the sound climbs */
static int row_time;

#define CALL_LASTS 900
#define CALL_WAITS 130               /* the first of those ticks, in which they lie where they fell */
#define CALL_SPEED 2600              /* 1/256 cells a tick */
static int called;                   /* ticks left */

void mote_clear(void){
  for (int i = 0; i < MOTES; i++) motes[i].life = 0;
  row = 0;
  called = 0;
}

void mote_call(void){ called = CALL_LASTS; }

void mote_add(int kind, int x, int y, int count){
  while (count-- > 0){
    for (int i = 0; i < MOTES; i++){
      next = next + 1 < MOTES ? next + 1 : 0;
      if (!motes[next].life) break;
    }
    struct Mote* m = &motes[next];
    m->life = kind == MOTE_FLAME ? 900 : 3600;
    m->age = 0;
    m->kind = kind;
    m->x = x;
    m->y = y;
    m->vx = num_spread(560);
    m->vy = -num_random(700) - 160;
  }
}

#define EMBERS_MOST 12               /* single ones at once: the rest comes as coals of five */
int mote_embers(int x, int y, int worth){
  if (WORN(TALLY_WENNA)) worth += (worth + 1) / 2;
  int coals = num_max(worth / 8, (worth - EMBERS_MOST + 4) / 5);
  mote_add(MOTE_COAL, x, y, coals);
  mote_add(MOTE_EMBER, x, y, worth - coals * 5);
  return worth;
}

/* Wick has touched it: it is worth something and gone. */
static void take(struct Mote* m){
  row = row_time > 0 ? num_min(row + 1, 12) : 0;
  row_time = 40;
  if (m->kind == MOTE_FLAME){
    flame_gain(4);
    sound_play(SFX_MOTE, 150, 256 + row * 21);
  } else {
    saved.embers += m->kind == MOTE_COAL ? 5 : 1;
    sound_play(SFX_EMBER, 120, 256 + row * 14);
  }
  spark_fire(SPARK_EMBER, m->x, m->y, 3, 200, 0, 0, m->kind == MOTE_FLAME ? saved.hue : HUE_CARBON);
  m->life = 0;
}

/* Is it water there? */
static int is_wet(int x, int y){
  int mat = CELL_MAT(world_at(x >> 8, y >> 8));
  return mat == WATER || mat == GLOW;
}

#define FLOATS 16                    /* 1/256 cells per tick and tick */
void mote_tick(void){
  int pull = (WORN(TALLY_ANSA) ? 130 : 46) << 8;
  if (called > 0 && --called < CALL_LASTS - CALL_WAITS) pull = 4000 << 8;
  if (row_time > 0) row_time--;
  for (int i = 0; i < MOTES; i++){
    struct Mote* m = &motes[i];
    if (!m->life) continue;
    m->life--;
    m->age++;
    if (m->kind == MOTE_FLAME) flame_offer(m->x >> 8, m->y >> 8);          /* an ember is led to it */
    int dx = wick.x - m->x;
    int dy = wick.y - m->y;
    int far = num_max(num_abs(dx), num_abs(dy));
    if (far < 1700 && m->age > 8){
      take(m);
      continue;
    }
    if (far < pull && m->age > 22){
      /* Faster the closer it is. */
      int l = num_length(num_clamp(dx, -30000, 30000), num_clamp(dy, -30000, 30000)) + 1;
      int v = num_min(500 + (pull - far) / 16, CALL_SPEED);
      m->vx += (dx * v / l - m->vx) / 6;
      m->vy += (dy * v / l - m->vy) / 6;
      m->x += m->vx;
      m->y += m->vy;
      continue;
    }
    /* A bit of flame is lighter than water: it comes up and floats, where Wick can get at it. */
    int floats = m->kind == MOTE_FLAME && is_wet(m->x, m->y);
    m->vy += floats ? -FLOATS : m->kind == MOTE_FLAME ? 12 : 34;
    m->vx -= m->vx >> 5;
    m->vy -= m->vy >> 5;
    int x = m->x + m->vx;
    int y = m->y + m->vy;
    if (grip_firm(x, m->y)){
      m->vx = -m->vx / 2;
      x = m->x;
    }
    if (grip_firm(x, y)){
      m->vy = -m->vy / 3;
      y = m->y;
      if (grip_firm(m->x, m->y)) y -= 256;             /* buried: rises */
    }
    m->x = x;
    m->y = y;
  }
}

void mote_draw(void){
  int lamps = 5;
  for (int i = 0; i < MOTES; i++){
    struct Mote* m = &motes[i];
    if (!m->life || !game_near(m->x, m->y, 4)) continue;
    if (m->life < 120 && m->life & 4) continue;
    int beat = num_sin((m->age * 20 + i * 90) & 1023) >> 10;             /* -4 .. 4 */
    if (m->kind == MOTE_FLAME){
      scene_speck(m->x, m->y, 3 + SPARK_ADD, fire_tone(saved.hue, 5 + (beat > 0)));
      scene_speck(m->x, m->y - 256, 1, fire_tone(saved.hue, 7));
      if (lamps-- > 0) fire_lamp(m->x, m->y, 6, saved.hue, 420 + beat * 20);
    } else {
      int big = m->kind == MOTE_COAL;
      scene_speck(m->x, m->y, 2 + big + SPARK_ADD, fire_tone(HUE_CARBON, 3 + (beat > 1)));
      scene_speck(m->x, m->y, 1, fire_tone(HUE_CARBON, 6));
    }
  }
}
