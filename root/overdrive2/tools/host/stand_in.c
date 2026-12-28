/* Host stand-in for audio.h when running the game without the Dioptase sound
 * process. Records every continuous and one-shot sound call tagged with the
 * exact 60 Hz picture beat (g_ticks, or audio_turn ticks when driven directly)
 * so host script runs with -hear can be rendered directly into picture-timed
 * WAV files by tools/listen.py. */
#include "host.h"
#include "../../audio.h"

extern int g_ticks;

int stand_in_tell;                   /* 1: log sound events to stdout (-hear) */
int stand_in_heard[SFX_COUNT];
int stand_in_music;
int stand_in_layers;
int stand_in_room = ROOM_OPEN;
int stand_in_said_count;
int stand_in_pace_count;
int stand_in_pass_count;
char stand_in_last_said[SAY_MAX + 1];

static int stand_in_ticks;
static int stand_in_music_at;

/* Cached continuous state to avoid redundant identical log lines per frame. */
static int has_eng;
static int last_eng_spd, last_eng_gear, last_eng_thr, last_eng_flags, last_eng_at;
static int has_road;
static int last_road_spd, last_road_phase, last_road_at;
static int has_surf;
static int last_surf_g, last_surf_drift, last_surf_chg, last_surf_scr;
static int last_other_kind[OTHER_COUNT];
static int last_other_at[OTHER_COUNT];
static int has_radio;
static int last_rec, last_tun, last_stall;
static int last_hum[HUM_COUNT];
static int last_mus_lvl = -1, last_sfx_lvl = -1;

/* Current 60 Hz picture beat: prefer audio_turn() if called, else g_ticks. */
static int now_beat(void){
  return stand_in_ticks ? stand_in_ticks : g_ticks;
}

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

void audio_engine(int speed, int gear, int throttle, int flags){
  int t = now_beat();
  if (stand_in_tell){
    int changed = !has_eng || gear != last_eng_gear || flags != last_eng_flags ||
                  iabs(throttle - last_eng_thr) >= 16 ||
                  iabs(speed - last_eng_spd) >= 25 || (t - last_eng_at) >= 6;
    if (changed){
      printf("[%d] engine %d %d %d %d\n", t, speed, gear, throttle, flags);
      last_eng_spd = speed;
      last_eng_gear = gear;
      last_eng_thr = throttle;
      last_eng_flags = flags;
      last_eng_at = t;
      has_eng = 1;
    }
  }
}

void audio_road(int speed, int phase){
  int t = now_beat();
  if (stand_in_tell){
    int wrap = has_road && phase >= 0 && last_road_phase >= 0 && phase < last_road_phase;
    int changed = !has_road || wrap || (phase < 0) != (last_road_phase < 0) ||
                  iabs(speed - last_road_spd) >= 35 || (t - last_road_at) >= 4;
    if (changed){
      printf("[%d] road %d %d\n", t, speed, phase);
      last_road_spd = speed;
      last_road_phase = phase;
      last_road_at = t;
      has_road = 1;
    }
  }
}

void audio_surface(int ground, int drift_angle, int drift_charge, int scrape){
  int t = now_beat();
  if (stand_in_tell){
    int changed = !has_surf || ground != last_surf_g || drift_charge != last_surf_chg ||
                  scrape != last_surf_scr || iabs(drift_angle - last_surf_drift) >= 4 ||
                  ((drift_angle == 0) != (last_surf_drift == 0));
    if (changed){
      printf("[%d] surface %d %d %d %d\n", t, ground, drift_angle, drift_charge, scrape);
      last_surf_g = ground;
      last_surf_drift = drift_angle;
      last_surf_chg = drift_charge;
      last_surf_scr = scrape;
      has_surf = 1;
    }
  }
}

void audio_pass(int kind, int speed, int side){
  stand_in_pass_count++;
  if (stand_in_tell) printf("[%d] pass kind %d speed %d side %d\n", now_beat(), kind, speed, side);
}

