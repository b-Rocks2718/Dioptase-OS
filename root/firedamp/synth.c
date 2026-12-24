/* The synthesizer; see synth.h. Runs in user mode, in the process of the sound
 * (sound.c) and on the development machine (tools/host/render.c). After
 * synth_init it never waits and never asks the system for anything: the two
 * files it plays from are mapped read-only, and everything else is its own.
 *
 * A block of 8 ms is made at half the rate of the device, in one bus:
 *
 *   1. music, stings, and the effects and loops that echo; then the room adds
 *      their echo, in place;
 *   2. the effects and loops that do not echo; then the muffle, a low-pass
 *      over all of it;
 *   3. the throats, and effects that must stay clear (menus); then a limiter
 *      that keeps the sum below full scale;
 *   4. the bus at twice the rate, SFX_WARN on top at that rate, and out.
 *
 * Every sound's loudness is worked out once a block and approached in a
 * straight line during the block, so that nothing jumps; one that ends goes
 * down to exactly 0 first (ramp). Gains have 12 fraction bits (UNIT is 1)
 * unless they say otherwise.
 *
 * Who steps back for whom: while Marl speaks, the music sinks to half, stings
 * to 0.7, the effects to half and the loops to a third, all but SFX_WARN and
 * what must stay (EFFECT_STAY: SFX_HURT); while a sting plays, the music sinks
 * to 0.35; a blast or a boss's cry (EFFECT_BIG) makes the loops sink to half
 * a moment; an effect that comes again and again (EFFECT_CROWD) steps back by
 * itself (synth_play); and the nearer the Damp (LOOP_GLOOM) is, the more of
 * everything else it swallows, muffled and quieter, for it is the absence of
 * sound. */
#include "plat.h"
#include "mix.h"
#include "bank.h"
#include "voice.h"
#include "sound.h"
#include "synth.h"

#define NOTES 24                     /* notes of the music that may sound at once */
#define STING_NOTES 12
#define EFFECT_NOTES 12

/* What a note is doing (Note.stage). */
#define FREE 0
#define ATTACK 1
#define DECAY 2                      /* and then the sustain */
#define RELEASE 3
#define HOLD 4                       /* as recorded, to its end: effects and grains */
#define ENDING 5                     /* going down to silence, then FREE */

#define FULL 65536                   /* an envelope at its top */
#define GONE 64                      /* an envelope below this is over: -60 dB */
#define QUIET (LEVEL_FULL >> 12)     /* a level of -72 dBFS */
#define UNIT 4096
#define FADE BLOCKS_PER_SECOND       /* blocks in which a piece fades out: 1 s */
#define WARM (BLOCKS_PER_SECOND * 4 / 25)    /* blocks before the first word of a line: 0.16 s */
#define COLD (25 * BLOCKS_PER_SECOND)        /* a pipe that has been quiet this long crackles as it warms */
/* How fast gains glide, as steps a block: the music makes room for the voice
 * within 0.3 s and comes back within 0.8 s; effects and loops get out of its
 * way at once (0.15 s from UNIT to nothing) and come back slowly (1.5 s), so
 * that the pause between two of Marl's sentences does not pump them; danger
 * comes in 1 s and goes in 3; the muffle moves in 0.3 s; the limiter lets go
 * within a second. */
#define DUCK_DOWN (UNIT * 10 / (6 * BLOCKS_PER_SECOND))
#define DUCK_UP (UNIT * 10 / (16 * BLOCKS_PER_SECOND))
#define DUCK_AWAY (UNIT * 100 / (15 * BLOCKS_PER_SECOND))
#define DUCK_BACK (UNIT * 10 / (15 * BLOCKS_PER_SECOND))
/* Where they go: under Marl, stings to 0.7, effects to a half and loops to a
 * third; under a blast or a cry, loops to a half for as long as the sound
 * lasts, BIG_MOST blocks at most. */
#define STINGS_UNDER_VOICE 2867
#define EFFECTS_UNDER_VOICE 2048
#define LOOPS_UNDER_VOICE 1365
#define LOOPS_UNDER_BIG 2048
#define BIG_MOST (3 * BLOCKS_PER_SECOND / 2)
/* An effect that comes again and again (EFFECT_CROWD): one that begins within
 * CROWDED blocks of the last of its kind is STEP_BACK softer than that one
 * was, CROWD_MOST at most, in 1/8 dB; a step-back wears off in a straight
 * line (in dB) within RECOVER blocks. At 8 a second this reaches 9 dB within
 * a second, at 5 a second it holds near 6 dB, at the hero's 3.75 (a spit
 * every 16 pictures, 0.27 s, which a quarter of a second would never catch)
 * near 5 dB, and one a second is never touched. */
#define CROWDED (BLOCKS_PER_SECOND * 3 / 10)
#define RECOVER (BLOCKS_PER_SECOND / 2)
#define STEP_BACK 20
#define CROWD_MOST 72
/* In a pack each has a blow of its own to warn of, and eight warnings in four
 * seconds warn of nothing. So within WARN_APART blocks of one only another that
 * is clearly louder (WARN_LOUDER, of 256) is heard, that is, nearer; but every
 * warning of a great one means another blow, and as long as its music plays all
 * of them are. */
#define WARN_APART (BLOCKS_PER_SECOND * 7 / 10)
#define WARN_LOUDER 40
/* A request for less than a loop's goal counts only once the goal has been
 * held this long, so that a loop the game asks for every other picture (the
 * lead's sound_loop keeps the loudest request of a picture) does not flutter;
 * it also delays the end of a loop by as much. */
#define LOOP_HOLD (BLOCKS_PER_SECOND / 4)
#define DANGER_IN (65536 / BLOCKS_PER_SECOND)
#define DANGER_OUT (65536 / (3 * BLOCKS_PER_SECOND))
#define MUFFLE_MOVE (65536 * 10 / (3 * BLOCKS_PER_SECOND))
#define LIMIT_BACK (UNIT / BLOCKS_PER_SECOND)
#define LIMIT 120795955              /* 0.9 of full scale: the bus is held below it */
#define VOICE_LEVEL 1560             /* of a throat: its words come out at about -17 dBFS rms */
#define PIPE 62                      /* samples sound takes along Marl's pipe and back: 5 ms, some 85 cm */
/* The room Marl's voice comes out into from the pipe: small and close. The
 * delays of its four echoes at ROOM_RATE (13, 19, 23 and 31 ms); what comes
 * back each time, for 0.25 s to fall by 60 dB (16 fraction bits, as bank.py
 * reckons a piece's room); the treble kept (15 bits); how loud the echo is
 * (32768: as loud as the voice); and blocks it may still ring once the pipe
 * is quiet. Wetter or longer, it fills the closure of a stop (the silence
 * that tells "t" from "h") and was heard as a tiled cavern; this fills it to
 * some 22 dB under the vowels. */
