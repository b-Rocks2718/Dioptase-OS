/* The Eclipse, over the disc of the Edge: the last guardian (s_guard.h).
 *
 * It is not beaten by striking it. It has eight lights, dark ones, in the colours of the eight
 * hearts, and takes them up one after the other: the air turns that colour, it strikes as the
 * guardian of that heart did, and the light itself comes down to the disc, to a place that only
 * the power of that heart leads to. Up a root, under water, into the wind, by lightning, by the
 * sound of a bell, through fire, from lamp to lamp, through a wall. A light that has been struck
 * enough is back in the ring and burns. What the places are made of is changed for their time only.
 *
 * When all eight burn it gets dark, some of them go out again, and for a minute everything comes
 * two and two: a light that lies on the disc is lit by one blow, and a blow that hits the player
 * puts one out. But morning comes: every nine seconds one of them, from the left, burns for good, so
 * that one sees how far it is. When all of them burn it falls, and s_end.c goes on.
 *
 * sb.lights keeps which of them burn, so that nobody has to do all of it again: whoever dies
 * begins with those they had, less one. The order comes from the seed of the world.
 *
 * All places here are measured from the middle of the disc, in 16.16 blocks, so that the window may
 * move under them; only zones and parts are in the window. */
#include "s_guard.h"
#include "s_end.h"
#include "s_ui.h"
#include "icons.h"
#include "air.h"
#include "terra.h"

#define BLOCKS(n) ((n) * FIX_ONE)

/* What it is doing. */
#define AT_REST 0                    /* between two lights */
#define AT_LIGHT 1                   /* a light is down */
#define AT_FLIGHT 2                  /* it has been struck enough and flies back */
#define AT_DARK 3
#define AT_ALL 4                     /* everything at once */
static int at;
static int at_time;
static int colour;                   /* HEART_*: the light it is about */
static unsigned char order[8];
static int idle;                     /* ticks since the player has last come further */
static int need;                     /* what the light still stands */
static int visits;                   /* so many places it has still to be struck at */
static int found;                    /* the violet one has been shown by a bell: now it stays to be seen */
static int flash;                    /* how white the picture is, when a light is won */
static int place_x;                  /* where the place stands that belongs to it, */
static int place_z;
static int place_way;
static int fly;                      /* ticks since it has set off for another place, 0: that is long ago; */
static int fly_x;                    /* and from where */
static int fly_y;
static int fly_z;
#define FLY_LONG 50                  /* ticks it takes, */
#define FLY_SEEN 190                 /* and for which one sees which way it has gone */
static int moving;                   /* ticks since it has left for another place, 0: it stays */
static int next_blow;                /* ticks until it strikes again */
static int blows_done;
static int turn;                     /* of the ring */
static int turns_by;
static int ball_y;                   /* its middle, over the floor */
static int health_then;

/* The place of the light. */
static int key_x;
static int key_z;
static int key_y;
static int key_way;                  /* from the middle of the disc to it */
static int raised;                   /* rows of the place that stand, 0 .. ROWS */
static int raising;                  /* 1 it comes, -1 it goes, 0 it is as it is to be */
static int passes;
#define PLACE 7                      /* blocks from its middle to its rim */
#define NEST 4                       /* so high over the disc stands the green one */
#define WALLED 4                     /* and so far from the black one its wall: with room to turn in there */
#define ROWS 15
#define PLACE_LOW -1
#define PLACE_HIGH 9

#define KEY_LIFE 60                  /* at each of its places */
#define KEY_VISITS 2
#define KEY_HALF 44000
#define KEY_TALL 180000
#define HINT_AFTER 480               /* ticks in which nothing has come of it */
#define NEAR_HALF 30000              /* half of what else can be hit */

/* Small lights on the disc in the last minute. */
#define LYING 3
struct Lies {
  int hue;                           /* HEART_*, or -1 */
  int x;
  int z;
  int time;
};
static struct Lies lies[LYING];
#define HELD_EACH 540                /* ticks: after so many one more light burns that nothing puts out */
#define DARK_LONG 220

static short tones[8] = {0x6E8, 0xF95, 0xFFF, 0x5DF, 0xF7B, 0x55F, 0xDAF, 0xB79};
static int airs[8] = {0x1C4A26, 0x123A70, 0x8090A0, 0x6A5818, 0x4A2470, 0x6A1C10, 0x6A3C5C, 0x120C1C};

/* ---- what is asked from outside ---- */

int eclipse_height(void){ return ball_y; }
void eclipse_turns(int by){ turn = turn + by & ANGLE_MASK; }
int eclipse_tone(int heart){ return tones[heart]; }

/* In the dark and in the last minute all eight have been won, and sb.lights says so, whatever happens
 * then; which of them burn at this moment is in `lit`, and those that no blow puts out in `held`. */
static int lit;
static int held;
static int burning(void){ return at == AT_DARK || at == AT_ALL ? lit : sb.lights; }

int eclipse_count(void){
  int n = 0;
  for (int i = 0; i < 8; ++i) n += burning() >> i & 1;
  return n;
}

/* The next one in the order that does not burn, or -1. */
static int next_light(void){
  for (int i = 0; i < 8; ++i) if (!(sb.lights >> order[i] & 1)) return order[i];
  return -1;
}

/* So many of the lights go out: those that were won last. Half of them, once they burn, stay: nobody
 * has to win those again. */
#define LIGHTS_KEPT 4
void eclipse_loses(int count){
  int won = 0;
  for (int i = 0; i < 8; ++i) won += sb.lights >> i & 1;
  int least = won >= LIGHTS_KEPT ? LIGHTS_KEPT : 0;
  for (int i = 7; i >= 0 && count && won > least; --i) if (sb.lights >> order[i] & 1){
    sb.lights &= ~(1 << order[i]);
    won -= 1;
    count -= 1;
  }
}

/* The eight pillars round the disc show which of them burn. Their light is a block of the land: it
 * is taken away and given back for this time only. */
void eclipse_pillars(int lit){
  static short lamps[8] = {BLOCK_LAMP_GREEN, BLOCK_LAMP_BLUE, BLOCK_LAMP_WHITE, BLOCK_LAMP_YELLOW, BLOCK_LAMP_VIOLET, BLOCK_LAMP_RED, BLOCK_LAMP_OPAL, BLOCK_LAMP_BLACK};
  for (int i = 0; i < 8; ++i){
    int X;
    int y;
    int Z;
    edge_light(i, &X, &y, &Z);
    int x = X - win_x;
    int z = Z - win_z;
    if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_W - 1) continue;
    int is = world_get(x, y, z);
    int want = lit >> i & 1 ? lamps[i] : BLOCK_NIGHTGLASS;
    /* What somebody has built there stays. */
    if (is != want && (is == lamps[i] || is == BLOCK_NIGHTGLASS)) set_passing(x, y, z, want);
  }
}

/* ---- the hall ---- */

void eclipse_column(int dx, int dz, int x, int z, unsigned char* col){
  if (dx * dx + dz * dz > 28 * 28 + 28) return;
  int now = world_get(x, guard.y - 1, z);
  int whole = (g_blocks[now].flags & BF_SOLID) && !(g_blocks[now].flags & BF_SHAPE);
  col[guard.y - 1] = (unsigned char)(whole ? now : BLOCK_VOIDSTONE);
  for (int y = guard.y; y < guard.y + 16; ++y) col[y] = BLOCK_AIR;
}

