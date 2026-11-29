#include "../crt/sys.h"
#include "game.h"
#include "plat.h"

/*
 * Sound: a forked synthesizer process that owns the audio device (25 kHz
 * signed 16-bit mono, docs/syscalls.md "Audio") and generates everything it
 * plays: a slow generative score (a pad that follows a four-chord cycle,
 * plucked notes drawn from a pentatonic scale, and an echo over both) and
 * the game's sound effects.
 *
 * The game process talks to it through a block of shared memory: a ring of
 * requested effects, what the music should follow (time of day, depth
 * underground, title screen), and a heartbeat. The synthesizer exits when
 * its epoch is moved on or the heartbeat goes stale.
 */

#define SAMPLE_RATE 25000
#define CHUNK 256                   /* samples generated per pass, about 10 ms */
#define BUFFER_TARGET 4096          /* bytes kept queued: enough to ride out a busy core, */
                                    /* short enough that effects sound prompt */
#define EVENT_RING 64
/* How long the synthesizer sleeps once the queue is full. A jiffy is about a
 * third of a millisecond when the system keeps to its 3,000-Hz timer (and
 * three times that on an emulator whose core 0 runs slow), so this is a few
 * milliseconds: a fraction of what a chunk plays for and of the queue. Waking
 * every jiffy instead cost a tenth of the core in system calls, which the
 * render worker on this core can use (game.h, "Cores"). */
#define SYNTH_NAP_JIFFIES 8
/* Heartbeat silence meaning the game is gone. Half a minute: the game
 * process is silent for several seconds at a time while it raises or lights
 * an island and forks its render workers. */
#define ALIVE_FRAMES 1800

/* What the game tells the synthesizer process, in memory the two share. The
 * game writes every field and the synthesizer only reads, so nothing here
 * needs a lock: a field read a frame late changes the sound a frame late. */
struct AudioShare {
  int epoch;                        /* the synthesizer exits when this changes */
  unsigned heartbeat;               /* display frame counter at the game's last frame */
  int time_of_day;
  int depth;
  int title;
  int music_volume;                 /* 0..10 */
  int sound_volume;
  int event_seq;                    /* effects requested so far */
  unsigned char events[EVENT_RING];
};
static struct AudioShare* share;
static int started;
/* In the game process: what fork returned for the synthesizer, to wait for
 * it with (audio_stop); 0 when there is none. */
static int synth_desc;

void audio_event(int kind){
  if (share == NULL) return;
  share->events[share->event_seq & (EVENT_RING - 1)] = (unsigned char)kind;
  share->event_seq += 1;
}

void audio_frame(int time_of_day, int depth, int title){
  if (share == NULL) return;
  share->time_of_day = time_of_day;
  share->depth = depth;
  share->title = title;
  share->heartbeat = get_vga_frame_counter();
}

void audio_volume(int music, int sound){
  if (share == NULL) return;
  share->music_volume = music;
  share->sound_volume = sound;
}

void audio_stop(void){
  if (share == NULL) return;
  share->epoch += 1;
  /* Wait for the synthesizer to go: it looks at the epoch every time round
   * its loop, at most a nap apart. The audio device has one owner, and a
   * program started the moment this one returns (this game again, say)
   * must not find it still taken. */
  if (synth_desc > 0) wait_child(synth_desc);
  synth_desc = 0;
}

/* ---- The synthesizer process ---- */

/* Phase steps (2^32 per cycle at 25 kHz) of the twelve semitones from C8,
 * MIDI notes 108..119; lower octaves shift right. */
static unsigned top_octave[12] = {
  719150878u, 761913814u, 807219567u, 855219341u, 906073329u, 959951253u,
  1017032925u, 1077508850u, 1141580860u, 1209462791u, 1281381191u, 1357576081u
};

/* Phase step of a MIDI note (0..119). */
static unsigned note_step(int note){
  int octave_down = 9 - note / 12;
  return top_octave[note % 12] >> octave_down;
}

/* Sine of a 32-bit phase, -16384..16384 (g_sin is 2.14 over 4096 steps). */
#define SINE(phase) (g_sin[(phase) >> 20])

static unsigned rng = 0x2545F491u;
/* The next 32 bits of white noise (xorshift). */
static unsigned noise(void){
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return rng;
}

/* The score: four chords of eight beats each. Every chord gives the pad a
 * bass note and three tones; plucked notes come from the scale. */