#define LAMP_WET 4500
#define LAMP_GAIN 18000
#define LAMP_DAMP 24575
#define LAMP_RING 60
/* Advice (synth_advise) comes from the same throat as the lines of the tubes,
 * but from beside Wick: its pipe echoes less (voice_near), and a cold pipe
 * does not crackle first. It begins in the next block if Marl has been
 * silent for ADVICE_GAP, and otherwise once that long has gone by since the
 * pipe last sounded, so that it never runs on from a line without a breath.
 * It ends softly, over ADVICE_FADE steps of 4 ms, when the map is shut or the
 * advice is asked again (synth_unadvise), and when a line of a tube begins.
 * A line of a tube is never cut off by advice: advice asked while one is
 * being said waits until it is over. */
#define ADVICE_FADE 30               /* 0.12 s */
#define ADVICE_GAP (BLOCKS_PER_SECOND / 4)   /* 0.25 s */

/* An address as a number, so that two may be subtracted, which bcc cannot do
 * with pointers. On the development machine the low 32 bits serve as well. */
#ifdef FIREDAMP_HOST
#define ADDRESS(p) ((int)(unsigned long long)(p))
#else
#define ADDRESS(p) ((int)(p))
#endif

/* A recording that sounds, and the envelope that shapes it. */
struct Note {
  struct Reading read;               /* what the loops of mix.s see */
  unsigned char* end;                /* the byte after the last that is played */
  int back;                          /* bytes from end back to where it loops; 0: it stops */
  int smooth;
  int stage;
  int env;                           /* 16 fraction bits */
  int left;                          /* blocks until it is let go */
  struct Instrument* ins;            /* whose envelope it has; 0 for none */
  int gain;                          /* loudness with the envelope at its top: 4096 is full scale */
  int what;                          /* layer of a note; effect of an effect */
  int kind;                          /* of an effect: EFFECT_WARN and EFFECT_CLEAR, and its room in bit 8 */
  int cents;                         /* pitch above the recording's, 1/256 semitones */
  int base;                          /* step at that pitch, 16 fraction bits */
  int wobble;                        /* phase of the vibrato */
};

/* Music or a sting as it plays. */
struct Player {
  struct Piece* piece;               /* 0: silence */
  int number;                        /* of the piece, MUSIC_ or MUSICS + STING_ */
  int block;                         /* within the piece */
  int next;                          /* its next event */
  int shift;                         /* semitones all its notes are moved by */
  struct Note* note;
  int notes;
};

/* One recording of a loop, played in grains that fade into each other. */
struct Strand {
  struct Note grain[2];
  int now;                           /* the grain that plays, or fades in */
  int left;                          /* blocks until the next one begins */
  int fading;                        /* blocks of the fade still to go */
};

/* A loop of sound.h. */
struct Loop {
  int goal;                          /* how near the game says it is, 0..256 */
  int asked;                         /* block in which goal was last asked for, or set */
  int near;                          /* how near it sounds: 8 more fraction bits */
  struct Strand strand[2];           /* the recording, and the one that comes in when it is near */
};

static unsigned char* bank;          /* data/sound.dat */
static struct BankHead* head;
static struct Recording* recordings;
static struct Instrument* instruments;
static struct Piece* pieces;
static struct Effect* effects;
static struct Texture* textures;
static struct Event* events;
static unsigned char* voice_bytes;   /* data/voice.dat */
static struct VoiceFile* voices;

static struct Note music_note[NOTES];
static struct Note sting_note[STING_NOTES];
static struct Note effect_note[EFFECT_NOTES];
static struct Player music;
static struct Player sting;
static int sting_level;              /* Piece.level of the last sting, kept while its notes ring on after it */
static struct Loop loops[LOOPS];
static struct Throat* throat;         /* [THROATS], in shared pages (synth_init) */
static int sung[THROATS];            /* loudness of what the singers sing, 0..255 */
static struct Note crackle;          /* the tube warming up */
static int warm;                     /* blocks still to come before the words */
static int spoke;                    /* block in which Marl's pipe last sounded */
static int waiting;                  /* the line to say after them, or -1 */
static int said;                     /* the loudest throat in the last block, but for advice */
static int advice_now;               /* the recording of advice that throat 0 says, or -1 */
static int advice_waits;             /* one to begin once throat 0 is free and no line waits, or -1 */
static struct Room* room;            /* in shared pages (synth_init) */
static struct Room* lamp;            /* Marl's: the same */
static int lamp_ring;                /* blocks it still rings */
static int room_full;                /* how much echo its piece wants (Piece.room_wet) */
static struct Pole muffler;

static int volume[9] = {0, 362, 512, 724, 1024, 1448, 2048, 2896, 4096};
static int voice_volume;
static int music_volume;
static int effect_volume;
static int music_gain;               /* music_volume, less what the Damp swallows */
static int wanted;                   /* the piece asked for */
static int fading;                   /* the gain of the piece that plays, out of FADE */
static int danger_goal;              /* 0..256 */
static int danger;                   /* 8 more fraction bits */
static int duck_music;               /* gains that make room for voice, stings and blasts (see the top) */
static int duck_stings;
static int duck_effects;
static int duck_loops;
static int big;                      /* blocks the loops still make room for a blast or a cry */
static int muffle_goal;              /* 0..256 */
static int muffle;                   /* 8 more fraction bits */
static int muffled;                  /* the muffler is on */
static int limit;                    /* the limiter's gain */
static int held[UP_HELD];            /* the last samples of the bus, for mix_up */
static int sounding;                 /* sounds mixed in the last block */
static int onsets;                   /* sounds begun so far (synth_onsets) */
static int stay_gain;                /* of effects in this block that stay while Marl speaks */
static int effect_gain;              /* of the other effects */
static int loop_gain;                /* of the loops */
static int started[SFXS];            /* block in which each effect of sound.h last began */
static int crowd[SFXS];              /* how far each stepped back when it last began, 1/8 dB */
static int warned;                   /* how loud the last SFX_WARN was asked for */
static unsigned char took[SFXS];     /* which of its recordings each played last */
static unsigned char took_crackle;   /* the same for CRACKLE, which is not one of them */
static int effects_on;               /* effects that sound */
static int blocks;                   /* made so far */
static unsigned seed;

/* ---- Numbers -------------------------------------------------------------- */

/* 2^(k / 12) and 2^(j / 384), with 30 fraction bits. */
static int semitone[12] = {
  1073741824, 1137589835, 1205234447, 1276901417, 1352829926, 1433273380,
  1518500250, 1608794974, 1704458901, 1805811301, 1913190429, 2026954652
};
static int finer[33] = {
  1073741824, 1075681754, 1077625190, 1079572136, 1081522600, 1083476588,
  1085434106, 1087395161, 1089359758, 1091327906, 1093299609, 1095274874,
  1097253708, 1099236118, 1101222108, 1103211687, 1105204861, 1107201636,
  1109202018, 1111206014, 1113213631, 1115224875, 1117239753, 1119258271,
  1121280436, 1123306254, 1125335733, 1127368878, 1129405696, 1131446194,
  1133490379, 1135538257, 1137589835
};

/* A change of pitch by `cents`, in 1/256 semitones, as a factor with 16
 * fraction bits; good within five octaves either way. */