/* What stands at a place round the light of a colour while it is there, or -1: nothing of its own. */
static int place_block(int dx, int dy, int dz){
  int flat = dx * dx + dz * dz;
  int wide = fx_max(fx_abs(dx), fx_abs(dz));
  switch (colour){
  case HEART_GREEN:
    /* A nest in the air, with roots that hang down from it and do not reach. One that is called
     * from a dozen steps away, with the eyes on the light, leads right up to it as a ramp. */
    if (dy < 0) return flat <= 18 ? BLOCK_MOSS : -1;
    if (dy == NEST - 1) return flat <= 5 ? BLOCK_MOSS : flat <= 13 ? BLOCK_ROOT : -1;
    if ((dy == 2 && fx_abs(dx) == 2 && fx_abs(dz) == 2) || (dy == 1 && dx * dz == -4)) return BLOCK_ROOT;
    return -1;
  case HEART_BLUE:
    if (dy < 0) return flat <= 40 ? BLOCK_CORAL_BLUE : -1;
    return flat + dy * dy * 5 / 4 <= 38 ? BLOCK_WATER : -1;
  case HEART_WHITE:
    if (dy >= 0) return -1;
    for (int i = 0; i < 3; ++i){
      int ox = dx - (fx_cos(place_way + i * 1365 & ANGLE_MASK) * 5 + FIX_HALF >> FIX_SHIFT);
      int oz = dz - (fx_sin(place_way + i * 1365 & ANGLE_MASK) * 5 + FIX_HALF >> FIX_SHIFT);
      if (ox * ox + oz * oz <= 4) return BLOCK_CLOUD;
    }
    return -1;
  case HEART_YELLOW:
    if (dy >= 0 || flat > 49) return -1;
    return flat < 9 ? BLOCK_BRASS : ((dx + dz) & 3) == 0 ? BLOCK_COPPER_BLOCK : BLOCK_VERDIGRIS;
  case HEART_VIOLET: return dy < 0 && flat <= 49 && (dx * dx * 2 + dz * dz * 3 & 7) < 3 ? BLOCK_BELLSTONE : -1;
  case HEART_RED: return dy < 0 && flat <= 44 ? BLOCK_EMBERCRUST : -1;
  case HEART_OPAL:
    /* A piece that hangs in the air. */
    return (dy == 8 && wide <= 2) || (dy == 7 && wide <= 1) ? BLOCK_MARBLE : -1;
  case HEART_BLACK:
    if (dy < 0) return wide <= WALLED ? BLOCK_NIGHTGLASS : -1;
    return (dy < 5 && wide == WALLED) || (dy == 5 && wide <= WALLED) ? BLOCK_CLOTH_BLACK : -1;
  }
  return -1;
}

/* A row of the place in every tick, and once more from the start for what has been in somebody's
 * way. */
#define DRAINS 8                     /* ticks for a layer of the water that goes */
static void drains(void){
  int dy = 5 - raised;
  int mx = place_x >> FIX_SHIFT;
  int mz = place_z >> FIX_SHIFT;
  if (g_ticks % DRAINS) return;
  for (int dz = -PLACE; dz <= PLACE; ++dz) for (int dx = -PLACE; dx <= PLACE; ++dx){
    if (place_block(dx, dy, dz) < 0 || hall_get(mx + dx, dy, mz + dz) == hall_was(mx + dx, dy, mz + dz)) continue;
    hall_put(mx + dx, dy, mz + dz, hall_was(mx + dx, dy, mz + dz));
    if (((dx + dz) & 3) == 0) spark(guard.x + place_x + dx * FIX_ONE, guard.floor + (dy + 1) * FIX_ONE, guard.z + place_z + dz * FIX_ONE, dx * 500, 2600, dz * 500, 0xFDA, 30, 5);
  }
  raised += 1;
  if (dy >= 0) return;
  raised = 0;
  raising = 0;
}

static void place_tick(void){
  if (!raising) return;
  /* One sees the water sink before it is gone. */
  if (raising < 0 && colour == HEART_BLUE){
    drains();
    return;
  }
  int mx = place_x >> FIX_SHIFT;
  int mz = place_z >> FIX_SHIFT;
  int dz = raised - PLACE;
  for (int dx = -PLACE; dx <= PLACE; ++dx) for (int dy = PLACE_LOW; dy <= PLACE_HIGH; ++dy){
    int type = place_block(dx, dy, dz);
    if (type < 0) continue;
    int is = hall_get(mx + dx, dy, mz + dz);
    int want = raising > 0 ? type : hall_was(mx + dx, dy, mz + dz);
    if (is == want) continue;
    hall_put(mx + dx, dy, mz + dz, want);
    if (((dx + dy) & 3) == 0) dust(guard.X - win_x + mx + dx, guard.y + dy + (dy < 0), guard.Z - win_z + mz + dz, raising > 0 ? type : is, 1);
  }
  raised += 1;
  if (raised < ROWS) return;
  raised = 0;
  passes += 1;
  if (passes < 2) return;
  passes = 0;
  raising = 0;
}

static void place_to(int up){
  raising = up;
  raised = 0;
  passes = 0;
}

/* ---- its blows ----
 *
 * One of each guardian, larger: the one by which everybody knows it. The name of the zone is the
 * heart, HIGH more for the ring at the height of the head. */

#define HIGH 8
#define HARM 9

/* Hands that come one after the other, each to where the player is by then. */
static int hands_left;
static int hands_wait;

static void lane(int name, int x, int z, int yaw, int from, int to, int wide, int sign, int lasts){
  /* Thorns do not reach whoever is on their way up. */
  struct Zone* n = zone_new(ZONE_LANE, name, x, z, guard_ticks(sign), lasts, HARM, 7600);
  n->r0 = from;
  n->r = to;
  n->half = wide;
  n->yaw = yaw & ANGLE_MASK;
  if (name == HEART_GREEN) n->high = 90000;
}

static void disc(int name, int x, int z, int wide, int sign, int lasts){
  guard_inside(&x, &z, guard.wide + BLOCKS(1));
  struct Zone* n = zone_new(ZONE_DISC, name, x, z, guard_ticks(sign), lasts, HARM, 7600);
  n->r = wide;
}

static void ring(int x, int z, int high){
  struct Zone* n = zone_new(ZONE_RING, HEART_VIOLET + (high ? HIGH : 0), x, z, guard_ticks(54), 170, HARM, 6400);
  n->r0 = BLOCKS(1);
  n->r = guard.wide * 2;
  n->half = 24000;
  n->speed = 17000;
  if (high){
    n->low = BODY_HEIGHT + 9000;
    n->high = n->low + FIX_ONE;
    n->shown = 0;
  } else n->high = 34000;
}

static void blow(int which){
  int to = guard_way(pl.x, pl.z);
  int a = guard_random(ANGLE_COUNT);
  switch (which){
  case HEART_GREEN:
    for (int i = -1; i < 2; ++i) lane(HEART_GREEN, guard.x, guard.z, to + i * 420, BLOCKS(2), guard.wide + BLOCKS(1), 64000, 58, 24);
    audio_effect(SFX_ROOT_GROW, 220);
    break;
  case HEART_BLUE:
    for (int i = 0; i < 6; ++i) disc(HEART_BLUE, pl.x + fx_mul(fx_cos(a), (i - 2) * 200000), pl.z + fx_mul(fx_sin(a), (i - 2) * 200000), 108000, 42 + i * 11, 14);
    audio_effect(SFX_WHALE_BREACH, 150);
    break;
  case HEART_WHITE:
    for (int i = -1; i < 2; ++i) lane(HEART_WHITE, pl.x + fx_mul(fx_cos(a), -BLOCKS(16)) - fx_mul(fx_sin(a), i * 340000), pl.z + fx_mul(fx_sin(a), -BLOCKS(16)) + fx_mul(fx_cos(a), i * 340000), a, 0, BLOCKS(32), 62000, 52, 16);
    audio_effect(SFX_WING_CRY, 220);
    break;
  case HEART_YELLOW:
    for (int i = 0; i < 2; ++i){
      struct Zone* n = zone_new(ZONE_SWEEP, HEART_YELLOW, guard.x, guard.z, guard_ticks(60), 230, HARM, 6000);
      n->r0 = BLOCKS(1);
      n->r = guard.wide + BLOCKS(2);
      n->half = 22000;
      n->yaw = to + 1024 + i * 2048 & ANGLE_MASK;
      n->speed = blows_done & 1 ? 9 : -9;
      n->high = 36000;
    }
    audio_effect(SFX_EEL_ZAP, 220);
    break;
  case HEART_VIOLET:
    {
      int x = guard.x + (at == AT_LIGHT ? key_x : 0);
      int z = guard.z + (at == AT_LIGHT ? key_z : 0);
      ring(x, z, blows_done & 1);
      sound_at(blows_done & 1 ? SFX_BELL_6 : SFX_BELL_0, x, guard.floor, z, 255);
    }
    break;
  case HEART_RED:
    for (int i = 0; i < 5; ++i) disc(HEART_RED, pl.x + (i ? fx_mul(fx_cos(a + i * 1024 & ANGLE_MASK), 260000) : 0), pl.z + (i ? fx_mul(fx_sin(a + i * 1024 & ANGLE_MASK), 260000) : 0), 126000, 56 + i * 9, 8);
    audio_effect(SFX_SLAG_THROWS, 220);
    break;
  case HEART_OPAL:
    for (int i = 0; i < 3; ++i){
      int yaw = a + i * 683 & ANGLE_MASK;
      lane(HEART_OPAL, pl.x - fx_mul(fx_cos(yaw), BLOCKS(18)), pl.z - fx_mul(fx_sin(yaw), BLOCKS(18)), yaw, 0, BLOCKS(36), 40000, 58, 12);
    }
    audio_effect(SFX_SPINDLE_EYE, 230);
    break;
  case HEART_BLACK:
    hands_left = 3;
    hands_wait = 0;
    break;
  }
  blows_done += 1;
}

