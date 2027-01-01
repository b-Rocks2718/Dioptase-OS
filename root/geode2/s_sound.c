/* What is played and hummed in the sandbox, and when (sand.h).
 *
 * Music comes and goes: a short one-shot piece for the place and the hour plays out to its
 * natural end, followed by a long silence in which one hears wind, water, and the world.
 * It changes only after one has settled somewhere genuinely different. The room around one
 * and nearby hums (water, fire, lava, bellstone) are sensed gradually from a few blocks
 * sampled each tick. */
#include "game.h"
#include "sand.h"
#include "body.h"
#include "s_make.h"

/* World moods chosen by realm, biome, depth, and hour of the day. */
#define MOOD_MORNING 0
#define MOOD_DAY 1
#define MOOD_EVENING 2
#define MOOD_NIGHT 3
#define MOOD_CAVE 4
#define MOOD_DEEP 5
#define MOOD_WATER 6
#define MOOD_HIGH 7
#define MOOD_HOLLOW_GLOW 8
#define MOOD_HOLLOW_EMBER 9
#define MOOD_HOLLOW_BELL 10
#define MOOD_EDGE 11
#define MOODS 12

/* Piece and default layer mask for each world mood. */
struct Mood {
  short piece;
  short layers;
};
static struct Mood moods[MOODS] = {
  {MUSIC_SAND_MORNING, 0x01}, {MUSIC_SAND_DAY, 0x01}, {MUSIC_SAND_EVENING, 0x01}, {MUSIC_SAND_NIGHT, 0x01},
  {MUSIC_SAND_CAVE, 0x01}, {MUSIC_SAND_DEEP, 0x01}, {MUSIC_SAND_WATER, 0x01}, {MUSIC_SAND_HIGH, 0x01},
  {MUSIC_SAND_HOLLOW_GLOW, 0x01}, {MUSIC_SAND_HOLLOW_EMBER, 0x01}, {MUSIC_SAND_HOLLOW_BELL, 0x01}, {MUSIC_SAND_EDGE, 0x01}};

#define PLAYS 4800                   /* ticks before resetting to MUSIC_NONE (80 s; pieces end at 60-72 s) */
#define REST_MIN 5400                /* minimum silence between pieces: 90 s */
#define REST_SPAN 3600               /* up to +60 s variation so music never feels clockwork */
#define SETTLES 420                  /* ticks one must stay in a new mood before music follows */
#define CAVE_DEEP 24                 /* below this height the rock is deep */
#define HIGH 92                      /* above this height is high rock / drift air */
#define CROWN_HIGH 78                /* white crown peaks begin lower than drifts */
#define MORNING_END 6400             /* sunrise and early morning (0..6400 and 41200..43200) */
#define MORNING_DAWN 41200
#define EVENING_FROM 24600           /* golden hour and dusk (24600..31200) */
#define EVENING_END 31200
#define FIGHT_WARN 40                /* ticks of nearby threat before alert music enters */
#define FIGHT_HOLD 420               /* ticks combat music stays after danger clears (7 s) */
#define FIGHT_HOT_HOLD 300           /* ticks full fight layer stays after close action (5 s) */

static int mood = -1;
static int wants;                    /* mood of where one is now, and for how long */
static int wants_for;
static int phase;                    /* ticks since the current piece began */
static int rest_for;                 /* chosen silence length after this piece */
static int fight_state;              /* 0 calm, 1 alert layer, 2 active fight layers */
static int fight_warn;               /* consecutive ticks with a hostile creature nearby */
static int fight_hold;               /* ticks remaining before combat music dissolves */
static int fight_hot;                /* ticks remaining on full combat layer */
static int seen_star;                /* 1 once star metal or ore has been held */
static int seen_known;               /* number of known recipes at last check */
static int recipe_wait;              /* cooldown ticks between recipe-unlock chimes */
static int heart_wait;               /* ticks until next low-health heartbeat */
static unsigned seen_had[16];        /* snapshot of sb.had to spot newly held items */