static int ratio(int cents){
  int octave = 0;
  while (cents < 0){
    cents += 3072;
    octave--;
  }
  while (cents >= 3072){
    cents -= 3072;
    octave++;
  }
  int j = (cents & 255) >> 3;
  int fine = finer[j] + (((finer[j + 1] - finer[j]) * (cents & 7)) >> 3);
  int r = MULH(semitone[cents >> 8], fine) >> 12;
  return octave >= 0 ? r << octave : r >> -octave;
}

/* The step through a recording that makes it sound `cents` above the note it
 * was made at, when `rate` samples a second are made from it; 16 fraction
 * bits. */
static int step_of(struct Recording* rec, int cents, int rate){
  int base = rec->rate * 65536 / rate;
  return MULH(base << 8, ratio(cents) << 8);
}

/* How fast a recording is read: step has 16 fraction bits. */
static void set_step(struct Reading* r, int step){
  if (step < 1) step = 1;
  r->step_int = step >> 16;
  r->step_frac = (unsigned)(step & 65535) << 16;
}

/* a * b, where b has 16 fraction bits; both below 2^23. */
static int times16(int a, int b){ return MULH(a << 8, b << 8); }

/* The level of a Reading (mix.h) for two gains with 12 fraction bits, each
 * below 2 * UNIT: their product, with LEVEL_FULL for UNIT * UNIT. */
static int level_of(int a, int b){ return (a * b) << 5; }

/* A random number in 0..n-1, for n > 0. */
static int chance(int n){
  seed = seed * 1664525u + 1013904223u;
  return (int)(seed >> 8) % n;
}

/* A random number in -n..n. */
static int either(int n){ return n > 0 ? chance(2 * n + 1) - n : 0; }

/* One of `count` takes of a sound, at random but never the one it was last
 * time (*last), so that a sound that comes often does not hammer. */
static int another(int count, unsigned char* last){
  int k = 0;
  if (count > 1){
    k = chance(count - 1);
    if (k >= *last) k++;
  }
  *last = k;
  return k;
}

/* Move `now` toward `goal` by at most `up` or `down`. */
static int glide(int now, int goal, int up, int down){
  if (now < goal) return now + up < goal ? now + up : goal;
  return now - down > goal ? now - down : goal;
}

/* ---- Notes ---------------------------------------------------------------- */

/* Start a note at the beginning of a recording, silent until it is given a
 * level. */
static void begin(struct Note* v, int recording, int step, int smooth){
  struct Recording* rec = &recordings[recording];
  v->read.frac = 0;
  v->read.at = bank + rec->at;
  v->read.level = 0;
  v->read.slope = 0;
  set_step(&v->read, step);
  v->end = bank + rec->at + rec->length;
  v->back = rec->loop >= 0 ? rec->length - rec->loop : 0;
  v->smooth = smooth;
  v->ins = 0;
  v->env = FULL;
  v->wobble = 0;
}

/* Aim a note's level (a Reading's, mix.h) at `goal` by the end of the next n
 * samples, and say how many of them to mix: all, or fewer when it is to fall
 * silent and less than n is left of its level, so that it ends at exactly 0;
 * 0 when there is nothing to hear. The level gets to within n of the goal,
 * which is nothing at that scale. */
static int ramp(struct Note* v, int goal, int n){
  int slope = (goal - v->read.level) / n;
  if (slope == 0 && goal == 0){
    v->read.slope = -1;
    return v->read.level;
  }
  v->read.slope = slope;
  if (slope == 0 && v->read.level == 0) return 0;
  return n;
}

/* Mix n samples of a note into out, going round its loop if it has one.
 * Returns 0 if it came to its end instead. A reading that falls on whole
 * bytes, as an effect or a loop does at the rate it was made at, is the same
 * read either way, and mix_rough does it in two thirds of the time. */
static int sound(struct Note* v, int* out, int n){
  sounding++;
  while (n > 0){
    int k = n;
    int left = ADDRESS(v->end) - ADDRESS(v->read.at);
    if (left <= (v->read.step_int + 1) * n){
      /* The end may come within these: how many samples lie before it?
       * One too many reads only the two bytes after the end (bank.h). */
      int step = v->read.step_int << 16 | v->read.step_frac >> 16;
      if (step < 1) step = 1;
      k = ((left << 16) - (int)(v->read.frac >> 16) + step - 1) / step;
      if (k > n) k = n;
    }
    if (k > 0){
      if (v->smooth && (v->read.step_frac | v->read.frac)) mix_smooth(out, k, &v->read);
      else mix_rough(out, k, &v->read);
      out += k;
      n -= k;
    }
    if (v->read.at >= v->end){
      if (!v->back) return 0;
      v->read.at -= v->back;
    }
  }
  return 1;
}

/* A free note of a pool, or the one that will be missed least. */
static struct Note* take(struct Note* pool, int count){
  struct Note* best = pool;
  int least = 2147483647;
  for (int i = 0; i < count; i++){
    struct Note* v = &pool[i];
    if (v->stage == FREE) return v;
    int weight = v->read.level >> 2;                   /* below 2^28 */
    if (v->stage != RELEASE && v->stage != ENDING) weight += 1 << 28;
    if (weight < least){
      least = weight;
      best = v;
    }
  }
  return best;
}

/* Move a note's envelope on by a block. */
static void shape(struct Note* v){
  struct Instrument* ins = v->ins;
  if (v->stage == ATTACK){
    v->env += ins->attack > 0 ? FULL / ins->attack : FULL;
    if (v->env >= FULL){
      v->env = FULL;
      v->stage = DECAY;
    }
  } else if (v->stage == DECAY && v->env > ins->sustain){
    v->env = ins->sustain + times16(v->env - ins->sustain, ins->decay);
    if (v->env < GONE) v->stage = ENDING;
  } else if (v->stage == RELEASE){
    v->env = times16(v->env, ins->release);
    if (v->env < GONE) v->stage = ENDING;
  }
  if ((v->stage == ATTACK || v->stage == DECAY) && --v->left <= 0) v->stage = RELEASE;
  if (ins->vibrato){
    v->wobble += ins->speed;
    int cents = v->cents + MULH(ins->vibrato << 2, mix_sin(v->wobble));
    set_step(&v->read, MULH(v->base << 8, ratio(cents) << 8));
  }
}

/* A block of a note of music, whose layer has gain `gain`. A note that fades
 * and has come below -72 dBFS (QUIET) is over: its tail would cost as much as
 * the rest of it, and nobody can hear it under the others. */
static void play(struct Note* v, int* out, int gain){
  if (v->stage == FREE) return;
  if (v->stage != ENDING) shape(v);
  int goal = 0;
  if (v->stage != ENDING) goal = ((v->gain * (v->env >> 4) >> 8) * gain) << 1;   /* level_of with the envelope */
  if (goal < QUIET && (v->stage == DECAY || v->stage == RELEASE)){
    v->stage = ENDING;
    goal = 0;
  }
  int n = ramp(v, goal, HALF_BLOCK);
  if (n > 0 && !sound(v, out, n)) v->stage = FREE;
  else if (v->stage == ENDING && v->read.level == 0) v->stage = FREE;
}

/* ---- Music ---------------------------------------------------------------- */