static void follow_tick(void){
  /* Behind the black wall it is still: one sees nothing in there of what comes. */
  if (at == AT_LIGHT && colour == HEART_BLACK && !moving && at_time > 60 && guard_far(guard.x + key_x, guard.z + key_z) < BLOCKS(WALLED)){
    hands_left = 0;
    zones_clear();
    return;
  }
  if (!hands_left) return;
  if (hands_wait > 0){
    hands_wait -= 1;
    return;
  }
  disc(HEART_BLACK, pl.x + pl.vx * 14, pl.z + pl.vz * 14, 116000, 40, 12);
  sound_at(SFX_GLOOM_SIGN, pl.x, pl.y, pl.z, 200);
  hands_wait = 27;
  hands_left -= 1;
}

/* What a blow does in the tick in which it comes: how it sounds, and how the ground feels it. */
static void blows_land(void){
  for (int i = 0; i < ZONES; ++i){
    struct Zone* n = &zones[i];
    if (!n->shape || n->time != n->sign) continue;
    static short sounds[8] = {SFX_GNAWER_BREAK, SFX_WHALE_BREACH, SFX_WING_DIVE, SFX_SPARK, SFX_LISTENER_ECHO, SFX_CLOD_SLAM, SFX_SPINDLE_BOLT, SFX_GLOOM_DART};
    /* The water would heave six times in a second. */
    static int heaved;
    if (n->name != HEART_BLUE || g_ticks - heaved > 60 || g_ticks < heaved){
      sound_at(sounds[n->name & 7], n->x, guard.floor, n->z, 220);
      if (n->name == HEART_BLUE) heaved = g_ticks;
    }
    guard_shake(n->name == HEART_RED ? 14 : 7);
    if (n->name == HEART_RED) spark_burst(n->x, guard.floor + 9000, n->z, 0x4AF, 14, 6000, 6);
    if (n->name == HEART_BLUE) spark_burst(n->x, guard.floor + 9000, n->z, 0xFDA, 12, 8000, 5);
  }
}

/* ---- a light comes down ---- */

/* Where: on the other side of the disc from the player, or half way round if they stand in the
 * middle, and never where they stand. */
static void choose_place(void){
  int way = guard_out(pl.x, pl.z) > BLOCKS(5) ? guard_way(pl.x, pl.z) + 1500 + guard_random(1100) : guard_random(ANGLE_COUNT);
  key_way = way & ANGLE_MASK;
  int far = colour == HEART_YELLOW ? BLOCKS(8) : BLOCKS(14);
  key_x = (fx_mul(fx_cos(key_way), far) & ~FIX_MASK) + FIX_HALF;
  key_z = (fx_mul(fx_sin(key_way), far) & ~FIX_MASK) + FIX_HALF;
  static int heights[8] = {BLOCKS(NEST), BLOCKS(2), BLOCKS(8), 440000, 20000, 8000, BLOCKS(9), 8000};
  key_y = heights[colour];
}

/* The two shards that the lightning goes over, and the two false ones of the opal: so far from the
 * light, and so high. */
static void beside(int i, int* x, int* y, int* z){
  if (colour == HEART_YELLOW){
    /* From the outside inwards. */
    int far = i == 1 ? 590000 : 300000;
    *x = key_x + fx_mul(fx_cos(key_way), far);
    *z = key_z + fx_mul(fx_sin(key_way), far);
    *y = i == 1 ? 0 : 200000;
    return;
  }
  int a = key_way + (i == 1 ? 700 : -700) & ANGLE_MASK;
  *x = fx_mul(fx_cos(a), BLOCKS(14));
  *z = fx_mul(fx_sin(a), BLOCKS(14));
  *y = 8000;
}
static int gone[3];                  /* the false ones that have been struck */

/* Can it be struck where it is? */
static int key_state(void){
  if (at != AT_LIGHT || at_time < 60 || moving) return PART_GONE;
  if (colour == HEART_VIOLET && !found) return PART_GONE;
  return PART_BARE;
}

/* It leaves for another place on the other side: what was there goes, and comes there. */
static void flies_from(int x, int y, int z){
  fly = 1;
  fly_x = x;
  fly_y = y;
  fly_z = z;
}

/* What was still to come goes with it, and for a moment nothing new does: whoever has driven it off
 * has other things to look for than a blow that began under the water. */
#define RELIEF 120
static void leaves(void){
  if (moving) return;
  moving = 1;
  zones_clear();
  hands_left = 0;
  next_blow = fx_max(next_blow, RELIEF);
  place_to(-1);
  flies_from(key_x, key_y + BLOCKS(1), key_z);
  choose_place();
  audio_effect(SFX_CALL_OUT, 230);
}

static void moves_tick(void){
  if (!moving) return;
  moving += 1;
  if (raising || moving < FLY_LONG) return;
  if (moving < 1000){
    /* It has come down: there the place grows. */
    place_x = key_x;
    place_z = key_z;
    place_way = key_way;
    place_to(1);
    gone[1] = 0;
    gone[2] = 0;
    sound_at(SFX_CALL_LAND, guard.x + key_x, guard.floor, guard.z + key_z, 240);
    spark_burst(guard.x + key_x, guard.floor + key_y + BLOCKS(1), guard.z + key_z, tones[colour], 30, 6000, 6);
    moving = 1000;
    return;
  }
  moving = 0;
  found = 0;
  need = KEY_LIFE;
}

static void parts_put(void){
  part_at(0, guard.x + key_x, guard.floor + key_y, guard.z + key_z, key_state());
  for (int i = 1; i < 3; ++i){
    int x = 0;
    int y = 0;
    int z = 0;
    int there = at == AT_LIGHT && at_time > 60 && !moving && (colour == HEART_YELLOW || colour == HEART_OPAL) && !gone[i];
    if (there) beside(i, &x, &y, &z);
    part_at(i, guard.x + x, guard.floor + y, guard.z + z, there ? PART_BARE : PART_GONE);
  }
  for (int i = 0; i < LYING; ++i){
    struct Lies* l = &lies[i];
    part_at(3 + i, guard.x + l->x, guard.floor, guard.z + l->z, at == AT_ALL && l->hue >= 0 && l->time > 24 ? PART_BARE : PART_GONE);
  }
}

static void light_bursts(int heart, int x, int y, int z){
  spark_burst(x, y, z, tones[heart], 60, 9000, 8);
  spark_burst(x, y, z, 0xFFF, 24, 5000, 8);
  int a = heart * 512 + turn;
  for (int i = 0; i < 14; ++i) spark_fly(x, y, z, guard.x + fx_mul(fx_cos(a & ANGLE_MASK), BLOCKS(9)), guard.floor + ball_y, guard.z + fx_mul(fx_sin(a & ANGLE_MASK), BLOCKS(9)), i & 1 ? 0xFFF : tones[heart], 24 + i * 2);
  audio_effect(SFX_BELL_0 + eclipse_count() - 1, 255);
  audio_effect(SFX_BREAK_CRYSTAL, 220);
}