/* Smoothly filtered senses of the blocks around the player, each 0..4096. */
static int roof;                     /* solid ceiling overhead */
static int roof_high;                /* ceiling height in blocks (0..26), smoothed Q8 */
static int stone;                    /* stone walls around */
static int water;                    /* running water or spring nearby */
static int fire;                     /* fire, kiln, or torch nearby */
static int lava;                     /* lava or ember seas nearby */
static int bell;                     /* bellstone walls nearby */
static int glow;                     /* Hollow glow vines or glowing canopy nearby */
static int ship_hum;                 /* flying-ship fan whirr level (0..255), smoothed ~1/3 s */
static int room = -1;

/* Pick the world mood matching the current realm, biome, height, and hour. */
static int mood_here(void){
  int biome = terra_biome(win_x + (pl.x >> FIX_SHIFT), win_z + (pl.z >> FIX_SHIFT));
  if (win_realm == SB_EDGE) return sb.beaten >> 8 & 1 ? MOOD_MORNING : MOOD_EDGE;
  if (win_realm == SB_HOLLOW){
    if (biome == BIOME_EMBER_COAST || biome == BIOME_BONE_PLAIN) return MOOD_HOLLOW_EMBER;
    if (biome == BIOME_BELL_CANYON || biome == BIOME_OLD_CITY) return MOOD_HOLLOW_BELL;
    return MOOD_HOLLOW_GLOW;
  }
  if (pl.wet == 2) return MOOD_WATER;
  int y = pl.y >> FIX_SHIFT;
  if (roof > 3000 && stone > 1200) return y < CAVE_DEEP ? MOOD_DEEP : MOOD_CAVE;
  if (y > HIGH || (biome == BIOME_WHITE_CROWN && y > CROWN_HIGH)) return MOOD_HIGH;
  if (pl.wet && (biome == BIOME_SHALLOWS || biome == BIOME_DEEP)) return MOOD_WATER;
  if (sb.time < MORNING_END || sb.time >= MORNING_DAWN) return MOOD_MORNING;
  if (sb.time < EVENING_FROM) return MOOD_DAY;
  if (sb.time < EVENING_END) return MOOD_EVENING;
  return MOOD_NIGHT;
}

/* Sample a few blocks around the player to track enclosure, room height, and nearby elements. */
static void feel_around(void){
  int px = pl.x >> FIX_SHIFT;
  int py = (pl.y + FIX_ONE) >> FIX_SHIFT;
  int pz = pl.z >> FIX_SHIFT;
  int over = 0;
  int h = 26;
  for (int k = 1; k < 26 && !over; ++k){
    int type = world_get(px, py + k, pz);
    over = (g_blocks[type].flags & BF_SOLID) && !(g_blocks[type].flags & BF_CLIMB);
    if (over) h = k;
  }
  roof += ((over ? 4096 : 0) - roof) >> 6;
  roof_high += ((h << 8) - roof_high) >> 6;
  int stony = 0;
  int runs = 0;
  int burns = 0;
  int magma = 0;
  int chimes = 0;
  int vines = 0;
  for (int k = 0; k < 12; ++k){
    int x = px + fx_random(&g_seed, 15) - 7;
    int y = py + fx_random(&g_seed, 9) - 4;
    int z = pz + fx_random(&g_seed, 15) - 7;
    int type = world_get(x, y, z);
    stony += g_blocks[type].dig >= DIG_STONE;
    runs += type == BLOCK_FALL || type == BLOCK_SPRING;
    burns += type == BLOCK_KILN || type == BLOCK_EMBER;
    magma += type == BLOCK_LAVA || type == BLOCK_EMBERCRUST;
    chimes += type == BLOCK_BELLSTONE;
    vines += type == BLOCK_GLOWVINE || type == BLOCK_GLOW_LEAVES;
  }
  stone += (stony * 341 - stone) >> 6;
  water += ((runs ? 4096 : 0) - water) >> 5;
  fire += ((burns ? 4096 : 0) - fire) >> 5;
  lava += ((magma ? 4096 : 0) - lava) >> 5;
  bell += ((chimes ? 4096 : 0) - bell) >> 6;
  glow += ((vines ? 4096 : 0) - glow) >> 6;
}

/* Start playing the piece for `which` and pick the silence that will follow it. */
static void play_mood(int which){
  mood = which;
  phase = 0;
  rest_for = REST_MIN + fx_random(&g_seed, REST_SPAN);
  audio_music(moods[mood].piece);
  audio_layers(moods[mood].layers);
}