/* Gain of layer k of a piece at the danger there is now, out of 256. */
static int layer_gain(struct Piece* p, int k){
  int d = danger >> 8;
  int g = p->near[k] + ((p->far[k] - p->near[k]) * d >> 8);
  if (p->from[k] > 0){
    int in = (d - p->from[k]) * 8;
    if (in <= 0) return 0;
    if (in < 256) g = g * in >> 8;
  }
  return g < 0 ? 0 : g > 256 ? 256 : g;
}

/* Sing line `line` of those that are sung, on throat k. */
static void sing(int k, int line, int loud){
  if (!voices || k <= 0 || k >= THROATS || line < 0 || line >= voices->sung) return;
  int r = voices->spoken + line;
  voice_say(&throat[k], voice_bytes + voices->at[VOICE_FIELDS * r], voices->at[VOICE_FIELDS * r + 1]);
  sung[k] = loud;
}

/* Begin a note of a piece; gain[] are those of its layers now. */
static void strike(struct Player* p, struct Event* e, int* gain){
  int layer = e->flags & EVENT_LAYER;
  if (e->instrument == SUNG){
    sing(1 + layer, e->pitch, e->loud);
    return;
  }
  if (!gain[layer]) return;
  struct Instrument* ins = &instruments[e->instrument];
  int tune = e->flags >> EVENT_TUNE_SHIFT;
  if (tune >= 32) tune -= 64;
  int pitch = (e->pitch + p->shift) * 256 + tune * 8;
  int z = 0;
  while (z < ZONES - 1 && ins->recording[z + 1] >= 0 && pitch > ins->top[z] * 256) z++;
  struct Recording* rec = &recordings[ins->recording[z]];
  struct Note* v = take(p->note, p->notes);
  onsets++;
  v->cents = pitch - rec->pitch;
  v->base = step_of(rec, 0, HALF_RATE);
  begin(v, ins->recording[z], step_of(rec, v->cents, HALF_RATE), ins->smooth);
  v->ins = ins;
  v->left = e->time;
  v->gain = ins->level * e->loud / 255;
  v->what = layer;
  if (ins->attack > 0){
    v->stage = ATTACK;
    v->env = 0;
  } else {
    /* Struck: it is loud from the first sample, which is silence anyway. */
    v->stage = DECAY;
    v->read.level = level_of(v->gain, gain[layer]);
  }
}

/* Start the notes of this block of a piece, and go on by one. */
static void sequence(struct Player* p, int* gain){
  struct Piece* piece = p->piece;
  if (!piece) return;
  int stop = piece->first + piece->count;
  while (p->next < stop && events[p->next].at <= p->block){
    strike(p, &events[p->next], gain);
    p->next++;
  }
  if (++p->block < piece->blocks) return;
  if (piece->again < 0){
    p->piece = 0;
    return;
  }
  p->block = piece->again;
  p->next = piece->first;
  while (p->next < stop && events[p->next].at < piece->again) p->next++;
}

/* Let all notes of a player go at once. */
static void silence(struct Player* p){
  for (int i = 0; i < p->notes; i++)
    if (p->note[i].stage != FREE) p->note[i].stage = ENDING;
}

/* Start a piece from its first note, or stop for 0. */
static void begin_piece(struct Player* p, int number){
  p->number = number;
  p->piece = number > 0 && number < head->pieces ? &pieces[number] : 0;
  p->block = 0;
  p->next = p->piece ? p->piece->first : 0;
}

/* Whether a piece sounds in the room there is. */
static int same_room(struct Piece* p){
  int same = room->gain == p->room_gain && room->damp == p->room_damp;
  for (int k = 0; k < 4; k++) same = same && room->delay[k] == p->room_delay[k];
  return same;
}

/* Go into the room of a piece. If it is another, what echoes in the old one
 * is cleared away; its echo has faded with the music by then (play_music), so
 * nothing is cut off that can be heard. */
static void enter(struct Piece* p){
  room_full = p->room_wet;
  room->wet = room_full;
  if (same_room(p)) return;
  for (int k = 0; k < 4; k++){
    room->delay[k] = p->room_delay[k];
    room->low[k] = 0;
    for (int i = 0; i < ROOM_LINE; i++) room->line[k][i] = 0;
  }
  room->last = 0;
  room->gain = p->room_gain;
  room->damp = p->room_damp;
}

/* The music for one block, into the bus. */
static void play_music(int* bus){
  /* A piece that is no longer wanted fades out; then the new one begins. One
   * that is wanted again before it has gone comes back. If the new one sounds
   * in another room, the echo fades with the old one. */
  struct Piece* next = wanted > 0 && wanted < head->pieces ? &pieces[wanted] : 0;
  if (wanted != music.number){
    if (fading > 0 && music.piece){
      fading--;
      room->wet = next && !same_room(next) ? room_full * fading / FADE : room_full;
    } else {
      silence(&music);
      begin_piece(&music, wanted);
      if (music.piece) enter(music.piece);
      fading = FADE;
    }
  } else if (fading < FADE){
    fading++;
    room->wet = room_full;
  }
  int gain[LAYERS];
  int sting_gain[LAYERS];
  int whole = music_gain * duck_music >> 12;
  struct Piece* p = music.piece;
  for (int k = 0; k < LAYERS; k++){
    gain[k] = 0;
    if (p) gain[k] = (p->level * fading / FADE) * (whole * layer_gain(p, k) >> 8) >> 12;
  }
  sequence(&music, gain);
  for (int i = 0; i < NOTES; i++){
    struct Note* v = &music_note[i];
    if (v->stage != FREE) play(v, bus, gain[v->what]);
  }
  /* A sting is not ducked for itself. When its last bar is over (sequence
   * sets sting.piece to 0) its notes keep the gain they had and ring out:
   * with a gain of 0 they were cut off within a block. */
  if (sting.piece) sting_level = sting.piece->level;
  for (int k = 0; k < LAYERS; k++)
    sting_gain[k] = sting_level * (music_gain * duck_stings >> 12) >> 12;
  sequence(&sting, sting_gain);
  for (int i = 0; i < STING_NOTES; i++){
    struct Note* v = &sting_note[i];
    if (v->stage != FREE) play(v, bus, sting_gain[v->what]);
  }
}

/* ---- Effects and loops ---------------------------------------------------- */

/* The gain in this block of an effect with these flags (Effect.flags):
 * SFX_WARN above everything, what must stay as if Marl were silent, the
 * rest as effect_gain says. */
static int gain_for(int flags){
  return flags & EFFECT_WARN ? effect_volume : flags & EFFECT_STAY ? stay_gain : effect_gain;
}

/* A block of the effects of one kind (Note.kind). */
static void play_effects(int* out, int kind, int n){
  if (!effects_on) return;
  for (int i = 0; i < EFFECT_NOTES; i++){
    struct Note* v = &effect_note[i];
    if (v->stage == FREE || v->kind != kind) continue;
    int goal = v->stage == ENDING ? 0 : level_of(v->gain, gain_for(effects[v->what].flags));
    int k = ramp(v, goal, n);
    if (k > 0 && !sound(v, out, k)) v->stage = FREE;
    else if (k == 0 && v->stage == ENDING) v->stage = FREE;
    if (v->stage == FREE) effects_on--;
  }
}