int eclipse_hit(int which, int harm, int how){
  if (which >= 3){
    struct Lies* l = &lies[which - 3];
    if (at != AT_ALL || l->hue < 0) return 0;
    lit |= 1 << l->hue;
    light_bursts(l->hue, guard.x + l->x, guard.floor + FIX_ONE, guard.z + l->z);
    eclipse_pillars(lit);
    l->hue = -1;
    l->time = 0;
    return 1;
  }
  if (at != AT_LIGHT || moving) return 0;
  if (which){
    int x;
    int y;
    int z;
    beside(which, &x, &y, &z);
    if (colour == HEART_OPAL){
      /* There was nothing there. */
      gone[which] = 1;
      spark_burst(guard.x + x, guard.floor + BLOCKS(1), guard.z + z, 0xDAF, 40, 6000, 6);
      audio_effect(SFX_PANES_FALL, 200);
    } else if (how == HOW_SPARK || sb.mode != SB_SURVIVAL){
      spark_burst(guard.x + x, guard.floor + y + BLOCKS(1), guard.z + z, 0x9EF, 16, 6000, 7);
      audio_effect(SFX_SPARK, 200);
    } else sound_at(SFX_DIG_STONE, guard.x + x, guard.floor + y, guard.z + z, 130);      /* it takes no notice */
    return 0;
  }
  if (how == HOW_ARROW || how == HOW_FROST || how == HOW_FIRE || how == HOW_BLAST) return -1;
  if (colour == HEART_YELLOW && how != HOW_SPARK && sb.mode == SB_SURVIVAL){
    sound_at(SFX_DIG_STONE, guard.x + key_x, guard.floor + key_y, guard.z + key_z, 130);
    return 0;
  }
  /* What cannot be done often counts more. */
  int lost = colour == HEART_YELLOW ? 30 : colour == HEART_WHITE ? 20 : fx_min(harm, 15);
  need -= lost;
  idle = 0;
  if (need > 0){
    /* It cracks, and rings higher each time. */
    audio_effect(SFX_BRITTLE_SING_0 + fx_min((KEY_LIFE - need) / 15 - 1, 3), 220);
    return lost;
  }
  visits -= 1;
  if (visits > 0){
    /* Half of it is won, and it flees. The great light is for when it is won. */
    audio_effect(SFX_BREAK_CRYSTAL, 190);
    guard_shake(8);
    leaves();
    return lost;
  }
  sb.lights |= 1 << colour;
  flash = 9;
  light_bursts(colour, guard.x + key_x, guard.floor + key_y + BLOCKS(1), guard.z + key_z);
  eclipse_pillars(sb.lights);
  guard_shake(24);
  place_to(-1);
  zones_clear();
  hands_left = 0;
  at = AT_FLIGHT;
  at_time = 0;
  return lost;
}

/* The floor of fire. */
static void burns(void){
  if (colour != HEART_RED || at != AT_LIGHT || at_time < 60 || moving || power(HEART_RED) || pl.lost || g_ticks % 30) return;
  if (guard_far(guard.x + key_x, guard.z + key_z) < 430000 && pl.y < guard.floor + 20000) sand_hurt(3, guard.x + key_x, guard.z + key_z, 9000);
}

/* The winds round the white one carry whoever has the kite open, and draw them a little towards
 * their middle. What one sees of a wind is as wide as it carries. */
#define WIND_WIDE 170000
static int kite;
static int windy;                    /* 1: the player is in one, whether it carries them or not */
int guard_winds(void){ return windy && guard.stage == GS_FIGHTS; }
static void vent_at(int i, int* x, int* z){
  int a = key_way + i * 1365 & ANGLE_MASK;
  *x = guard.x + key_x + fx_mul(fx_cos(a), BLOCKS(5));
  *z = guard.z + key_z + fx_mul(fx_sin(a), BLOCKS(5));
}
static void winds(void){
  if (pl.ground || pl.wet || pl.flying) kite = 0;
  if (pl.glide) kite = 1;
  windy = 0;
  if (colour != HEART_WHITE || at != AT_LIGHT || at_time < 60 || moving || pl.lost) return;
  for (int i = 0; i < 3; ++i){
    int x;
    int z;
    vent_at(i, &x, &z);
    if (guard_far(x, z) > WIND_WIDE) continue;
    windy = 1;
    if (!kite) continue;
    int want = fx_clamp((guard.floor + key_y + BLOCKS(2) - pl.y) / 20, -2000, 11000);
    if (pl.vy < want) pl.vy = guard_near(pl.vy, want, 1400);
    pl.vx += fx_clamp(x - pl.x >> 8, -260, 260);
    pl.vz += fx_clamp(z - pl.z >> 8, -260, 260);
  }
}

/* The two lamp posts of the opal: one stands on the disc, towards its middle, one on the piece. */
static int stepped;                  /* ticks since one has gone from one to the other */
static void post_at(int up, int* x, int* y, int* z){
  if (up){
    *x = guard.x + key_x + BLOCKS(2);
    *z = guard.z + key_z + BLOCKS(2);
    *y = guard.floor + BLOCKS(9);
    return;
  }
  *x = guard.x + fx_mul(fx_cos(key_way), BLOCKS(6));
  *z = guard.z + fx_mul(fx_sin(key_way), BLOCKS(6));
  *y = guard.floor;
}

int eclipse_use(void){
  if (colour != HEART_OPAL || at != AT_LIGHT || at_time < 60 || moving || stepped < 20 || !power(HEART_OPAL)) return 0;
  for (int up = 0; up < 2; ++up){
    int x;
    int y;
    int z;
    post_at(up, &x, &y, &z);
    if (fx_near_hypot(guard_far(x, z), pl.y - y) > 190000) continue;
    spark_burst(pl.x, pl.y + FIX_ONE, pl.z, 0xDAF, 40, 6000, 7);
    post_at(!up, &x, &y, &z);
    if (up) player_place(x + BLOCKS(1), y, z, pl.yaw);
    else player_place(guard.x + key_x + BLOCKS(1), y, guard.z + key_z + BLOCKS(2), fx_atan2(-BLOCKS(2) >> 4, -BLOCKS(1) >> 4) << 4 & 65535);
    spark_burst(pl.x, pl.y + FIX_ONE, pl.z, 0xDAF, 40, 6000, 7);
    audio_effect(SFX_TRAVEL, 220);
    stepped = 0;
    idle = 0;
    return 1;
  }
  return 0;
}

/* ---- the course of it ---- */

/* The order of the lights in this world: one of the Surface, one of the Hollow, and so on. */
static void in_order(void){
  unsigned rng = sb.seed * 2654435u + 77u;
  for (int i = 0; i < 4; ++i){
    order[i * 2] = (unsigned char)i;
    order[i * 2 + 1] = (unsigned char)(i + 4);
  }
  for (int i = 3; i > 0; --i) for (int hollow = 0; hollow < 2; ++hollow){
    int k = fx_random(&rng, i + 1);
    int was = order[i * 2 + hollow];
    order[i * 2 + hollow] = order[k * 2 + hollow];
    order[k * 2 + hollow] = (unsigned char)was;
  }
}

void eclipse_wakes(void){
  in_order();
  at = AT_REST;
  at_time = 0;
  colour = -1;
  ball_y = BLOCKS(30);
  turn = 0;
  turns_by = 2;
  raising = 0;
  hands_left = 0;
  blows_done = 0;
  kite = 0;
  flash = 0;
  fly = 0;
  found = 0;
  moving = 0;
  stepped = 100;
  health_then = sb.health;
  for (int i = 0; i < LYING; ++i) lies[i].hue = -1;
  guard_part(0, KEY_HALF, KEY_TALL);
  for (int i = 1; i < 3 + LYING; ++i) guard_part(i, NEAR_HALF, 130000);
  guard_flesh(BLOCK_NIGHTGLASS, SFX_DIG_CRYSTAL);
  parts_put();
  hall_air(0x06040E, 60);
}