void audio_other(int slot, int kind, int speed, int dist_m, int closing, int pan){
  if (slot < 0 || slot >= OTHER_COUNT) return;
  int t = now_beat();
  if (stand_in_tell){
    int prev = last_other_kind[slot];
    if (kind != prev || (kind != VEH_NONE && (t - last_other_at[slot]) >= 4)){
      printf("[%d] other %d %d %d %d %d %d\n", t, slot, kind, speed, dist_m, closing, pan);
      last_other_kind[slot] = kind;
      last_other_at[slot] = t;
    }
  }
}

void audio_music(int piece){
  int t = now_beat();
  if (stand_in_tell && piece != stand_in_music) printf("[%d] music %d\n", t, piece);
  stand_in_music = piece;
  stand_in_music_at = t;
}

void audio_tune(int piece){
  int t = now_beat();
  if (stand_in_tell) printf("[%d] tune %d\n", t, piece);
  stand_in_music = piece;
  stand_in_music_at = t;
}

void audio_layers(int mask){
  if (stand_in_tell && mask != stand_in_layers) printf("[%d] layers %d\n", now_beat(), mask);
  stand_in_layers = mask;
}

void audio_last_lap(int on){
  if (stand_in_tell) printf("[%d] lastlap %d\n", now_beat(), on ? 1 : 0);
}

void audio_radio(int reception, int tunnel, int stall){
  if (stand_in_tell && (!has_radio || iabs(reception - last_rec) >= 8 ||
                        iabs(tunnel - last_tun) >= 8 || iabs(stall - last_stall) >= 8)){
    printf("[%d] radio %d %d %d\n", now_beat(), reception, tunnel, stall);
    last_rec = reception;
    last_tun = tunnel;
    last_stall = stall;
    has_radio = 1;
  }
}

void audio_say(int who, char* text, int mood){
  int i = 0;
  stand_in_said_count++;
  if (text){
    while (text[i] && i < SAY_MAX){
      stand_in_last_said[i] = text[i];
      i++;
    }
  }
  stand_in_last_said[i] = 0;
  if (stand_in_tell) printf("[%d] say who %d mood %d: %s\n", now_beat(), who, mood, stand_in_last_said);
}

void audio_say_stop(void){
  if (stand_in_tell) printf("[%d] saystop\n", now_beat());
}

int audio_say_busy(void){ return 0; }

void audio_pace(int dir, int grade, int flags){
  stand_in_pace_count++;
  if (stand_in_tell) printf("[%d] pace dir %d grade %d flags %d\n", now_beat(), dir, grade, flags);
}

void audio_shout(int driver, int hit){
  if (stand_in_tell) printf("[%d] shout driver %d hit %d\n", now_beat(), driver, hit ? 1 : 0);
}

void audio_room(int kind){
  if (stand_in_tell && kind != stand_in_room) printf("[%d] room %d\n", now_beat(), kind);
  stand_in_room = kind;
}

void audio_hum(int which, int near){
  if (which < 0 || which >= HUM_COUNT) return;
  int prev = last_hum[which];
  if (stand_in_tell && (iabs(near - prev) >= 8 || ((near == 0) != (prev == 0)))){
    printf("[%d] hum %d at %d\n", now_beat(), which, near);
    last_hum[which] = near;
  }
}

void audio_effect(int sound, int loud){
  if (sound > 0 && sound < SFX_COUNT && loud > 0) stand_in_heard[sound]++;
  if (stand_in_tell && loud > 0) printf("[%d] effect %d at %d\n", now_beat(), sound, loud);
}

void audio_bulb(int count){
  stand_in_heard[SFX_GP_BULB]++;
  if (stand_in_tell) printf("[%d] bulb %d\n", now_beat(), count);
}

void audio_blinker(int side, int rival){
  int sfx = rival ? (side == 0 ? SFX_HAZARD_THEIRS : SFX_BLINKER_THEIRS) : SFX_BLINKER_OURS;
  stand_in_heard[sfx]++;
  if (stand_in_tell) printf("[%d] blinker side %d rival %d\n", now_beat(), side, rival);
}

/* What the machine's string.h has and the C library of this one has not. */
int streq(char* a, char* b){ return !strcmp(a, b); }
int strneq(char* a, char* b, unsigned n){ return !strncmp(a, b, n); }