/* A block of one recording of a loop, at gain `goal` (UNIT is full). A loop that goes
 * round and round (grain 0) begins its second recording where the time of
 * the first one is (`with`, a Note, or 0), so that the two keep in step even
 * when they are made at different rates. */
static void play_strand(struct Strand* s, struct Texture* t, int recording, int goal, int cents, int* out,
                        struct Note* with){
  if (!goal && s->grain[0].read.level == 0 && s->grain[1].read.level == 0) return;
  struct Recording* rec = &recordings[recording];
  int step = step_of(rec, cents, HALF_RATE);
  if (t->grain <= 0){
    /* Round and round, from where it was. */
    struct Note* g = &s->grain[0];
    if (g->stage == FREE){
      begin(g, recording, step, t->smooth);
      g->stage = HOLD;
      if (with && with->stage != FREE){
        struct Recording* other = &recordings[t->recording];
        int done = ADDRESS(with->read.at) - ADDRESS(bank + other->at);
        if (done > 0 && done < other->length && other->length < 65536 && rec->length < 65536)
          g->read.at += ((done << 12) / other->length * rec->length) >> 12;
      }
    }
    set_step(&g->read, step);
    int n = ramp(g, level_of(goal, UNIT), HALF_BLOCK);
    if (n > 0) sound(g, out, n);
    return;
  }
  if (s->left <= 0){
    /* A new grain from anywhere: the recording loops from end to beginning. */
    s->now ^= 1;
    struct Note* g = &s->grain[s->now];
    begin(g, recording, step, t->smooth);
    g->read.at += chance(rec->length);
    g->stage = HOLD;
    s->fading = t->fade > 0 ? t->fade : 1;
    s->left = t->grain + s->fading;
  }
  s->left--;
  /* Equal power: the two are unrelated, so their powers add. */
  int in = UNIT;
  int out_gain = 0;
  if (s->fading > 0){
    int fade = t->fade > 0 ? t->fade : 1;
    int angle = (fade - s->fading + 1) * 16384 / fade;
    in = mix_sin(angle) >> 18;
    out_gain = mix_sin(16384 - angle) >> 18;
    s->fading--;
  }
  for (int k = 0; k < 2; k++){
    struct Note* g = &s->grain[k];
    if (g->stage == FREE) continue;
    set_step(&g->read, step);
    int n = ramp(g, level_of(goal, k == s->now ? in : out_gain), HALF_BLOCK);
    if (n > 0) sound(g, out, n);
    else if (k != s->now) g->stage = FREE;
  }
}

/* A block of the loops whose room is `room`. */
static void play_loops(int* out, int echo){
  for (int k = 0; k < LOOPS && k < head->loops; k++){
    struct Texture* t = &textures[k];
    if (t->room != echo) continue;
    struct Loop* l = &loops[k];
    int step = ((l->goal << 8) - l->near) * t->glide >> 8;
    if (step == 0 && l->goal << 8 != l->near) step = l->goal << 8 > l->near ? 1 : -1;
    l->near += step;
    int gain = t->level * l->near >> 16;
    int cents = t->bend * l->near >> 16;
    play_strand(&l->strand[0], t, t->recording, gain * loop_gain >> 12, cents, out, 0);
    if (t->more >= 0){
      int more = 2 * l->near - 65536;
      if (more < 0) more = 0;
      play_strand(&l->strand[1], t, t->more, (t->level * more >> 16) * loop_gain >> 12, cents, out,
                  &l->strand[0].grain[0]);
    }
  }
}

/* ---- Throats -------------------------------------------------------------- */

/* Give a recording to Marl's throat: a line of a tube (near 0) or advice. */
static void say(int r, int near){
  voice_near(&throat[0], near);
  voice_say(&throat[0], voice_bytes + voices->at[VOICE_FIELDS * r], voices->at[VOICE_FIELDS * r + 1]);
}

/* Throats first..last for one block, into the bus: Marl (0) through the
 * pipe into the room that it leads to, those who sing (1..3) into the bus
 * before the room of the music, which takes them in too. */
static void play_throats(int* bus, int first, int last){
  int buf[HALF_BLOCK];
  for (int k = first; k <= last; k++){
    struct Throat* t = &throat[k];
    int fed = 0;
    if (k == 0 && crackle.stage != FREE){
      mix_clear(buf, HALF_BLOCK);
      int n = ramp(&crackle, crackle.stage == ENDING ? 0 : level_of(crackle.gain, UNIT), HALF_BLOCK);
      if (n == 0 || !sound(&crackle, buf, n)) crackle.stage = FREE;
      fed = 1;
    }
    if (k == 0 && waiting >= 0 && --warm <= 0){
      say(waiting, 0);
      waiting = -1;
      advice_now = -1;
    }
    if (k == 0 && waiting < 0 && advice_waits >= 0 && blocks - spoke >= ADVICE_GAP){
      advice_now = advice_waits;
      advice_waits = -1;
      say(advice_now, 1);
    }
    int busy = fed || voice_busy(t);
    if (k == 0 && busy) spoke = blocks;
    if (k == 0) lamp_ring = busy ? LAMP_RING : lamp_ring > 0 ? lamp_ring - 1 : 0;
    if (!busy && (k > 0 || lamp_ring <= 0)) continue;
    if (!fed) mix_clear(buf, HALF_BLOCK);
    if (busy){
      int loud = voice_block(t, buf, fed);
      if (loud > said && (k > 0 || advice_now < 0)) said = loud;
      if (k == 0 && t->left <= 0) advice_now = -1;
    }
    int gain = voice_volume;
    if (k > 0) gain = (music_gain * fading / FADE) * sung[k] / 255;
    else mix_room(buf, buf, HALF_BLOCK, lamp);
    mix_add(bus, buf, HALF_BLOCK, gain * VOICE_LEVEL >> 12);
    sounding++;
  }
}

/* ---- The rest ------------------------------------------------------------- */

/* Low-pass the bus as far as muffle (with what the Damp swallows) says. */
static void play_muffle(int* bus, int gloom){
  int goal = muffle_goal << 8;
  if (gloom > goal) goal = gloom;
  muffle = glide(muffle, goal, MUFFLE_MOVE, MUFFLE_MOVE);
  if (muffle <= 0){
    muffled = 0;
    return;
  }
  /* From 5 kHz down by four octaves. */
  int f = 5000 * ratio(-(muffle * 12288 >> 16)) >> 16;
  mix_tune(&muffler, f, f * 3 / 2);
  if (!muffled){
    /* It begins as nearly nothing: start it where the signal is. */
    muffler.y1 = bus[0];
    muffler.y2 = bus[0];
    muffled = 1;
  }
  mix_pole(bus, bus, HALF_BLOCK, &muffler);
}