/* It comes down from where it has always hung. */
#define COMES_FROM 50
#define COMES_LONG 250
#define HANGS BLOCKS(17)
static void comes(void){
  int t = fx_clamp((guard.time - COMES_FROM) * 256 / COMES_LONG, 0, 256);
  int soft = t * t * (768 - 2 * t) >> 16;
  ball_y = BLOCKS(30) - (BLOCKS(30) - HANGS) / 256 * soft;
  turns_by = 3 + t / 10;
  if (guard.time == 20) audio_effect(SFX_WHALE_CALL, 200);
  if (guard.time == COMES_FROM) eclipse_pillars(sb.lights);
  if (guard.time > COMES_FROM && guard.time % 40 == 0){
    guard_shake(8 + t / 12);
    audio_effect(SFX_LISTENER_HEART, 120 + t / 3);
  }
  if (guard.time == COMES_FROM + COMES_LONG){
    guard_shake(50);
    audio_effect(SFX_GATE_CLOSE, 240);
    audio_effect(SFX_BELL_0, 200);
  }
}

static void rest_ends(void){
  int next = next_light();
  at_time = 0;
  if (next < 0){
    at = AT_DARK;
    lit = 255;
    held = 0;
    guard_phase(3);
    guard_music(MUSIC_NONE, 0);
    return;
  }
  colour = next;
  at = AT_LIGHT;
  idle = 0;
  need = KEY_LIFE;
  visits = colour == HEART_GREEN ? 1 : KEY_VISITS;                     /* the way up to the green one is long enough for one */
  moving = 0;
  gone[1] = 0;
  gone[2] = 0;
  next_blow = guard_ticks(130);
  choose_place();
  place_x = key_x;
  place_z = key_z;
  place_way = key_way;
  found = 0;
  place_to(1);
  hall_air(airs[colour], 150);
  int phase = eclipse_count() < 4 ? 1 : 2;
  if (guard.phase != phase || eclipse_count() == 0) guard_phase(phase);
  guard_music(MUSIC_SAND_ECLIPSE, phase == 1 ? 1 : 3);
  /* The light leaves the ring for its place, and one sees where that is. */
  int a = colour * 512 + turn & ANGLE_MASK;
  flies_from(fx_mul(fx_cos(a), BLOCKS(9)), ball_y, fx_mul(fx_sin(a), BLOCKS(9)));
  audio_effect(SFX_CALL_OUT, 220);
  audio_effect(SFX_BELL_0 + colour, 170);
}

/* A light that has gone out lies on the disc. */
static void lie_down(void){
  for (int i = 0; i < LYING; ++i){
    struct Lies* l = &lies[i];
    l->time += 1;
    if (l->hue >= 0 || l->time < 200) continue;
    int hue = -1;
    for (int k = 0; k < 8; ++k){
      int h = k * 3 + i * 5 & 7;
      if ((lit >> h & 1) || lies[0].hue == h || lies[1].hue == h || lies[2].hue == h) continue;
      hue = h;
    }
    if (hue < 0) continue;
    int a = guard_random(ANGLE_COUNT);
    int r = BLOCKS(7 + guard_random(12));
    l->hue = hue;
    l->time = 0;
    l->x = fx_mul(fx_cos(a), r);
    l->z = fx_mul(fx_sin(a), r);
    a = hue * 512 + turn & ANGLE_MASK;
    for (int k = 0; k < 10; ++k) spark_fly(guard.x + fx_mul(fx_cos(a), BLOCKS(9)), guard.floor + ball_y, guard.z + fx_mul(fx_sin(a), BLOCKS(9)), guard.x + l->x, guard.floor + FIX_ONE, guard.z + l->z, tones[hue], 14 + k);
  }
}

/* The last minute. */
#define LET_GO 85                    /* ticks: where two blows meet nobody is hit by the second at once */
/* The next one from the left burns for good, whether it did or not. */
static void morning_holds(void){
  int h = 0;
  while (h < 7 && held >> h & 1) h += 1;
  int a = h * 512 + turn & ANGLE_MASK;
  held |= 1 << h;
  lit |= 1 << h;
  for (int i = 0; i < LYING; ++i) if (lies[i].hue == h) lies[i].hue = -1;
  flash = 5;
  spark_burst(guard.x + fx_mul(fx_cos(a), BLOCKS(9)), guard.floor + ball_y, guard.z + fx_mul(fx_sin(a), BLOCKS(9)), 0xFFF, 40, 9000, 8);
  eclipse_pillars(lit);
  audio_effect(SFX_BELL_0 + h, 255);
  audio_effect(SFX_COUNTER, 190);
}

static void all_at_once(void){
  if (sb.health < health_then){
    pl.safe = fx_max(pl.safe, LET_GO);
    for (int i = 7; i >= 0; --i) if ((lit & ~held) >> order[i] & 1){
      lit &= ~(1 << order[i]);
      audio_effect(SFX_LAMP_FADE, 220);
      break;
    }
    eclipse_pillars(lit);
  }
  if (at_time % HELD_EACH == 0) morning_holds();
  lie_down();
  if (next_blow > 0) next_blow -= 1;
  if (!next_blow){
    static unsigned char pairs[14] = {HEART_GREEN, HEART_RED, HEART_VIOLET, HEART_BLACK, HEART_OPAL, HEART_BLUE, HEART_YELLOW, HEART_RED, HEART_WHITE, HEART_VIOLET, HEART_BLACK, HEART_GREEN, HEART_BLUE, HEART_YELLOW};
    blow(pairs[blows_done % 14]);
    /* Two, and then a breath. */
    next_blow = guard_ticks(blows_done & 1 ? 48 : 112);
  }
  if (lit != 255) return;
  guard.least = 0;
  guard.life = 0;
}

void eclipse_tick(void){
  turn = turn + turns_by & ANGLE_MASK;
  at_time += 1;
  if (guard.stage == GS_WAKES){
    comes();
    at_time = 0;
    parts_put();
    return;
  }
  guard.life = guard.most;
  guard.least = 1;
  if (sb.lights & LIGHTS_FALLEN){
    /* It has been brought down before: only the end is still to come. */
    guard.least = 0;
    guard.life = 0;
    return;
  }
  stepped += 1;
  idle += 1;
  if (flash > 0) flash -= 1;
  if (fly && ++fly > FLY_SEEN) fly = 0;
  place_tick();
  follow_tick();
  if (at == AT_REST){
    turns_by = 28;
    if (at_time > 50 && !raising) rest_ends();
  } else if (at == AT_LIGHT){
    turns_by = 10;
    if (pl.flying && sb.mode == SB_SURVIVAL) pl.flying = 0;
    if (at_time > 60 && --next_blow <= 0){
      blow(colour);
      /* The green one has the longest way to go. */
      next_blow = guard_ticks(colour == HEART_YELLOW ? 300 : colour == HEART_VIOLET ? 130 : colour == HEART_GREEN ? 200 : 145);
    }
    if (colour == HEART_BLUE) key_y = BLOCKS(2) + fx_sin(at_time * 9 & ANGLE_MASK);
    /* The violet one stays where a bell has shown it until it has been struck enough: nobody is to
     * run after it. */
    if (colour == HEART_VIOLET && !moving && bell_shows()){
      if (!found) idle = 0;
      found = 1;
    }
    moves_tick();
    winds();
    burns();
    if (idle > HINT_AFTER && idle % 60 == 1) audio_effect(SFX_LISTENER_HEART, 200);
  } else if (at == AT_FLIGHT){
    turns_by = 60;
    if (at_time > 70){
      at = AT_REST;
      at_time = 0;
    }
  } else if (at == AT_DARK){
    turns_by = 3;
    hall_air(0, 256);
    /* All of them burn, and then every second one goes out. */
    if (at_time > 80 && at_time <= 196 && at_time % 28 == 0){
      lit &= ~(1 << order[10 - at_time / 28]);
      eclipse_pillars(lit);
      audio_effect(SFX_LAMP_FADE, 240);
      guard_shake(20);
    }
    if (at_time == DARK_LONG){
      at = AT_ALL;
      at_time = 0;
      blows_done = 0;
      next_blow = 60;
      hall_air(0x3A1420, 130);
      guard_music(MUSIC_SAND_ECLIPSE, 7);
      audio_effect(SFX_BLAST, 240);
      guard_shake(70);
      for (int i = 0; i < LYING; ++i) lies[i].time = 160 - i * 90;
    }
  } else if (at == AT_ALL){
    turns_by = 90;
    all_at_once();
  }
  health_then = sb.health;
  blows_land();
  parts_put();
}

void eclipse_shift(int dx, int dz){
  (void)dx;
  (void)dz;
}