/* Count how many crafting recipes are currently visible in the pack. */
static int known_recipes(void){
  int n = 0;
  for (int i = 0; i < recipe_count; ++i) n += make_known(recipe_at(i));
  return n;
}

/* Whether the player has ever held star ore or star metal. */
static int has_star_had(void){
  int ore = sb.had[BLOCK_STAR_ORE >> 5 & 15] >> (BLOCK_STAR_ORE & 31) & 1;
  int bar = sb.had[ITEM_STAR >> 5 & 15] >> (ITEM_STAR & 31) & 1;
  return ore || bar;
}

/* Snapshot discovery state so loading a save never replays old unlock figures. */
static void note_seen(void){
  for (int i = 0; i < 16; ++i) seen_had[i] = sb.had[i];
  seen_star = has_star_had();
  seen_known = known_recipes();
  recipe_wait = 0;
}

/* Watch for the first star metal or a newly unlocked crafting recipe. */
static void check_discoveries(void){
  if (recipe_wait > 0) recipe_wait -= 1;
  if (g_ticks & 7) return;
  int changed = 0;
  for (int i = 0; i < 16; ++i){
    if (seen_had[i] == sb.had[i]) continue;
    seen_had[i] = sb.had[i];
    changed = 1;
  }
  if (!changed) return;
  int star = has_star_had();
  int known = known_recipes();
  if (star && !seen_star){
    seen_star = 1;
    seen_known = known;
    recipe_wait = 180;
    audio_moment(MOMENT_SAND_STAR, 0);
    return;
  }
  if (known > seen_known && sb.mode == SB_SURVIVAL && !recipe_wait){
    audio_moment(MOMENT_SAND_RECIPE, 0);
    recipe_wait = 180;
  }
  seen_known = known;
}

/* Below two crystals (4 points) in survival, beat the player's own heart. */
static void low_health_beat(void){
  if (sb.mode != SB_SURVIVAL || pl.lost || sb.health <= 0 || sb.health > 4){
    heart_wait = 0;
    return;
  }
  if (heart_wait > 0){
    heart_wait -= 1;
    return;
  }
  int loud = sb.health <= 2 ? 235 : 170;
  audio_effect(SFX_HEARTBEAT, loud);
  heart_wait = sb.health <= 2 ? 44 : 62;
}

/* Drive the flying-ship whirr smoothly from aboard/near ships and their speed,
 * fading over ~1/3 s so it never cuts off hard. */
static void ship_sound(void){
  int want = 0;
  if (bodies){
    for (int i = 0; i < BODIES_MAX; ++i){
      struct Body* b = &bodies[i];
      if (!b->used || b->floats <= 0 || (!b->helm && b->fans <= 0)) continue;
      int prox = 0;
      if (pl.on_body == i || pl.ride == i) prox = 256;
      else {
        int far = fx_near_hypot(fx_near_hypot(pl.x - b->x, pl.z - b->z), pl.y - b->y);
        int span = 24 << FIX_SHIFT;
        if (far < span) prox = (span - far) * 256 / span;
      }
      if (!prox) continue;
      int spd = fx_near_hypot(fx_near_hypot(b->vx, b->vz), b->vy);
      int level = fx_clamp(95 + (spd >> 6), 95, 215);
      int near = level * prox >> 8;
      if (near > want) want = near;
    }
  }
  int prev = ship_hum;
  ship_hum += fx_clamp(want - ship_hum, -10, 10);
  if (ship_hum != prev || (g_ticks % 32 == 0 && ship_hum > 0)) audio_hum(HUM_FAN, ship_hum);
}

void sound_begin(void){
  mood = -1;
  wants = -1;
  wants_for = 0;
  phase = 0;
  rest_for = REST_MIN;
  fight_state = 0;
  fight_warn = 0;
  fight_hold = 0;
  fight_hot = 0;
  heart_wait = 0;
  note_seen();
  roof = 0;
  roof_high = 26 << 8;
  stone = 0;
  water = 0;
  fire = 0;
  lava = 0;
  bell = 0;
  glow = 0;
  ship_hum = 0;
  room = -1;
  audio_music(MUSIC_NONE);
  audio_hum(HUM_WATER, 0);
  audio_hum(HUM_FIRE, 0);
  audio_hum(HUM_FAN, 0);
  audio_hum(HUM_EMBER_SEA, 0);
  audio_hum(HUM_GLOW_VINE, 0);
  audio_hum(HUM_BELL_4, 0);
  audio_hum(HUM_RAIN, 0);
}