/* Hold the bus below LIMIT: down at once, up again within a second. */
static void play_limit(int* bus){
  int peak = 0;
  for (int i = 0; i < HALF_BLOCK; i++){
    int x = bus[i];
    if (x < 0) x = -x;
    if (x > peak) peak = x;
  }
  peak >>= 12;
  if (peak > 0 && peak * (limit >> 4) > LIMIT >> 4) limit = LIMIT / peak;
  else limit = glide(limit, UNIT, LIMIT_BACK, 0);
  if (limit < UNIT)
    for (int i = 0; i < HALF_BLOCK; i++) bus[i] = (bus[i] >> 12) * limit;
}

/* Which kinds of effect sound at all, as bits of KIND_ numbers, so that the
 * passes of synth_block skip those that none of the effects has. */
#define KIND_PLAIN 1
#define KIND_ROOM 2
#define KIND_CLEAR 4
#define KIND_CLEAR_ROOM 8
#define KIND_WARN 16
#define KIND_WARN_ROOM 32
static int kinds(void){
  int on = 0;
  if (!effects_on) return 0;
  for (int i = 0; i < EFFECT_NOTES; i++){
    struct Note* v = &effect_note[i];
    if (v->stage == FREE) continue;
    int kind = v->kind & (EFFECT_WARN | EFFECT_CLEAR);
    int bit = kind & EFFECT_WARN ? KIND_WARN : kind & EFFECT_CLEAR ? KIND_CLEAR : KIND_PLAIN;
    on |= v->kind & 256 ? bit << 1 : bit;
  }
  return on;
}

void synth_block(short* pcm){
  int bus[HALF_BLOCK];
  int full[BLOCK];
  sounding = 0;
  blocks++;
  mix_clear(bus, HALF_BLOCK);
  if (!bank){
    mix_up(full, bus, HALF_BLOCK, held);
    mix_out(pcm, full, BLOCK);
    return;
  }
  /* Who steps back for whom (see the top). */
  int speaking = waiting >= 0 || throat[0].left > 0;
  int duck = speaking ? 2048 : UNIT;
  if (sting.piece && 1434 < duck) duck = 1434;
  duck_music = glide(duck_music, duck, DUCK_UP, DUCK_DOWN);
  duck_stings = glide(duck_stings, speaking ? STINGS_UNDER_VOICE : UNIT, DUCK_UP, DUCK_DOWN);
  duck_effects = glide(duck_effects, speaking ? EFFECTS_UNDER_VOICE : UNIT, DUCK_BACK, DUCK_AWAY);
  duck = speaking ? LOOPS_UNDER_VOICE : UNIT;
  if (big > 0){
    big--;
    if (LOOPS_UNDER_BIG < duck) duck = LOOPS_UNDER_BIG;
  }
  duck_loops = glide(duck_loops, duck, DUCK_BACK, DUCK_AWAY);
  int gloom = loops[LOOP_GLOOM].near;                    /* 0..65536 */
  danger = glide(danger, danger_goal << 8, DANGER_IN, DANGER_OUT);
  stay_gain = effect_volume * (UNIT - (gloom >> 5)) >> 12;
  effect_gain = stay_gain * duck_effects >> 12;
  loop_gain = stay_gain * duck_loops >> 12;
  music_gain = music_volume * (UNIT - (gloom >> 5)) >> 12;

  int on = kinds();
  said = 0;
  play_music(bus);
  if (on & KIND_ROOM) play_effects(bus, 256, HALF_BLOCK);
  play_loops(bus, 1);
  play_throats(bus, 1, THROATS - 1);
  if (room->wet && (room->delay[0] | room->delay[1] | room->delay[2] | room->delay[3]))
    mix_room(bus, bus, HALF_BLOCK, room);
  if (on & KIND_PLAIN) play_effects(bus, 0, HALF_BLOCK);
  play_loops(bus, 0);
  play_muffle(bus, gloom * 5 / 8);
  if (on & KIND_CLEAR) play_effects(bus, EFFECT_CLEAR, HALF_BLOCK);
  if (on & KIND_CLEAR_ROOM) play_effects(bus, EFFECT_CLEAR | 256, HALF_BLOCK);
  play_throats(bus, 0, 0);
  play_limit(bus);

  mix_up(full, bus, HALF_BLOCK, held);
  if (on & KIND_WARN) play_effects(full, EFFECT_WARN, BLOCK);
  if (on & KIND_WARN_ROOM) play_effects(full, EFFECT_WARN | 256, BLOCK);
  mix_out(pcm, full, BLOCK);
}

/* ---- Orders --------------------------------------------------------------- */

/* How loud the voice, the music and everything else are, 0 .. 8 each. */
void synth_levels(int voice, int music_level, int effect_level){
  voice_volume = volume[voice < 0 ? 0 : voice > 8 ? 8 : voice];
  music_volume = volume[music_level < 0 ? 0 : music_level > 8 ? 8 : music_level];
  effect_volume = volume[effect_level < 0 ? 0 : effect_level > 8 ? 8 : effect_level];
}

/* A gain of effect `effect`, less what it has stepped back (crowd). 1/8 dB
 * is 64/256 semitone near enough (63.8), so ratio does the sum. */
static int stepped_back(int effect, int gain){
  return crowd[effect] ? gain * ratio(-crowd[effect] * 64) >> 16 : gain;
}

/* An effect in a voice that is free, or in that of the one that has been going on
 * longest. One that comes again and again (EFFECT_CROWD) steps back by itself
 * (CROWDED); a big one makes the loops step back for as long as it lasts; a
 * steep one (EFFECT_STEEP) is as loud as `loud` squared, so that the soft
 * ones of its kind are much softer and the hardest as loud as ever. */
void synth_play(int effect, int loud, int pitch){
  if (!bank || effect < 0 || effect >= head->effects || effect >= SFXS) return;
  struct Effect* e = &effects[effect];
  if (e->count <= 0 || loud <= 0) return;
  if (loud > 256) loud = 256;
  if (e->flags & EFFECT_STEEP) loud = loud * loud >> 8;
  if (loud <= 0) return;
  /* Twice in one block is once, as loud as the louder. */
  if (started[effect] == blocks){
    int louder = stepped_back(effect, e->level * loud >> 8);
    for (int i = 0; i < EFFECT_NOTES; i++){
      struct Note* v = &effect_note[i];
      if (v->stage == HOLD && v->what == effect && v->gain < louder) v->gain = louder;
    }
    return;
  }
  if (e->flags & EFFECT_WARN){
    int alone = wanted >= MUSIC_BOSS && wanted <= MUSIC_DAMP;
    if (!alone && blocks - started[effect] < WARN_APART && loud < warned + WARN_LOUDER) return;
    warned = loud;
  }
  if (e->flags & EFFECT_CROWD){
    /* What it stepped back last time, worn off since, and a step more if the
     * last one was not long ago. */
    int since = blocks - started[effect];
    int back = since < RECOVER ? crowd[effect] * (RECOVER - since) / RECOVER : 0;
    if (since < CROWDED) back += STEP_BACK;
    crowd[effect] = back < CROWD_MOST ? back : CROWD_MOST;
  }
  started[effect] = blocks;
  onsets++;
  if (pitch < 32) pitch = 32;
  if (pitch > 2048) pitch = 2048;
  int which = e->recording + another(e->count, &took[effect]);
  struct Recording* rec = &recordings[which];
  int step = step_of(rec, either(e->spread), e->flags & EFFECT_WARN ? RATE : HALF_RATE);
  struct Note* v = take(effect_note, EFFECT_NOTES);
  if (v->stage == FREE) effects_on++;
  begin(v, which, MULH(step << 8, pitch << 16), e->smooth);
  v->stage = HOLD;
  v->what = effect;
  v->kind = (e->flags & (EFFECT_WARN | EFFECT_CLEAR)) | e->room << 8;
  v->gain = stepped_back(effect, e->level * loud >> 8);
  v->gain += v->gain * either(e->wobble) >> 8;
  /* Recordings begin with their attack: loud from the first sample. */
  v->read.level = level_of(v->gain, gain_for(e->flags));
  if (e->flags & EFFECT_BIG){
    /* Blocks it lasts at its own pitch: a recording is made at HALF_RATE or RATE. */
    int lasts = rec->length / (rec->rate / BLOCKS_PER_SECOND);
    if (lasts > BIG_MOST) lasts = BIG_MOST;
    if (lasts > big) big = lasts;
  }
}

