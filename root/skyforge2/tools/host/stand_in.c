/* Host stand-in for audio.h when running SKYFORGE 2 on the development machine
 * without the Dioptase sound process. Records every continuous and one-shot
 * sound call tagged with the 60 Hz frame beat so host runs with stand_in_tell
 * enabled can be rendered directly into frame-timed WAV files by listen.py. */
#include "host.h"
#include "../../audio.h"

extern int g_ticks __attribute__((weak));

int stand_in_tell;                   /* 1: log sound events to stdout (-hear) */
int stand_in_heard[SFX_COUNT];
int stand_in_music;
int stand_in_layers;
int stand_in_room = ROOM_OPEN;
int stand_in_drop_count;
int stand_in_shot_count;
int stand_in_line_last;

static int stand_in_ticks;
static int stand_in_music_at;

/* Cached continuous state to suppress redundant identical log lines. */
static int has_air;
static int last_air_spd, last_air_h, last_air_up, last_air_bank, last_air_flags, last_air_at;
static int has_land;
static int last_land_cov, last_land_slide;
static int has_water;
static int last_wat_kind, last_wat_amt, last_wat_spd, last_wat_pan, last_wat_at;
static int last_village[VILLAGE_COUNT];
static int last_hum[HUM_COUNT];
static int has_spring;
static int last_spr_ten, last_spr_wind, last_spr_near, last_spr_at;
static int last_mus_lvl = -1, last_sfx_lvl = -1;
static int last_race_lap = -1, last_wave = -1;
static int last_lock = -1, last_warn = -1;
static int has_eng;
static int last_eng_plane, last_eng_spd, last_eng_thr, last_eng_flags, last_eng_at;
static int last_oth_kind[OTHER_SLOTS], last_oth_dist[OTHER_SLOTS], last_oth_at[OTHER_SLOTS];

/* Current 60 Hz beat: prefer audio_turn(), fall back to g_ticks if linked. */
static int now_beat(void){
  if (stand_in_ticks) return stand_in_ticks;
  return (&g_ticks) ? g_ticks : 0;
}

/* For the few places here that do without fx.c. */
static int iabs(int v){ return v < 0 ? -v : v; }

int audio_init(void){ return 0; }
void audio_start(void){}
void audio_stop(void){}
void audio_turn(void){ stand_in_ticks++; }
void audio_pad(void){}

void audio_levels(int music, int effects){
  if (stand_in_tell && (music != last_mus_lvl || effects != last_sfx_lvl)){
    printf("[%d] levels %d %d\n", now_beat(), music, effects);
  }
  last_mus_lvl = music;
  last_sfx_lvl = effects;
}

int audio_music_time(void){ return now_beat() - stand_in_music_at; }
int audio_dry(void){ return 0; }

void audio_air(int speed, int height_m, int updraft, int bank, int flags){
  int t = now_beat();
  if (stand_in_tell){
    int changed = !has_air || flags != last_air_flags ||
                  iabs(speed - last_air_spd) >= 60 ||
                  iabs(height_m - last_air_h) >= 4 ||
                  iabs(updraft - last_air_up) >= 12 ||
                  iabs(bank - last_air_bank) >= 16 ||
                  (t - last_air_at) >= 6;
    if (changed){
      printf("[%d] air %d %d %d %d %d\n", t, speed, height_m, updraft, bank, flags);
      last_air_spd = speed;
      last_air_h = height_m;
      last_air_up = updraft;
      last_air_bank = bank;
      last_air_flags = flags;
      last_air_at = t;
      has_air = 1;
    }
  }
}

void audio_land(int cover, int slide){
  int t = now_beat();
  if (stand_in_tell){
    int changed = !has_land || cover != last_land_cov ||
                  iabs(slide - last_land_slide) >= 12 ||
                  ((slide == 0) != (last_land_slide == 0));
    if (changed){
      printf("[%d] land %d %d\n", t, cover, slide);
      last_land_cov = cover;
      last_land_slide = slide;
      has_land = 1;
    }
  }
}

void audio_drop(int kind, int mass, int speed){
  stand_in_drop_count++;
  if (stand_in_tell) printf("[%d] drop %d %d %d\n", now_beat(), kind, mass, speed);
}

void audio_water(int kind, int amount, int speed, int pan){
  int t = now_beat();
  if (stand_in_tell){
    int changed = !has_water || kind != last_wat_kind ||
                  iabs(amount - last_wat_amt) >= 8 ||
                  iabs(speed - last_wat_spd) >= 12 ||
                  iabs(pan - last_wat_pan) >= 16 ||
                  ((amount == 0) != (last_wat_amt == 0)) ||
                  (amount > 0 && (t - last_wat_at) >= 6);
    if (changed){
      printf("[%d] water %d %d %d %d\n", t, kind, amount, speed, pan);
      last_wat_kind = kind;
      last_wat_amt = amount;
      last_wat_spd = speed;
      last_wat_pan = pan;
      last_wat_at = t;
      has_water = 1;
    }
  }
}

void audio_music(int piece){
  int t = now_beat();
  if (stand_in_tell && piece != stand_in_music) printf("[%d] music %d\n", t, piece);
  stand_in_music = piece;
  stand_in_music_at = t;
}