/* Track ordinary combat danger and fade fight music in and out without breaking.
 * Returns 1 while fight music owns playback. */
static int fight_music(void){
  if (sb.mode == SB_CREATIVE || pl.lost){
    if (fight_state){
      fight_state = 0;
      audio_music(MUSIC_NONE);
      mood = -1;
      wants_for = 0;
    }
    fight_warn = 0;
    fight_hold = 0;
    fight_hot = 0;
    return 0;
  }
  int mx;
  int my;
  int mz;
  int near = mob_near(15, &mx, &my, &mz) >= 0;
  int hot = mob_near(9, &mx, &my, &mz) >= 0 || fight_on() || pl.hurt;
  if (hot){
    fight_hold = FIGHT_HOLD;
    fight_hot = FIGHT_HOT_HOLD;
    fight_warn = FIGHT_WARN;
  } else if (near){
    if (fight_warn < FIGHT_WARN) fight_warn += 1;
    if (fight_warn >= FIGHT_WARN) fight_hold = FIGHT_HOLD;
  } else {
    if (fight_warn > 0) fight_warn -= 1;
    if (fight_hold > 0) fight_hold -= 1;
    if (fight_hot > 0) fight_hot -= 1;
  }
  int want = fight_hold > 0 ? (fight_hot > 0 ? 2 : 1) : 0;
  if (want && !fight_state){
    fight_state = want;
    mood = -1;
    wants_for = 0;
    audio_music(MUSIC_SAND_FIGHT);
    audio_layers(want == 2 ? 0x03 : 0x01);
  } else if (want && want != fight_state){
    fight_state = want;
    audio_layers(want == 2 ? 0x03 : 0x01);
  } else if (!want && fight_state){
    fight_state = 0;
    audio_music(MUSIC_NONE);
    mood = -1;
    wants_for = 0;
  }
  return fight_state > 0;
}

void sound_tick(void){
  feel_around();
  ship_sound();
  check_discoveries();
  low_health_beat();
  if (guard_plays()){
    /* When a guardian fight ends, let silence settle before world music resumes. */
    mood = -1;
    wants_for = 0;
    fight_state = 0;
    fight_warn = 0;
    fight_hold = 0;
    fight_hot = 0;
    return;
  }
  if (!fight_music()){
    int now = mood_here();
    if (now != wants){
      wants = now;
      wants_for = 0;
    }
    wants_for += 1;
    phase += 1;
    if (wants != mood && wants_for > SETTLES){
      play_mood(wants);
    } else if (mood >= 0 && phase == PLAYS) audio_music(MUSIC_NONE);
    else if (mood >= 0 && phase > PLAYS + rest_for) play_mood(mood);
  }
  if (g_ticks % 32) return;
  int in;
  if (win_realm == SB_EDGE) in = ROOM_RIND;
  else if (win_realm == SB_HOLLOW){
    int biome = terra_biome(win_x + (pl.x >> FIX_SHIFT), win_z + (pl.z >> FIX_SHIFT));
    in = biome == BIOME_BELL_CANYON || biome == BIOME_OLD_CITY ? ROOM_HUSH : ROOM_RIND;
  } else if (pl.wet == 2) in = ROOM_SEA_CAVE;
  else if (roof < 2200) in = (pl.y >> FIX_SHIFT) > HIGH ? ROOM_DRIFT : ROOM_ISLAND;
  else if (roof_high < (7 << 8) && stone < 1800) in = ROOM_SMALL;
  else in = stone > 1200 ? (roof_high > (14 << 8) ? ROOM_SEA_CAVE : ROOM_UNDERWOOD) : ROOM_SMALL;
  if (in != room){
    room = in;
    audio_room(in);
  }
  audio_hum(HUM_WATER, water * 150 >> 12);
  audio_hum(HUM_FIRE, fire * 170 >> 12);
  audio_hum(HUM_EMBER_SEA, lava * 185 >> 12);
  audio_hum(HUM_GLOW_VINE, glow * 115 >> 12);
  audio_hum(HUM_BELL_4, bell * 85 >> 12);
}