/* How near a loop is to be (0..256). A request for less than the goal counts
 * only once the goal has been held LOOP_HOLD blocks (see there). */
void synth_loop(int loop, int near){
  if (loop < 0 || loop >= LOOPS) return;
  struct Loop* l = &loops[loop];
  near = near < 0 ? 0 : near > 256 ? 256 : near;
  if (near >= l->goal || blocks - l->asked >= LOOP_HOLD){
    l->goal = near;
    l->asked = blocks;
  }
}

/* The piece that plays next. The one before it fades first. */
void synth_music(int piece){
  if (piece < 0 || piece >= MUSICS) piece = MUSIC_NONE;
  wanted = piece;
}

/* How near danger is, 0 .. 256: the layers of the music that belong to it come up. */
void synth_danger(int amount){
  danger_goal = amount < 0 ? 0 : amount > 256 ? 256 : amount;
}

/* It plays over the music, which keeps out of its way until it is over. */
void synth_sting(int which){
  if (!bank || which < 0 || which >= STINGS || MUSICS + which >= head->pieces) return;
  silence(&sting);
  begin_piece(&sting, MUSICS + which);
  /* Into the key of the music; stings are written in D. */
  int shift = (music.piece ? music.piece->key : 0) - sting.piece->key;
  shift = (shift % 12 + 12) % 12;
  sting.shift = shift > 6 ? shift - 12 : shift;
}

/* A line of Marl's; one that is still being said is broken off. A pipe that
 * has been quiet for COLD blocks crackles first, as it warms. */
void synth_say(int line){
  if (!voices || line < 0 || line >= voices->spoken) return;
  if (advice_now >= 0) voice_fade(&throat[0], ADVICE_FADE);
  else voice_hush(&throat[0]);
  waiting = line;
  warm = WARM;
  /* Only a pipe that has gone cold crackles before it speaks. */
  if (blocks - spoke >= COLD && head->effects > CRACKLE && effects[CRACKLE].count > 0){
    struct Effect* e = &effects[CRACKLE];
    int which = e->recording + another(e->count, &took_crackle);
    begin(&crackle, which, step_of(&recordings[which], either(e->spread), HALF_RATE), e->smooth);
    crackle.stage = HOLD;
    onsets++;
    crackle.gain = e->level;
  }
}

/* The voice stops, with everything that waits behind it. */
void synth_hush(void){
  if (!voices) return;
  voice_hush(&throat[0]);
  waiting = -1;
  advice_waits = -1;
  if (crackle.stage != FREE) crackle.stage = ENDING;
}

/* The recording of map `map`'s advice made from a text with this num_sum, or -1
 * (check_voices has seen that the advice of each map lies inside the file). */
static int advice_of(int map, int sum){
  if (!voices || map < 0 || map >= VOICE_MAPS) return -1;
  int first = voices->advice[2 * map];
  int end = first + voices->advice[2 * map + 1];
  for (int r = first; r < end; r++) if (voices->at[VOICE_FIELDS * r + 2] == sum) return r;
  return -1;
}

/* Advice that is being said and asked for again goes on; other advice makes
 * way for it softly; a line of a tube is let finish (see ADVICE_FADE). Advice
 * that has no recording is not said at all, but still ends what was being
 * said: that was about something else. */
void synth_advise(int map, int sum){
  int r = advice_of(map, sum);
  if (r >= 0 && r == advice_now && throat[0].left > 0 && !throat[0].fading) return;
  advice_waits = r;
  if (advice_now >= 0) voice_fade(&throat[0], ADVICE_FADE);
}

void synth_unadvise(void){
  advice_waits = -1;
  if (advice_now >= 0) voice_fade(&throat[0], ADVICE_FADE);
}

int synth_advising(void){ return advice_waits >= 0 || (advice_now >= 0 && throat[0].left > 0); }

/* How much everything sounds as if under water, 0 .. 256. */
void synth_muffle(int amount){
  muffle_goal = amount < 0 ? 0 : amount > 256 ? 256 : amount;
}

int synth_voice(void){ return said; }

int synth_speaking(void){ return voices && (waiting >= 0 || throat[0].left > 0); }

int synth_sounding(void){ return sounding; }

int synth_onsets(void){ return onsets; }

int synth_limit(void){ return limit; }

/* ---- Beginning ------------------------------------------------------------ */

/* Whether a table of `count` items of `size` bytes at `at` lies within the
 * bank. */
static int inside(int at, int count, int size, int bytes){
  return at >= 0 && count >= 0 && at <= bytes && count <= (bytes - at) / size;
}

/* Check what the bank says against its size, so that nothing can be read
 * from outside it later. Returns 0, or -1 after saying what is wrong. */