#define BEAT_SAMPLES 13750          /* 0.55 s */
#define BEATS_PER_CHORD 8
#define PAD_VOICES 4
static unsigned char chords[16] = {
  38, 62, 65, 69,                   /* D minor:  D2, D4 F4 A4 */
  34, 58, 62, 65,                   /* B flat:   Bb1, Bb3 D4 F4 */
  41, 60, 65, 69,                   /* F:        F2, C4 F4 A4 */
  36, 60, 64, 67                    /* C:        C2, C4 E4 G4 */
};
static unsigned char scale[10] = {62, 65, 67, 69, 72, 74, 77, 79, 81, 84};  /* D minor pentatonic */

static unsigned pad_phase[PAD_VOICES];
static unsigned pad_step[PAD_VOICES];
static int pad_level[PAD_VOICES];   /* 0..256, eased toward pad_want */
static int pad_want;
static int chord;
static int beat;
static int beat_pos;                /* samples into the current beat */

#define PLUCKS 5
static unsigned pluck_phase[PLUCKS];
static unsigned pluck_step[PLUCKS];
static int pluck_amp[PLUCKS];       /* 24-bit, decays by 1/16384 per sample */
static unsigned char pluck_effect[PLUCKS];  /* the note is a sound effect's, not the score's */
static int next_pluck;

/* Start a plucked note on the voice that has rung longest. `effect` says
 * whose volume it follows: the sound effects' or the music's. */
static void pluck(int note, int loudness, int effect){
  pluck_phase[next_pluck] = 0;
  pluck_step[next_pluck] = note_step(note);
  pluck_amp[next_pluck] = loudness << 16;
  pluck_effect[next_pluck] = (unsigned char)effect;
  next_pluck = (next_pluck + 1) % PLUCKS;
}

/* Retune the pad to the current chord. */
static void tune_pad(void){
  for (int v = 0; v < PAD_VOICES; ++v) pad_step[v] = note_step(chords[chord * 4 + v]);
}

/* A beat boundary: move the chord cycle on and maybe pluck a note. The
 * melody's pace follows the game: livelier by day and on the title screen,
 * sparse at night, silent underground where only the pad's low notes stay. */
static void on_beat(int half){
  int night = share->time_of_day > 12600 && share->time_of_day < 23400;
  int deep = share->depth > 5 && !share->title;
  if (!half){
    beat += 1;
    if (beat >= BEATS_PER_CHORD){
      beat = 0;
      chord = (chord + 1) & 3;
      pad_want = 0;                 /* dip, then tune_pad swells into the new chord */
    }
  }
  if (deep) return;
  int chance = share->title ? 150 : (night ? 45 : 105);     /* of 256 */
  if ((int)(noise() & 255) >= chance) return;
  int note = scale[noise() % 10];
  if (night) note -= 12;
  /* Lean toward the chord: half the time, play one of its tones instead. */
  if (noise() & 1) note = chords[chord * 4 + 1 + (int)(noise() % 3)] + 12;
  pluck(note, 150 + (int)(noise() & 63), 0);
}

/* The echo over the music: a delay of three quarters of a beat fed back on
 * itself at a little under half strength. */
#define ECHO_SAMPLES 10312
static short* echo_line;
static int echo_pos;

/* ---- Effects ---- */
#define SFX_VOICES 6
/* One sound effect being played. Effects are synthesized as they play, so
 * this is where each has got to rather than a buffer of samples. */
struct Sfx {
  int kind;                         /* 0: free */
  int pos;                          /* samples played */
  int length;
  unsigned phase;
  int filter;                       /* low-pass state */
};
static struct Sfx sfx[SFX_VOICES];

/* Begin sound effect `kind` (SND_*), on a free effect voice or over the one
 * nearest its end. */