/* ---- the picture ---- */

void eclipse_ball(struct Frame* f, int pose, int y){
  mob_model(f, MODEL_ECLIPSE_BALL, pose, guard.x, guard.floor + y - 385000, guard.z, turn >> 2, HUE_OWN, 255);
}

/* The ring in four pieces, and the eight lights in it. lit: so many pieces of it burn, -1: it is as
 * it always is, else the others are cold. */
void eclipse_ring(struct Frame* f, int y, int lights, int lit){
  for (int i = 0; i < 4; ++i) mob_model(f, MODEL_ECLIPSE_RING, lit < 0 ? 0 : i < lit ? 1 : 2, guard.x, guard.floor + y - 33000, guard.z, turn + i * 1024 & ANGLE_MASK, HUE_OWN, 255);
  for (int i = 0; i < 8; ++i){
    int a = i * 512 + turn & ANGLE_MASK;
    int burns_now = lights >> i & 1;
    int x = guard.x + fx_mul(fx_cos(a), 610000);
    int z = guard.z + fx_mul(fx_sin(a), 610000);
    mob_model(f, MODEL_ECLIPSE_LIGHT, i + (burns_now ? 8 : 0), x, guard.floor + y - 70000, z, a, HUE_OWN, 255);
    if (burns_now) mob_spot(f, x, guard.floor + y, z, 62 + (fx_sin(g_ticks * 40 + i * 600 & ANGLE_MASK) >> 13), tones[i], 4);
  }
}

/* A blow as one sees it, zone by zone. */
static void blow_draw(struct Frame* f, struct Zone* n){
  int t = n->time - n->sign;
  int c = fx_cos(n->yaw);
  int s = fx_sin(n->yaw);
  switch (n->name & 7){
  case HEART_GREEN:
    if (t < -12) return;
    for (int far = n->r0 + 30000, k = 0; far < n->r && f->models < DRAWN_MODELS - 10; far += 170000, ++k){
      int left = n->lasts - t;
      guard_model(f, MODEL_ROOT_THORN, t < -4 ? 0 : t < 0 || left < 8 ? 1 : t < 12 ? 2 : 3, n->x + fx_mul(c, far), guard.floor - (left < 10 ? (10 - left) * 5000 : 0), n->z + fx_mul(s, far), n->yaw + k * 700, 0);
    }
    return;
  case HEART_BLUE:
    if (t < 0) return;
    for (int i = 0; i < 14; ++i) mob_spot(f, n->x + fx_mul(fx_cos(i * 700 & ANGLE_MASK), (i & 3) * 20000), guard.floor + i * (9000 + t * 1900), n->z + fx_mul(fx_sin(i * 700 & ANGLE_MASK), (i & 3) * 20000), 44 - i * 2, i & 1 ? 0xFDA : 0xFB6, 5);
    return;
  case HEART_WHITE:
    for (int i = 0; i < 3; ++i){
      int far = t < 0 ? BLOCKS(2) + i * 130000 : fx_min(BLOCKS(2) + i * 130000 + t * 140000, n->r);
      if (t > -24) guard_model(f, MODEL_GALE_SHARD, 0, n->x + fx_mul(c, far), guard.floor + 20000 + (t < 0 ? -t * 22000 : 0), n->z + fx_mul(s, far), n->yaw + i * 700, 0);
    }
    return;
  case HEART_YELLOW:
    {
      int a = n->yaw + (t > 0 ? n->speed * t : 0) & ANGLE_MASK;
      for (int far = n->r0 + 90000; far < n->r && f->models < DRAWN_MODELS - 10; far += 180000){
        int x = n->x + fx_mul(fx_cos(a), far);
        int z = n->z + fx_mul(fx_sin(a), far);
        /* Before it comes, and far away, there are only sparks along the floor. */
        if (t < 0 || guard_far(x, z) > BLOCKS(15)) mob_spot(f, x, guard.floor + 14000, z, 12 + (g_ticks * 5 + far / 9000 & 15), 0x5DF, 5);
        else {
          /* Close by one sees it also through what stands in between. */
          if (guard_far(x, z) < BLOCKS(7)){
            mob_spot(f, x, guard.floor + 20000, z, 26, 0xFE9, 5);
            f->spot[f->spots - 1].over = 1;
          }
          mob_model(f, MODEL_DYNAMO_ARC, g_ticks / 2 + far / 180000 & 3, x, guard.floor - 40000, z, a, HUE_OWN, 255);
        }
      }
    }
    return;
  case HEART_VIOLET:
    {
      int high = n->name >= HIGH ? n->low + 26000 : 14000;
      int r = t < 0 ? n->r0 + (n->sign + t) * 900 : n->r0 + n->speed * t;
      for (int i = 0; i < 56 && f->spots < SPOTS_MAX - 40; ++i){
        int a = i * 73 + g_ticks * 6 & ANGLE_MASK;
        int x = n->x + fx_mul(fx_cos(a), r);
        int z = n->z + fx_mul(fx_sin(a), r);
        if (guard_out(x, z) >= BLOCKS(28)) continue;
        /* What is to be jumped burns red on the floor. What goes over the heads is pale, in pieces, and
         * hangs from threads: nobody takes one for the other. */
        if (n->name < HIGH) mob_spot(f, x, guard.floor + high, z, 28, i & 1 ? 0x3AF : 0x35F, t < 0 ? 3 : 7);
        else if (i & 2) for (int k = 0; k < 3; ++k) mob_spot(f, x, guard.floor + high + k * 24000, z, 17 - k * 5, 0xFFC, t < 0 ? 2 : 5 - k);
      }
    }
    return;
  case HEART_RED:
    if (t > -34) guard_model(f, MODEL_KILN_PLATE, 0, n->x, guard.floor + (t < 0 ? -t * 26000 : 0), n->z, n->time * 60, 0);
    return;
  case HEART_OPAL:
    if (t < 0) return;
    for (int far = 0; far < n->r && f->spots < SPOTS_MAX - 40; far += 74000){
      int x = n->x + fx_mul(c, far);
      int z = n->z + fx_mul(s, far);
      if (guard_out(x, z) < BLOCKS(28)) mob_spot(f, x, guard.floor + 60000, z, 34 - t, far / 74000 & 1 ? 0xDAF : 0xFFD, 7);
    }
    return;
  case HEART_BLACK:
    guard_model(f, MODEL_UMBRA_HAND, 0, n->x, guard.floor + (t < 0 ? -215000 + n->time * 60000 / n->sign : -30000), n->z, guard_angle(n->x, n->z), 0);
    return;
  }
}