static int check_bank(int bytes){
  int args[4];
  head = (struct BankHead*)bank;
  if (bytes < (int)sizeof(struct BankHead) || head->magic != BANK_MAGIC){
    plat_log("firedamp sound: data/sound.dat is not a bank of sounds\n", 0);
    return -1;
  }
  if (!inside(head->recording_at, head->recordings, sizeof(struct Recording), bytes)
      || !inside(head->instrument_at, head->instruments, sizeof(struct Instrument), bytes)
      || !inside(head->piece_at, head->pieces, sizeof(struct Piece), bytes)
      || !inside(head->effect_at, head->effects, sizeof(struct Effect), bytes)
      || !inside(head->loop_at, head->loops, sizeof(struct Texture), bytes)
      || !inside(head->event_at, head->events, sizeof(struct Event), bytes)){
    plat_log("firedamp sound: a table of data/sound.dat lies outside its %d bytes\n", &bytes);
    return -1;
  }
  recordings = (struct Recording*)(bank + head->recording_at);
  instruments = (struct Instrument*)(bank + head->instrument_at);
  pieces = (struct Piece*)(bank + head->piece_at);
  effects = (struct Effect*)(bank + head->effect_at);
  textures = (struct Texture*)(bank + head->loop_at);
  events = (struct Event*)(bank + head->event_at);
  for (int i = 0; i < head->recordings; i++){
    struct Recording* r = &recordings[i];
    if (r->at < 0 || r->length <= 0 || r->at + r->length + 2 > bytes || r->loop >= r->length
        || r->rate <= 0 || r->rate > 32767){
      args[0] = i;
      args[1] = r->at;
      args[2] = r->length;
      plat_log("firedamp sound: recording %d (at %d, %d bytes) is broken\n", args);
      return -1;
    }
  }
  for (int i = 0; i < head->instruments; i++)
    for (int z = 0; z < ZONES; z++){
      int r = instruments[i].recording[z];
      if (r >= head->recordings || (z == 0 && r < 0)){
        args[0] = i;
        args[1] = r;
        plat_log("firedamp sound: instrument %d plays recording %d, which is not there\n", args);
        return -1;
      }
    }
  for (int i = 0; i < head->pieces; i++){
    struct Piece* p = &pieces[i];
    if (p->first < 0 || p->count < 0 || p->first + p->count > head->events || p->blocks <= 0
        || p->again >= p->blocks){
      args[0] = i;
      plat_log("firedamp sound: piece %d is broken\n", args);
      return -1;
    }
    for (int k = 0; k < 4; k++)
      if (p->room_delay[k] < 0 || p->room_delay[k] >= ROOM_LINE){
        args[0] = i;
        plat_log("firedamp sound: the room of piece %d is too large\n", args);
        return -1;
      }
  }
  for (int i = 0; i < head->events; i++){
    int ins = events[i].instrument;
    if (ins != SUNG && ins >= head->instruments){
      args[0] = i;
      args[1] = ins;
      plat_log("firedamp sound: event %d plays instrument %d, which is not there\n", args);
      return -1;
    }
  }
  for (int i = 0; i < head->effects; i++)
    if (effects[i].count > 0
        && (effects[i].recording < 0 || effects[i].recording + effects[i].count > head->recordings)){
      args[0] = i;
      plat_log("firedamp sound: effect %d plays recordings that are not there\n", args);
      return -1;
    }
  for (int i = 0; i < head->loops; i++){
    struct Texture* t = &textures[i];
    if (t->recording < 0 || t->recording >= head->recordings || t->more >= head->recordings
        || recordings[t->recording].loop != 0 || (t->more >= 0 && recordings[t->more].loop != 0)){
      args[0] = i;
      plat_log("firedamp sound: loop %d plays a recording that is not there or does not loop\n", args);
      return -1;
    }
  }
  return 0;
}

/* The same for the voice. */
static int check_voices(int bytes){
  int args[2];
  voices = (struct VoiceFile*)voice_bytes;
  if (bytes < VOICE_HEAD || voices->magic != VOICE_MAGIC || voices->count < 0 || voices->spoken < 0
      || voices->sung < 0 || voices->spoken + voices->sung > voices->count
      || voices->count > (bytes - VOICE_HEAD) / (4 * VOICE_FIELDS)){
    plat_log("firedamp sound: data/voice.dat is not a file of voices of this version (make it with tools/sound/voice.py)\n", 0);
    return -1;
  }
  for (int m = 0; m < VOICE_MAPS; m++){
    int first = voices->advice[2 * m];
    int count = voices->advice[2 * m + 1];
    if (first < voices->spoken + voices->sung || count < 0 || count > voices->count - first){
      args[0] = m;
      args[1] = first;
      plat_log("firedamp sound: the advice of map %d (from recording %d) lies outside data/voice.dat\n", args);
      return -1;
    }
  }
  for (int i = 0; i < voices->count; i++){
    int at = voices->at[VOICE_FIELDS * i];
    int frames = voices->at[VOICE_FIELDS * i + 1];
    /* A frame takes at least one byte, and at most 4 + VOICE_FRAME. */
    if (at < 0 || frames < 2 || at > bytes || frames > (bytes - at)){
      args[0] = i;
      args[1] = at;
      plat_log("firedamp sound: voice %d (at %d) lies outside data/voice.dat\n", args);
      return -1;
    }
  }
  return 0;
}

/* A file that is mapped is read from the disk a page at a time, the first time
 * the page is touched (docs/vmem.md, FRAME_SIZE). */
#define FILE_PAGE 4096

/* Bytes read by synth_ready, summed only so that the reads are kept. */
static int ready;

void synth_ready(void){
  if (!bank) return;
  /* check_bank has seen that every recording, with its two guard bytes, lies
   * inside the file. Neighbours share pages: touching one twice costs
   * nothing more. */
  for (int i = 0; i < head->effects; i++){
    struct Effect* e = &effects[i];
    if (!(e->flags & EFFECT_READY)) continue;
    for (int k = 0; k < e->count; k++){
      struct Recording* r = &recordings[e->recording + k];
      int end = r->at + r->length + 2;
      for (int at = r->at; at < end; at += FILE_PAGE) ready += bank[at];
      ready += bank[end - 1];
    }
  }
}

int synth_init(void){
  int bytes = 0;
  int voice_size = 0;
  /* The large tables are not part of the program (sound.h): they lie in pages
   * that the game shares with the process of the sound, of which only that
   * process writes these. */
  if (!room) room = (struct Room*)plat_shared_pages(sizeof(struct Room));
  if (!lamp) lamp = (struct Room*)plat_shared_pages(sizeof(struct Room));
  if (!throat) throat = (struct Throat*)plat_shared_pages(THROATS * sizeof(struct Throat));
  if (!room || !lamp || !throat || voice_init()){
    plat_log("firedamp sound: no shared memory for the rooms, the throats and their source\n", 0);
    return -1;
  }
  bank = (unsigned char*)plat_map_file("/firedamp/data/sound.dat", &bytes);
  voice_bytes = (unsigned char*)plat_map_file("/firedamp/data/voice.dat", &voice_size);
  if (!bank || !voice_bytes){
    plat_log("firedamp sound: data/sound.dat or data/voice.dat cannot be read\n", 0);
    bank = 0;
    return -1;
  }
  if (check_bank(bytes) || check_voices(voice_size)){
    bank = 0;
    voices = 0;
    return -1;
  }
  music.note = music_note;
  music.notes = NOTES;
  sting.note = sting_note;
  sting.notes = STING_NOTES;
  /* The others sing from other pipes, longer ones. */
  for (int k = 0; k < THROATS; k++) voice_open(&throat[k], 0x2545F491 * (k + 1), PIPE + 9 * k);
  lamp->delay[0] = 81;
  lamp->delay[1] = 119;
  lamp->delay[2] = 144;
  lamp->delay[3] = 194;
  lamp->gain = LAMP_GAIN;
  lamp->damp = LAMP_DAMP;
  lamp->wet = LAMP_WET;
  for (int i = 0; i < SFXS; i++) started[i] = -WARN_APART;   /* the longest time that counts */
  waiting = -1;
  advice_now = -1;
  advice_waits = -1;
  spoke = -COLD;
  seed = 0x9E3779B9;
  limit = UNIT;
  duck_music = UNIT;
  duck_stings = UNIT;
  duck_effects = UNIT;
  duck_loops = UNIT;
  synth_levels(8, 8, 8);
  return 0;
}