static void start_sfx(int kind){
  int length = 0;
  if (kind == SND_CHIME){
    /* A rising arpeggio, handed to the pluck voices. */
    pluck(74, 230, 1);
    pluck(77, 220, 1);
    pluck(81, 230, 1);
    pluck(86, 240, 1);
    pluck(93, 200, 1);
    return;
  }
  if (kind == SND_DIG) length = 2400;
  else if (kind == SND_PLACE) length = 2200;
  else if (kind == SND_STEP) length = 700;
  else if (kind == SND_BLAST) length = 26000;
  else if (kind == SND_FUSE) length = 30000;
  else if (kind == SND_SELECT) length = 500;
  else if (kind == SND_SPLASH) length = 7000;
  else return;
  int slot = 0;
  for (int i = 0; i < SFX_VOICES; ++i){
    if (sfx[i].kind == 0){
      slot = i;
      break;
    }
    /* All busy: replace the one closest to its end. */
    if (sfx[i].length - sfx[i].pos < sfx[slot].length - sfx[slot].pos) slot = i;
  }
  sfx[slot].kind = kind;
  sfx[slot].pos = 0;
  sfx[slot].length = length;
  sfx[slot].phase = 0;
  sfx[slot].filter = 0;
}

/* The next sample of one effect voice. */
static int sfx_sample(struct Sfx* s){
  int left = s->length - s->pos;
  int out = 0;
  int n = (int)(noise() >> 16) - 32768;             /* white noise, 16-bit */
  s->pos += 1;
  if (s->kind == SND_DIG){
    /* A crunch: low-passed noise that dies away. */
    s->filter += (n - s->filter) >> 2;
    out = (s->filter * left) / 4800;
  } else if (s->kind == SND_PLACE){
    /* A thump: a sine falling from 180 Hz, with a click at the start. */
    s->phase += 30000000u - (unsigned)s->pos * 7000u;
    out = (SINE(s->phase) * left) / 3600;
    if (s->pos < 60) out += n >> 3;
  } else if (s->kind == SND_STEP){
    s->filter += (n - s->filter) >> 3;
    out = (s->filter * left) / 2600;
  } else if (s->kind == SND_BLAST){
    /* A boom: heavily low-passed noise over a falling sub-bass sine. */
    s->filter += (n - s->filter) >> 4;
    s->phase += 16000000u - (unsigned)(s->pos >> 2) * 1500u;
    out = (s->filter * 5 + SINE(s->phase)) * (left >> 6) / 250;
  } else if (s->kind == SND_FUSE){
    /* A hiss: what is left of noise after its low part is taken out. */
    s->filter += (n - s->filter) >> 1;
    out = (n - s->filter) >> 4;
    if (left < 2000) out = (out * left) / 2000;
  } else if (s->kind == SND_SELECT){
    s->phase += 206000000u;                         /* about 1.2 kHz */
    out = (SINE(s->phase) * left) / 4000;
  } else if (s->kind == SND_SPLASH){
    /* Noise whose low-pass opens up as it fades. */
    int open = 4 - (s->pos >> 11);
    if (open < 1) open = 1;
    s->filter += (n - s->filter) >> open;
    out = (s->filter * left) / 22000;
  }
  if (left <= 1) s->kind = 0;
  return out;
}

static short out_buf[CHUNK];

/* A volume setting (0..10) as a gain out of 256. Each step down is about a
 * quarter quieter, which is how evenly spaced loudness sounds. */
static short volume_gain[11] = {0, 20, 27, 36, 48, 64, 85, 112, 148, 195, 256};