/* The light where it is to be struck, and what its place has that is no block. */
static void place_draw(struct Frame* f){
  int x = guard.x + key_x;
  int y = guard.floor + key_y + (fx_sin(g_ticks * 24 & ANGLE_MASK) >> 3);
  int z = guard.z + key_z;
  int hidden = colour == HEART_VIOLET && !found;
  int done = KEY_LIFE - need;
  if (moving) return;
  if (at_time > 46 && !hidden){
    mob_model(f, MODEL_ECLIPSE_KEY, colour + 8 * fx_clamp((done + 14) / 20, 0, 2), x, y, z, g_ticks * 14 & ANGLE_MASK, part_flash(0) ? HUE_FLASH : HUE_OWN, 255);
    mob_spot(f, x, y + 90000, z, 140 + done * 2 + (fx_sin(g_ticks * 40 & ANGLE_MASK) >> 11), tones[colour], (colour == HEART_BLACK ? 4 : 2) + done / 25);
    /* One sees through its wall that there is something behind it. */
    if (colour == HEART_BLACK) f->spot[f->spots - 1].over = 1;
  }
  if (at_time < 60) return;
  if (hidden && g_ticks % 48 < 6) mob_spot(f, x, y + 90000, z, 10, 0xF8B, 4);
  if (colour == HEART_WHITE) for (int i = 0; i < 3; ++i){
    int vx;
    int vz;
    vent_at(i, &vx, &vz);
    /* A ring on the floor, turning, and lines that shoot up out of it. */
    for (int k = 0; k < 16; ++k){
      int a = k * 256 + g_ticks * 22 & ANGLE_MASK;
      mob_spot(f, vx + fx_mul(fx_cos(a), WIND_WIDE), guard.floor + 7000, vz + fx_mul(fx_sin(a), WIND_WIDE), 15, 0xFFE, 6);
    }
    for (int k = 0; k < 9; ++k){
      int a = k * 1475 + i * 500 + g_ticks * 9 & ANGLE_MASK;
      int r = 50000 + k % 3 * 48000;
      int up = (k * 91 + g_ticks * 5) % 260;
      int x = vx + fx_mul(fx_cos(a), r);
      int z = vz + fx_mul(fx_sin(a), r);
      /* Right before the eye a light would fill the picture. */
      if (guard_far(x, z) < BLOCKS(3)) continue;
      for (int j = 0; j < 3; ++j) mob_spot(f, x, guard.floor + (up + j * 7) * 3300, z, 9 + j * 3, 0xFFE, 3 + j * 2);
    }
  }
  if (colour == HEART_RED) for (int k = 0; k < 44; ++k){
    int a = k * 1621 & ANGLE_MASK;
    int r = 60000 + k * 8300;
    int up = (k * 29 + g_ticks * 2) % 40;
    mob_spot(f, x + fx_mul(fx_cos(a), r), guard.floor + up * 1900, z + fx_mul(fx_sin(a), r), 34 - up / 2, up < 14 ? 0x7DF : up < 28 ? 0x39F : 0x24D, 5);
  }
  if (colour == HEART_YELLOW || colour == HEART_OPAL) for (int i = 1; i < 3; ++i) if (!gone[i]){
    int bx;
    int by;
    int bz;
    beside(i, &bx, &by, &bz);
    if (colour == HEART_YELLOW){
      mob_model(f, MODEL_ECLIPSE_LIGHT, HEART_YELLOW + 8, guard.x + bx, guard.floor + by, guard.z + bz, g_ticks * 9 & ANGLE_MASK, part_flash(i) ? HUE_FLASH : HUE_OWN, 255);
      /* Now and then a spark goes the way that the lightning is to go. */
      int tx = key_x;
      int ty = key_y + BLOCKS(1);
      int tz = key_z;
      if (i == 1) beside(2, &tx, &ty, &tz);
      int t = (g_ticks * 5 + (2 - i) * 256) % 512;
      if (t < 256) mob_spot(f, guard.x + bx + (tx - bx) / 256 * t, guard.floor + by + BLOCKS(1) + (ty - by - BLOCKS(1)) / 256 * t, guard.z + bz + (tz - bz) / 256 * t, 22, 0x9EF, 7);
    } else if (g_ticks * 7 + i * 90 & 192) mob_model(f, MODEL_ECLIPSE_KEY, HEART_OPAL, guard.x + bx, guard.floor + by, guard.z + bz, g_ticks * 14 & ANGLE_MASK, HUE_OWN, 150);
  }
  if (colour == HEART_OPAL) for (int up = 0; up < 2; ++up){
    int px;
    int py;
    int pz;
    post_at(up, &px, &py, &pz);
    mob_model(f, MODEL_LAMP_POST, POSE_LAMP_POST_BURNING + (g_ticks / 8) % 3, px, py, pz, 0, HUE_OWN, 255);
    mob_spot(f, px, py + 150000, pz, 90, 0xDAF, 4);
    if (up) continue;
    /* A thread of light from one to the other. */
    int qx;
    int qy;
    int qz;
    post_at(1, &qx, &qy, &qz);
    for (int k = 0; k < 6; ++k){
      int t = (g_ticks * 3 + k * 43) % 256;
      mob_spot(f, px + (qx - px) / 256 * t, py + 150000 + (qy - py) / 256 * t, pz + (qz - pz) / 256 * t, 14, 0xFDF, 6);
    }
  }
}

/* The way a light has gone, for as long as one needs to look round: an arc, and where it has come down
 * a ring on the floor. */
static void flight_draw(struct Frame* f){
  int glow = fx_clamp((FLY_SEEN - fly) / 14, 1, 6);
  int there = fx_min(fly * 256 / FLY_LONG, 256);
  int dx = key_x - fly_x;
  int dy = key_y + BLOCKS(1) - fly_y;
  int dz = key_z - fly_z;
  for (int i = 0; i <= 32; ++i){
    int s = i * 8;
    if (s > there) break;
    int up = fx_mul(fx_sin(s * 8 & ANGLE_MASK), BLOCKS(6));
    int head = there < 256 && there - s < 8;
    mob_spot(f, guard.x + fly_x + dx / 256 * s, guard.floor + fly_y + dy / 256 * s + up, guard.z + fly_z + dz / 256 * s, head ? 100 : 26, head || i % 4 == 0 ? 0xFFF : tones[colour], head ? 8 : glow);
  }
  if (there < 256) return;
  int r = BLOCKS(2) + fx_max(90 - fly, 0) * 3000;
  for (int i = 0; i < 28; ++i){
    int a = i * 146 + g_ticks * 8 & ANGLE_MASK;
    mob_spot(f, guard.x + key_x + fx_mul(fx_cos(a), r), guard.floor + 9000, guard.z + key_z + fx_mul(fx_sin(a), r), 20, tones[colour], glow);
  }
}

int eclipse_flash(void){ return flash; }

/* For tests: the first so many of the order burn. */
void eclipse_wins(int count){
  lit = 255;
  in_order();
  sb.lights = 0;
  for (int i = 0; i < count && i < 8; ++i) sb.lights |= 1 << order[i];
}

void eclipse_draw(struct Frame* f){
  guard_hue = HUE_OWN;
  guard_bright = 255;
  if (guard.stage == GS_FALLS){
    end_draw(f);
    return;
  }
  if (guard.stage == GS_WAKES && guard.time < COMES_FROM - 10) return;
  int burns_through = at == AT_ALL || (at == AT_FLIGHT && at_time < 30) || (at == AT_LIGHT && next_blow > 0 && next_blow < 20);
  eclipse_ball(f, burns_through ? POSE_ECLIPSE_BALL_NIGHT + 1 : POSE_ECLIPSE_BALL_NIGHT, ball_y);
  /* The light that is on the disc is not in the ring; its place there blinks. */
  int lights = burning();
  if (at == AT_LIGHT && (at_time < 40 ? at_time & 4 : (g_ticks & 63) < 8)) lights |= 1 << colour;
  eclipse_ring(f, ball_y, lights, -1);
  if (guard.stage == GS_WAKES) return;
  for (int i = 0; i < ZONES; ++i) if (zones[i].shape) blow_draw(f, &zones[i]);
  if (at == AT_LIGHT) place_draw(f);
  if (at == AT_LIGHT && fly) flight_draw(f);
  if (at == AT_ALL) for (int i = 0; i < LYING; ++i) if (lies[i].hue >= 0 && lies[i].time > 20){
    struct Lies* l = &lies[i];
    mob_model(f, MODEL_ECLIPSE_LIGHT, l->hue + 8, guard.x + l->x, guard.floor + 9000 + (fx_sin(g_ticks * 40 & ANGLE_MASK) >> 3), guard.z + l->z, g_ticks * 20 & ANGLE_MASK, HUE_OWN, 255);
    mob_spot(f, guard.x + l->x, guard.floor + 80000, guard.z + l->z, 110, tones[l->hue], 3);
  }
}

/* ---- the row of the eight hearts ---- */

#define ROW_PITCH 21
#define ROW_X 77
#define ROW_Y 9
#define SHOWN_LONG 84                /* ticks that the heart of a light stands in the middle first */
/* half: bit HEART_*: half of it is won. It fills from below, on a strip of dark glass. */
static int half;
void eclipse_row(struct Frame* f, int lights, int beats, int way_down){
  if (way_down < 24) hud_box(f, ROW_X - 5, ROW_Y - 5 - way_down, 8 * ROW_PITCH + 5, 27, 0x211, 3);
  for (int i = 0; i < 8; ++i){
    int on = lights >> i & 1;
    int y = ROW_Y - way_down;
    if (beats >> i & 1){
      int t = g_ticks % 60;
      y -= t < 5 ? t : t < 10 ? 10 - t : t > 14 && t < 22 ? 2 : 0;
      if (t < 12) hud_box(f, ROW_X + i * ROW_PITCH - 2, y - 2, 20, 20, tones[i], 4);
    }
    if (!on && half >> i & 1){
      ui_sign(f, SICON_HEART_GREEN + i, ROW_X + i * ROW_PITCH, y, 0);
      hud_box(f, ROW_X + i * ROW_PITCH - 1, y - 1, 18, 7, 0x211, 1);
      continue;
    }
    ui_sign(f, SICON_HEART_GREEN + i, ROW_X + i * ROW_PITCH, y, on ? 0 : beats >> i & 1 ? 3 : 6);
    if (on) hud_box(f, ROW_X + i * ROW_PITCH + 4, y + 18, 8, 1, tones[i], 0);
  }
}