void audio_layers(int mask){
  if (stand_in_tell && mask != stand_in_layers) printf("[%d] layers %d\n", now_beat(), mask);
  stand_in_layers = mask;
}

void audio_village(int village, int near){
  if (village < 0 || village >= VILLAGE_COUNT) return;
  int prev = last_village[village];
  if (stand_in_tell && (iabs(near - prev) >= 8 || ((near == 0) != (prev == 0)))){
    printf("[%d] village %d %d\n", now_beat(), village, near);
    last_village[village] = near;
  }
}

void audio_race_lap(int last_lap){
  int v = last_lap ? 1 : 0;
  if (stand_in_tell && v != last_race_lap) printf("[%d] race_lap %d\n", now_beat(), v);
  last_race_lap = v;
}

void audio_wave(int wave){
  if (stand_in_tell && wave != last_wave) printf("[%d] wave %d\n", now_beat(), wave);
  last_wave = wave;
}

void audio_room(int kind){
  if (stand_in_tell && kind != stand_in_room) printf("[%d] room %d\n", now_beat(), kind);
  stand_in_room = kind;
}

void audio_hum(int which, int near){
  if (which < 0 || which >= HUM_COUNT) return;
  int prev = last_hum[which];
  if (stand_in_tell && (iabs(near - prev) >= 8 || ((near == 0) != (prev == 0)))){
    printf("[%d] hum %d %d\n", now_beat(), which, near);
    last_hum[which] = near;
  }
}

void audio_spring(int tension, int winding, int near){
  int t = now_beat();
  if (stand_in_tell){
    int changed = !has_spring || ((near == 0) != (last_spr_near == 0)) ||
                  ((winding == 0) != (last_spr_wind == 0)) ||
                  iabs(tension - last_spr_ten) >= 8 ||
                  iabs(near - last_spr_near) >= 10 ||
                  (near > 0 && (t - last_spr_at) >= 6);
    if (changed){
      printf("[%d] spring %d %d %d\n", t, tension, winding, near);
      last_spr_ten = tension;
      last_spr_wind = winding;
      last_spr_near = near;
      last_spr_at = t;
      has_spring = 1;
    }
  }
}

void audio_effect(int sound, int loud){
  if (sound > 0 && sound < SFX_COUNT && loud > 0) stand_in_heard[sound]++;
  if (stand_in_tell && loud > 0) printf("[%d] effect %d %d\n", now_beat(), sound, loud);
}

void audio_shot(int kind, int dist_m, int extra){
  stand_in_shot_count++;
  if (kind > 0 && kind < SFX_COUNT) stand_in_heard[kind]++;
  if (stand_in_tell) printf("[%d] shot %d %d %d\n", now_beat(), kind, dist_m, extra);
}

void audio_lock(int lock){
  if (stand_in_tell && (iabs(lock - last_lock) >= 12 || ((lock == 0) != (last_lock == 0)) ||
                        ((lock >= 256) != (last_lock >= 256)))){
    printf("[%d] lock %d\n", now_beat(), lock);
    last_lock = lock;
  }
}

void audio_warn(int warn){
  if (stand_in_tell && (iabs(warn - last_warn) >= 12 || ((warn == 0) != (last_warn == 0)))){
    printf("[%d] warn %d\n", now_beat(), warn);
    last_warn = warn;
  }
}

void audio_engine(int plane, int speed, int throttle, int flags){
  int t = now_beat();
  if (stand_in_tell){
    int changed = !has_eng || plane != last_eng_plane || flags != last_eng_flags ||
                  iabs(speed - last_eng_spd) >= 120 || iabs(throttle - last_eng_thr) >= 16 ||
                  (flags != 0 && (t - last_eng_at) >= 6);
    if (changed){
      printf("[%d] engine %d %d %d %d\n", t, plane, speed, throttle, flags);
      last_eng_plane = plane;
      last_eng_spd = speed;
      last_eng_thr = throttle;
      last_eng_flags = flags;
      last_eng_at = t;
      has_eng = 1;
    }
  }
}

void audio_other(int slot, int kind, int speed, int dist_m, int approach, int pan){
  if (slot < 0 || slot >= OTHER_SLOTS) return;
  int t = now_beat();
  if (stand_in_tell){
    int changed = kind != last_oth_kind[slot] || iabs(dist_m - last_oth_dist[slot]) >= 10 ||
                  (kind != 0 && (t - last_oth_at[slot]) >= 6);
    if (changed){
      printf("[%d] other %d %d %d %d %d %d\n", t, slot, kind, speed, dist_m, approach, pan);
      last_oth_kind[slot] = kind;
      last_oth_dist[slot] = dist_m;
      last_oth_at[slot] = t;
    }
  }
}

int audio_line(int who, char* text){
  if (!text) return 0;
  stand_in_line_last = who;
  if (stand_in_tell) printf("[%d] line %d %s\n", now_beat(), who, text);
  return 0;
}

/* String equality helpers matching root/crt/string.h on the machine. */
int streq(char* a, char* b){ return !strcmp(a, b); }
/* The same for the first n letters. Both give 1 for equal. */
int strneq(char* a, char* b, unsigned n){ return !strncmp(a, b, n); }

/* The player's pictures are always complete (crew.h). */
int crew_settled(void){ return 1; }