/* Generate one chunk of output. */
static void generate(void){
  int music_gain = volume_gain[share->music_volume < 0 || share->music_volume > 10 ? 10 : share->music_volume];
  int sound_gain = volume_gain[share->sound_volume < 0 || share->sound_volume > 10 ? 10 : share->sound_volume];
  /* Ease each pad voice toward the level wanted; once it has dipped all the
   * way after a chord change, retune and swell again. Underground the upper
   * voices stay down, leaving the bass and one tone. */
  int deep = share->depth > 5 && !share->title;
  for (int v = 0; v < PAD_VOICES; ++v){
    int want = (deep && v >= 2) ? 0 : pad_want;
    if (pad_level[v] < want) pad_level[v] += 2;
    else if (pad_level[v] > want) pad_level[v] -= 6;
    if (pad_level[v] < 0) pad_level[v] = 0;
  }
  if (pad_want == 0 && pad_level[0] == 0 && pad_level[1] == 0){
    tune_pad();
    pad_want = 256;
  }

  for (int i = 0; i < CHUNK; ++i){
    beat_pos += 1;
    if (beat_pos == BEAT_SAMPLES / 2) on_beat(1);
    if (beat_pos >= BEAT_SAMPLES){
      beat_pos = 0;
      on_beat(0);
    }
    int music = 0;
    int chime = 0;                  /* plucked notes that are a sound effect */
    for (int v = 0; v < PAD_VOICES; ++v){
      pad_phase[v] += pad_step[v];
      music += (SINE(pad_phase[v]) * pad_level[v]) >> 12;
    }
    for (int v = 0; v < PLUCKS; ++v){
      if (pluck_amp[v] < 4096) continue;
      pluck_phase[v] += pluck_step[v];
      /* The tone and a quiet octave above it. */
      int tone = SINE(pluck_phase[v]) + (SINE(pluck_phase[v] << 1) >> 2);
      int note = (tone * (pluck_amp[v] >> 12)) >> 14;
      if (pluck_effect[v]) chime += note;
      else music += note;
      pluck_amp[v] -= pluck_amp[v] >> 14;
    }
    /* Each at its own volume before the echo, so a note already echoing
     * rings on as loud as it was struck. */
    int dry = ((music * music_gain) >> 8) + ((chime * sound_gain) >> 8);
    int delayed = echo_line[echo_pos];
    int wet = dry + ((delayed * 7) >> 4);
    if (wet > 30000) wet = 30000;
    if (wet < -30000) wet = -30000;
    echo_line[echo_pos] = (short)wet;
    echo_pos += 1;
    if (echo_pos >= ECHO_SAMPLES) echo_pos = 0;

    int out = dry + (delayed >> 1);
    int effects = 0;
    for (int v = 0; v < SFX_VOICES; ++v){
      if (sfx[v].kind != 0) effects += sfx_sample(&sfx[v]);
    }
    out += (effects * sound_gain) >> 8;
    if (out > 32000) out = 32000;
    if (out < -32000) out = -32000;
    out_buf[i] = (short)out;
  }
}

/* The synthesizer process: keep the audio device's queue topped up with the
 * score and the effects the game asks for, until `epoch` is no longer
 * current or the game falls silent. Exits quietly if there is no audio
 * device to open. */
static void synth_main(int epoch){
  pin_core(CORE_SYNTH);
  if (audio_open() < 0) exit(0);
  echo_line = (short*)plat_alloc(ECHO_SAMPLES * 2);
  if (echo_line == NULL){
    audio_close();
    exit(0);
  }
  tune_pad();
  pad_want = 256;
  int heard = share->event_seq;
  int pending = 0;                  /* bytes of out_buf not yet accepted */
  int loops = 0;
  while (1){
    loops += 1;
    volatile int* current = &share->epoch;
    int silent = 0;
    if ((loops & 31) == 0){
      /* The heartbeat first, then the counter it is measured against, and a
       * signed compare: the game stores a newer beat at any moment, and a
       * beat read after the counter can be the later of the two. As an
       * unsigned difference that would be a very old beat. */
      volatile unsigned* beat = &share->heartbeat;
      unsigned seen = *beat;
      silent = (int)(get_vga_frame_counter() - seen) > ALIVE_FRAMES;
    }
    if (*current != epoch || silent){
      audio_close();
      exit(0);
    }
    volatile int* asked = &share->event_seq;
    while (heard != *asked){
      /* If the ring was lapped, skip to what is still in it. */
      if (*asked - heard > EVENT_RING) heard = *asked - EVENT_RING;
      start_sfx(share->events[heard & (EVENT_RING - 1)]);
      heard += 1;
    }
    if (pending == 0 && audio_buffered() < BUFFER_TARGET){
      generate();
      pending = CHUNK * 2;
    }
    if (pending > 0){
      int accepted = audio_write((char*)out_buf + (CHUNK * 2 - pending), (unsigned)pending);
      if (accepted > 0) pending -= accepted;
    }
    if (pending == 0 && audio_buffered() >= BUFFER_TARGET) sleep(SYNTH_NAP_JIFFIES);
  }
}

void audio_alive(void){
  if (share != NULL) share->heartbeat = get_vga_frame_counter();
}

void audio_start(void){
  if (started) return;
  started = 1;
  share = (struct AudioShare*)plat_shared_alloc(sizeof(struct AudioShare));
  if (share == NULL) return;
  share->heartbeat = get_vga_frame_counter();
  share->title = 1;
  share->music_volume = 10;
  share->sound_volume = 10;
  int epoch = share->epoch;
  int pid = fork();
  if (pid == 0){
    synth_main(epoch);
    exit(0);
  }
  synth_desc = pid;
}