/* Under the row a white line grows, from heart to heart: so far it is to morning. */
static void held_draw(struct Frame* f){
  int whole = at_time / HELD_EACH;
  int part = at_time % HELD_EACH * ROW_PITCH / HELD_EACH;
  hud_box(f, ROW_X, ROW_Y + 17, whole * ROW_PITCH + part, 2, 0xFFF, 0);
}

/* The key by which a power is called, under its heart. */
static void key_sign(struct Frame* f, int heart, int x, int y){
  static short keys[8] = {0, ICON_KEY_SPACE, ICON_KEY_SPACE, ICON_MOUSE_LEFT, 0, ICON_KEY_W, ICON_KEY_E, ICON_KEY_C};
  if (heart == HEART_GREEN) ui_sign(f, SICON_KEY_Z, x + 1, y, 0);
  else if (heart == HEART_VIOLET) ui_sign(f, SICON_KEY_X, x + 1, y, 0);
  else hud_icon(f, keys[heart], x + 8, y + 6, 0);
}

void eclipse_hud(struct Frame* f){
  if (guard.stage == GS_FALLS){
    end_hud(f);
    return;
  }
  if (guard.stage == GS_WAKES){
    int left = COMES_FROM + COMES_LONG - guard.time;
    if (left < 60) eclipse_row(f, sb.lights, 0, fx_max(left, 0) / 2);
    return;
  }
  int asks = at == AT_LIGHT && at_time > SHOWN_LONG;
  int helps = asks && idle > HINT_AFTER;
  half = at == AT_LIGHT && colour != HEART_GREEN && visits < KEY_VISITS ? 1 << colour : 0;
  eclipse_row(f, burning(), asks ? 1 << colour : 0, 0);
  if (at == AT_ALL) held_draw(f);
  if (helps) key_sign(f, colour, ROW_X + colour * ROW_PITCH, ROW_Y + 22);
  if (at != AT_LIGHT || at_time > SHOWN_LONG) return;
  /* Which heart is asked for: it comes up in the middle with a ring round it, and goes to its place. */
  int t = fx_clamp((at_time - 56) * 256 / (SHOWN_LONG - 56), 0, 256);
  t = t * t >> 8;
  int x = 152 + (ROW_X + colour * ROW_PITCH - 152) * t / 256;
  int y = 66 + (ROW_Y - 66) * t / 256;
  int out = fx_min(at_time, 24);
  int r = (12 + out / 2) * (256 - t) / 256;
  for (int i = 0; i < 24 && t < 200; ++i) hud_box(f, x + 8 + (fx_cos(i * 171 + at_time * 12 & ANGLE_MASK) * r >> 16), y + 8 + (fx_sin(i * 171 + at_time * 12 & ANGLE_MASK) * r >> 16), 2, 2, tones[colour], fx_max(8 - at_time / 2, 0));
  ui_sign(f, SICON_HEART_GREEN + colour, x, y, fx_clamp(8 - at_time / 2, 0, 8));
}

/* ---- for tests ---- */

/* Does a root stand beside the player? */
/* Does a ramp of root begin here, on the way to the light? */
static int root_near(void){
  int a = fx_atan2((guard.z + key_z - pl.z) >> 4, (guard.x + key_x - pl.x) >> 4);
  for (int far = 0; far < 6; ++far) for (int up = -1; up < 2; ++up)
    if (world_get(pl.x + fx_cos(a) * far >> FIX_SHIFT, (pl.y >> FIX_SHIFT) + up, pl.z + fx_sin(a) * far >> FIX_SHIFT) == BLOCK_ROOT) return 1;
  return 0;
}

/* What somebody would do who knows what each heart is for. */
void eclipse_advice(struct Advice* a){
  a->keys = 0;
  if (at == AT_ALL){
    int best = BLOCKS(99);
    for (int i = 0; i < LYING; ++i) if (lies[i].hue >= 0){
      int far = guard_far(guard.x + lies[i].x, guard.z + lies[i].z);
      if (far > best) continue;
      best = far;
      a->go = 1;
      a->x = guard.x + lies[i].x;
      a->z = guard.z + lies[i].z;
    }
    return;
  }
  if (at != AT_LIGHT || at_time < 60 || moving) return;
  int x = guard.x + key_x;
  int z = guard.z + key_z;
  int far = guard_far(x, z);
  a->go = 1;
  a->x = x;
  a->z = z;
  a->strike = 1;
  a->at_x = x;
  a->at_y = guard.floor + key_y + BLOCKS(1);
  a->at_z = z;
  switch (colour){
  case HEART_GREEN:
    /* From some way off a root towards it, and up. */
    if (pl.y > guard.floor + key_y - 40000) a->keys = ADVICE_STRIKE;
    else if (root_near()) a->keys = ADVICE_RUN;
    else if (far < BLOCKS(9)){
      /* Too close for a ramp: some steps back, towards the middle. */
      a->x = guard.x + fx_mul(fx_cos(key_way), BLOCKS(1));
      a->z = guard.z + fx_mul(fx_sin(key_way), BLOCKS(1));
    } else if (far < BLOCKS(14)) a->keys = ADVICE_ROOT;
    break;
  case HEART_BLUE:
    if (far < 170000) a->keys = ADVICE_STRIKE;
    break;
  case HEART_WHITE:
    if (pl.y > guard.floor + key_y - 40000 || (kite && far < BLOCKS(3))) a->keys = ADVICE_GLIDE | ADVICE_STRIKE;
    else {
      vent_at(0, &a->x, &a->z);
      a->keys = ADVICE_GLIDE;
    }
    break;
  case HEART_YELLOW:
    {
      int bx;
      int by;
      int bz;
      beside(1, &bx, &by, &bz);
      a->x = guard.x + bx;
      a->z = guard.z + bz;
      a->at_x = a->x;
      a->at_y = guard.floor + BLOCKS(1);
      a->at_z = a->z;
      if (guard_far(a->x, a->z) < 170000) a->keys = ADVICE_HEAVY;
    }
    break;
  case HEART_VIOLET:
    if (!found) a->keys = ADVICE_BELL;
    else if (far < 170000) a->keys = ADVICE_STRIKE;
    break;
  case HEART_OPAL:
    {
      int px;
      int py;
      int pz;
      if (pl.y > guard.floor + BLOCKS(7)){
        if (far < 190000) a->keys = ADVICE_STRIKE;
        break;
      }
      post_at(0, &px, &py, &pz);
      a->x = px;
      a->z = pz;
      a->at_x = px;
      a->at_y = guard.floor + BLOCKS(1);
      a->at_z = pz;
      if (guard_far(px, pz) < 150000) a->keys = ADVICE_USE;
    }
    break;
  case HEART_BLACK:
    /* Straight at the wall, and through it. */
    if (far > BLOCKS(WALLED)){
      a->x = x + (guard.x - x) / 14 * 6;
      a->z = z + (guard.z - z) / 14 * 6;
      if (guard_far(a->x, a->z) < 60000 || far < 400000) a->keys = ADVICE_DASH;
    } else a->keys = ADVICE_STRIKE;
    break;
  case HEART_RED:
    if (far < 170000) a->keys = ADVICE_STRIKE;
    break;
  }
}

/* What it is about just now, for the line that the tests write: HEART_*, 8 between two lights, 9 in
 * the dark, 10 in the last minute. */
int eclipse_about(void){ return at == AT_LIGHT ? colour : at == AT_DARK ? 9 : at == AT_ALL ? 10 : 8; }
