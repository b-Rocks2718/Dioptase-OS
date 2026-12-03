#include "ironclad.h"
#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/stdlib.h"
#include "../crt/string.h"

/*
 * 4th-Core (Core 3) 25 kHz Real-Time 2-Operator FM, Resonant Sub-Bass,
 * Synthesized Drum, Multi-Voice SFX, and Canyon Echo Audio Engine.
 *
 * Exploits hardware `mul` on the Dioptase isa-arith CPU to compute genuine
 * phase-modulated FM voices, state-variable low-pass filtering, pitch-swept
 * percussion, and feedback comb delay in a dedicated child process.
 */

#define PKT_ALIVE 0xFE
#define PKT_QUIT  0xFF
#define PKT_SONG_BASE 0x80      /* 0x80 + song_id (0..6) */

#define SAMPLE_RATE 25000
#define STEP_SAMPLES 125        /* 200 Hz control rate */
#define CHUNK_SAMPLES 250       /* 10 ms per chunk */
#define CHUNK_BYTES 500
#define ECHO_LEN 2750           /* 110 ms canyon slapback delay */
#define RING_TARGET_BYTES 7500  /* 150 ms buffered ahead */
#define HEARTBEAT_MAX_GAP 300   /* 5 seconds of VGA frames */

static int pipe_wr = -1;
static int audio_pid = -1;
static unsigned last_hb_frame;
static bool audio_silent;

/* 2-Operator FM / Wavetable melodic or bass channel state. */
struct FmVoice {
  unsigned phase_c;
  unsigned phase_m;
  unsigned inc_c;
  unsigned inc_m;
  int env;                      /* 0..16384 */
  int decay;
  int mod_depth;                /* FM index */
  int wave_mode;                /* 0=FM brass, 1=FM crystal bell, 2=saw+LPF bass */
  int lpf_state;
};

/* Synthesized combat / UI sound-effect voice state. */
struct SfxVoice {
  int active;
  int priority;
  unsigned phase;
  int freq_inc;
  int freq_slide;
  int env;
  int decay;
  int noise_mix;                /* 0..256 */
  int fm_amt;
  unsigned mod_phase;
  int mod_inc;
};

#define NUM_SFX_VOICES 4

static short wave_sin[256];
static struct FmVoice v_lead;
static struct FmVoice v_arp;
static struct FmVoice v_bass;
static struct SfxVoice sfx_v[NUM_SFX_VOICES];
static short echo_buf[ECHO_LEN];
static int echo_pos;
static unsigned noise_lfsr = 0xACE1u;

/* Drum synth state (kick pitch/amp, snare noise/tone, hi-hat). */
static int kick_env;
static unsigned kick_phase;
static int kick_inc;
static int snare_env;
static int hat_env;

/* Sequencer state. */
static int cur_song = SONG_SILENCE;
static int seq_tick;
static int seq_step;
static int ticks_per_row = 24;  /* 200 Hz / 24 = 8.33 rows/sec (~125 BPM 16ths) */

/* Note phase increments at 25,000 Hz for MIDI notes 36 (C2) .. 83 (B5)
 * in 16.16 format on a 256-entry wavetable (inc = freq * 256 * 65536 / 25000). */
static const int midi_inc[48] = {
  43909,  46520,  49286,  52217,  55322,  58611,  62096,  65789,  69701,  73845,  78236,  82888,
  87817,  93039,  98572, 104433, 110643, 117222, 124193, 131578, 139402, 147691, 156473, 165777,
  175635, 186079, 197144, 208866, 221286, 234445, 248385, 263155, 278803, 295382, 312946, 331555,
  351270, 372158, 394287, 417733, 442573, 468889, 496771, 526310, 557606, 590763, 625892, 663110
};

/* Convert MIDI note (36..83) to 256-entry 16.16 phase increment. */
static unsigned note_to_inc(int midi) {
  if (midi <= 0) return 0;
  while (midi < 36) midi += 12;
  while (midi > 83) midi -= 12;
  return (unsigned)midi_inc[midi - 36];
}

/* Advance 16-bit Galois LFSR and return signed pseudo-white noise (-4096..+4095). */
static int next_noise(void) {
  unsigned lsb = noise_lfsr & 1u;
  noise_lfsr >>= 1;
  if (lsb) noise_lfsr ^= 0xB400u;
  return (int)(noise_lfsr & 8191u) - 4096;
}

/* ---- 6 Distinct Procedural Soundtrack Patterns (16-step loops x 2 bars = 32 steps) ---- */

/* Lead melodies (0 = sustain/rest, MIDI note numbers). */
static const unsigned char song_lead[6][32] = {
  /* 1: SONG_TITLE -- Heroic D-minor Bastion Overture */
  { 62, 0, 0, 69, 0, 0, 67, 65,  64, 0, 65, 0, 69, 0, 0, 0,
    74, 0, 0, 72, 0, 70, 69, 0,  67, 0, 65, 64, 62, 0, 0, 0 },
  /* 2: SONG_RECON -- Emerald Basin Tactical Groove (A minor) */
  { 69, 0, 72, 0, 76, 0, 74, 0,  72, 0, 69, 0, 67, 0, 0, 0,
    69, 0, 76, 0, 79, 0, 76, 74, 72, 0, 71, 0, 69, 0, 0, 0 },
  /* 3: SONG_CONVOY -- Ashfall Rift High-Speed Pursuit (E Phrygian) */
  { 64, 64, 65, 0, 68, 0, 71, 0, 72, 0, 71, 68, 65, 0, 64, 0,
    76, 0, 74, 0, 72, 71, 68, 0, 65, 68, 71, 0, 64, 0, 0, 0 },
  /* 4: SONG_GLACIER -- Frostbite Ridge Crystalline Defense (C minor) */
  { 72, 0, 0, 75, 0, 0, 79, 0,   77, 0, 75, 0, 74, 0, 0, 0,
    75, 0, 0, 79, 0, 0, 84, 0,   82, 0, 79, 0, 72, 0, 0, 0 },
  /* 5: SONG_BOSS -- The Aegis Leviathan (F minor industrial dreadnought) */
  { 65, 0, 68, 65, 72, 0, 71, 0, 68, 0, 67, 65, 64, 0, 67, 0,
    77, 0, 76, 0, 72, 0, 71, 68, 67, 0, 68, 71, 65, 0, 0, 0 },
  /* 6: SONG_VICTORY -- Valor of the Shard (D major fanfare) */
  { 62, 0, 66, 69, 74, 0, 0, 74, 76, 0, 74, 0, 73, 0, 69, 0,
    71, 0, 74, 0, 78, 0, 76, 74, 74, 0, 0, 0,  74, 0, 0, 0 }
};

/* Driving sub-bass patterns (MIDI 36..55). */
static const unsigned char song_bass[6][16] = {
  { 38, 38, 50, 38, 41, 41, 43, 45,  46, 46, 45, 43, 45, 45, 38, 45 },
  { 45, 0,  45, 57, 41, 0,  41, 53,  43, 0,  43, 55, 40, 0,  43, 44 },
  { 40, 40, 52, 40, 41, 41, 53, 41,  44, 44, 41, 40, 38, 40, 41, 44 },
  { 36, 0,  48, 0,  39, 0,  51, 0,   41, 0,  53, 0,  43, 0,  38, 0  },
  { 41, 41, 53, 41, 44, 41, 40, 41,  39, 39, 51, 39, 40, 40, 43, 40 },
  { 38, 0,  50, 38, 43, 0,  55, 43,  45, 0,  57, 45, 38, 50, 38, 0  }
};

/* Drum bitmask per 16th step: 1 = Kick, 2 = Snare, 4 = Closed Hat. */
static const unsigned char song_drums[6][16] = {
  { 5, 4, 4, 4,  6, 4, 5, 4,  5, 4, 5, 4,  6, 4, 4, 6 },
  { 5, 4, 4, 5,  6, 4, 4, 4,  5, 4, 5, 4,  6, 4, 5, 4 },
  { 5, 4, 5, 4,  6, 4, 5, 4,  5, 5, 4, 5,  6, 4, 6, 4 },
  { 5, 0, 4, 0,  6, 0, 4, 5,  5, 0, 4, 0,  6, 0, 4, 4 },
  { 5, 5, 4, 5,  6, 4, 5, 5,  5, 4, 5, 5,  6, 5, 6, 6 },
  { 5, 4, 6, 4,  5, 4, 6, 4,  5, 5, 6, 4,  5, 6, 5, 0 }
};

/* Trigger a melodic/bass FM voice on `v`. */
static void trigger_fm(struct FmVoice* v, int midi, int env_peak, int decay,
                       int ratio_num, int mod_depth, int mode) {
  unsigned inc = note_to_inc(midi);
  if (inc == 0) return;
  v->inc_c = inc;
  v->inc_m = inc * (unsigned)ratio_num;
  v->env = env_peak;
  v->decay = decay;
  v->mod_depth = mod_depth;
  v->wave_mode = mode;
}

/* Trigger one of the 18 synthesized sound effects with priority voice stealing. */
static void synth_trigger_sfx(int sfx_id) {
  int prio = 2;
  if (sfx_id == SFX_EXPLODE_LG || sfx_id == SFX_ION_BLAST || sfx_id == SFX_RAILGUN) prio = 5;
  else if (sfx_id == SFX_EXPLODE_SM || sfx_id == SFX_MORTAR_FIRE || sfx_id == SFX_HULL_HIT) prio = 4;
  else if (sfx_id == SFX_CANNON) prio = 1;

  int slot = -1;
  for (int i = 0; i < NUM_SFX_VOICES; ++i) {
    if (!sfx_v[i].active) { slot = i; break; }
  }
  if (slot < 0) {
    int lowest = 999999;
    for (int i = 0; i < NUM_SFX_VOICES; ++i) {
      int score = sfx_v[i].priority * 8192 + sfx_v[i].env;
      if (score < lowest) { lowest = score; slot = i; }
    }
  }
  if (slot < 0) return;

  struct SfxVoice* sv = &sfx_v[slot];
  memset(sv, 0, sizeof(struct SfxVoice));
  sv->active = 1;
  sv->priority = prio;

  switch (sfx_id) {
    case SFX_CANNON:
      sv->freq_inc = 185000; sv->freq_slide = -6200;
      sv->env = 12000; sv->decay = 950; sv->noise_mix = 80; sv->fm_amt = 60; sv->mod_inc = 92000;
      break;
    case SFX_MORTAR_FIRE:
      sv->freq_inc = 110000; sv->freq_slide = -2400;
      sv->env = 15000; sv->decay = 420; sv->noise_mix = 110; sv->fm_amt = 90; sv->mod_inc = 55000;
      break;
    case SFX_EXPLODE_SM:
      sv->freq_inc = 52000; sv->freq_slide = -900;
      sv->env = 15500; sv->decay = 280; sv->noise_mix = 215;
      break;
    case SFX_EXPLODE_LG:
    case SFX_ION_BLAST:
      sv->freq_inc = 38000; sv->freq_slide = -420;
      sv->env = 16384; sv->decay = 130; sv->noise_mix = 230; sv->fm_amt = 110; sv->mod_inc = 19000;
      break;
    case SFX_RAILGUN:
      sv->freq_inc = 360000; sv->freq_slide = -7500;
      sv->env = 16000; sv->decay = 310; sv->noise_mix = 70; sv->fm_amt = 140; sv->mod_inc = 540000;
      break;
    case SFX_LOCK_BEEP:
      sv->freq_inc = 420000; sv->freq_slide = 0;
      sv->env = 9500; sv->decay = 1200;
      break;
    case SFX_LOCK_TONE:
      sv->freq_inc = 560000; sv->freq_slide = 2500;
      sv->env = 11500; sv->decay = 650; sv->fm_amt = 45; sv->mod_inc = 560000;
      break;
    case SFX_MISSILE_LAUNCH:
      sv->freq_inc = 150000; sv->freq_slide = 2800;
      sv->env = 13000; sv->decay = 380; sv->noise_mix = 185;
      break;
    case SFX_SHIELD_HIT:
      sv->freq_inc = 310000; sv->freq_slide = 4500;
      sv->env = 12500; sv->decay = 620; sv->fm_amt = 120; sv->mod_inc = 465000;
      break;
    case SFX_HULL_HIT:
      sv->freq_inc = 74000; sv->freq_slide = -1800;
      sv->env = 14500; sv->decay = 580; sv->noise_mix = 160;
      break;
    case SFX_SCRAP_PICKUP:
      sv->freq_inc = 350000; sv->freq_slide = 9500;
      sv->env = 11500; sv->decay = 520; sv->fm_amt = 50; sv->mod_inc = 700000;
      break;
    case SFX_JUMP_JET:
      sv->freq_inc = 68000; sv->freq_slide = 2100;
      sv->env = 12000; sv->decay = 340; sv->noise_mix = 165;
      break;
    case SFX_DEPLOY:
      sv->freq_inc = 210000; sv->freq_slide = 5200;
      sv->env = 12000; sv->decay = 440; sv->fm_amt = 65; sv->mod_inc = 420000;
      break;
    case SFX_ION_WARN:
      sv->freq_inc = 280000; sv->freq_slide = 3400;
      sv->env = 13000; sv->decay = 240; sv->fm_amt = 80; sv->mod_inc = 140000;
      break;
    case SFX_UI_MOVE:
      sv->freq_inc = 320000; sv->env = 7500; sv->decay = 1600;
      break;
    case SFX_UI_SELECT:
      sv->freq_inc = 440000; sv->freq_slide = 6000; sv->env = 10000; sv->decay = 750;
      break;
    default: /* SFX_OVERHEAT */
      sv->freq_inc = 190000; sv->freq_slide = -2200;
      sv->env = 13000; sv->decay = 290; sv->noise_mix = 140;
      break;
  }
}

/* Advance 200 Hz music sequencer, envelopes, and SFX pitch sweeps. */
static void synth_control_tick(void) {
  if (cur_song >= SONG_TITLE && cur_song <= SONG_VICTORY) {
    int sidx = cur_song - 1;
    if (++seq_tick >= ticks_per_row) {
      seq_tick = 0;
      int s32 = seq_step & 31;
      int s16 = seq_step & 15;

      int ln = song_lead[sidx][s32];
      if (ln > 0) {
        int mode = (cur_song == SONG_GLACIER) ? 1 : 0;
        trigger_fm(&v_lead, ln, 11500, 125, (mode == 1) ? 3 : 1, (mode == 1) ? 55 : 85, mode);
      }

      int bn = song_bass[sidx][s16];
      if (bn > 0) {
        trigger_fm(&v_bass, bn, 13500, 210, 1, 50, 2);
        /* Shimmering chordal arpeggio voice */
        int arp_off = (s16 & 3) == 0 ? 12 : ((s16 & 3) == 1 ? 15 : ((s16 & 3) == 2 ? 19 : 24));
        trigger_fm(&v_arp, bn + arp_off, 6800, 320, 2, 42, 1);
      }

      int drm = song_drums[sidx][s16];
      if (drm & 1) { kick_env = 15500; kick_inc = 96000; kick_phase = 0; }
      if (drm & 2) { snare_env = 12000; }
      if (drm & 4) { hat_env = 6200; }

      seq_step++;
    }
  }

  /* Decay music & drum envelopes */
  if (v_lead.env > 0) { v_lead.env -= v_lead.decay; if (v_lead.env < 0) v_lead.env = 0; }
  if (v_arp.env > 0)  { v_arp.env  -= v_arp.decay;  if (v_arp.env < 0)  v_arp.env = 0; }
  if (v_bass.env > 0) { v_bass.env -= v_bass.decay; if (v_bass.env < 0) v_bass.env = 0; }

  if (kick_env > 0) {
    kick_env -= 780;
    if (kick_env < 0) kick_env = 0;
    if (kick_inc > 24000) kick_inc -= 6400;
  }
  if (snare_env > 0) { snare_env -= 680; if (snare_env < 0) snare_env = 0; }
  if (hat_env > 0)   { hat_env   -= 1450; if (hat_env < 0)  hat_env = 0; }

  /* Decay & sweep SFX voices */
  for (int i = 0; i < NUM_SFX_VOICES; ++i) {
    struct SfxVoice* sv = &sfx_v[i];
    if (!sv->active) continue;
    sv->env -= sv->decay;
    if (sv->env <= 0) {
      sv->active = 0;
      continue;
    }
    sv->freq_inc += sv->freq_slide;
    if (sv->freq_inc < 8000) sv->freq_inc = 8000;
  }
}

/* Sample one FM / resonant-saw voice at 25 kHz. */
static int render_fm_sample(struct FmVoice* v) {
  if (v->env <= 0) return 0;
  v->phase_c += v->inc_c;
  v->phase_m += v->inc_m;

  if (v->wave_mode == 2) {
    /* Resonant sawtooth sub-bass */
    int saw = (int)((v->phase_c >> 16) & 255u) * 32 - 4096;
    v->lpf_state += ((saw - v->lpf_state) * 96) >> 8;
    return (v->lpf_state * v->env) >> 14;
  }

  int mod = wave_sin[(v->phase_m >> 16) & 255u];
  int pm = (mod * v->mod_depth * (v->env + 4096)) >> 21;
  int idx = ((int)(v->phase_c >> 16) + pm) & 255;
  return (wave_sin[idx] * v->env) >> 14;
}

/* Synthesize `CHUNK_SAMPLES` of 16-bit PCM with music, drums, SFX, and canyon echo. */
static void render_audio_chunk(short* pcm_out) {
  for (int half = 0; half < 2; ++half) {
    synth_control_tick();
    int base = half * STEP_SAMPLES;
    for (int s = 0; s < STEP_SAMPLES; ++s) {
      int dry = 0;
      dry += render_fm_sample(&v_lead);
      dry += render_fm_sample(&v_arp);
      dry += render_fm_sample(&v_bass) * 5 >> 2;

      /* Synthesized Drums */
      int drums = 0;
      if (kick_env > 0) {
        kick_phase += (unsigned)kick_inc;
        drums += (wave_sin[(kick_phase >> 16) & 255u] * kick_env) >> 13;
      }
      int nz = next_noise();
      if (snare_env > 0) {
        drums += (nz * snare_env) >> 14;
      }
      if (hat_env > 0) {
        drums += (nz * hat_env) >> 15;
      }

      /* Multi-voice Combat SFX */
      int sfx_sum = 0;
      for (int i = 0; i < NUM_SFX_VOICES; ++i) {
        struct SfxVoice* sv = &sfx_v[i];
        if (!sv->active) continue;
        sv->phase += (unsigned)sv->freq_inc;
        sv->mod_phase += (unsigned)sv->mod_inc;
        int pm = sv->fm_amt > 0 ? ((wave_sin[(sv->mod_phase >> 16) & 255u] * sv->fm_amt) >> 9) : 0;
        int tone = wave_sin[((int)(sv->phase >> 16) + pm) & 255];
        int sig = ((tone * (256 - sv->noise_mix)) + (nz * sv->noise_mix)) >> 8;
        sfx_sum += (sig * sv->env) >> 13;
      }

      /* Canyon feedback echo on melodic & SFX layers */
      int delayed = echo_buf[echo_pos];
      int feed = (dry >> 1) + (sfx_sum >> 2) + ((delayed * 92) >> 8);
      if (feed > 32000) feed = 32000;
      if (feed < -32000) feed = -32000;
      echo_buf[echo_pos] = (short)feed;
      if (++echo_pos >= ECHO_LEN) echo_pos = 0;

      int mix = dry + drums + sfx_sum + (delayed >> 2);
      /* Warm saturation clamp to s16 */
      if (mix > 32700) mix = 32700;
      if (mix < -32700) mix = -32700;
      pcm_out[base + s] = (short)mix;
    }
  }
}

/* Main synthesizer loop running inside the forked Core 0 audio process. */
static void audio_synth_process(int pipe_rd) {
  /* Pin synthesizer to Core 0 alongside terminal/IRQ work so Cores 1..3
   * remain completely dedicated to 3D simulation & band rasterization. */
  if (pin_core(0) < 0) pin_core(-1);
  request_priority(DIOPTASE_PRIORITY_HIGH);

  if (audio_open() < 0) {
    close(pipe_rd);
    exit(0);
  }

  for (int i = 0; i < 256; ++i) {
    wave_sin[i] = (short)(isin(i * 16) >> 4); /* -4096..+4096 */
  }

  unsigned hb_ref = get_vga_frame_counter();
  int loop_cnt = 0;
  short pcm[CHUNK_SAMPLES];

  for (;;) {
    /* 1. Drain non-blocking command bytes from parent pipe */
    int avail = fd_bytes_available(pipe_rd);
    while (avail > 0) {
      unsigned char buf[16];
      int n = read(pipe_rd, buf, avail < 16 ? (unsigned)avail : 16u);
      if (n <= 0) break;
      avail -= n;
      for (int i = 0; i < n; ++i) {
        unsigned char cmd = buf[i];
        if (cmd == PKT_QUIT) {
          audio_close();
          close(pipe_rd);
          exit(0);
        } else if (cmd == PKT_ALIVE) {
          hb_ref = get_vga_frame_counter();
        } else if (cmd >= PKT_SONG_BASE && cmd <= PKT_SONG_BASE + 8) {
          int next_s = cmd - PKT_SONG_BASE;
          if (next_s != cur_song) {
            cur_song = next_s;
            seq_step = 0;
            seq_tick = ticks_per_row;
            if (cur_song == SONG_CONVOY || cur_song == SONG_BOSS) ticks_per_row = 19;
            else if (cur_song == SONG_GLACIER) ticks_per_row = 26;
            else ticks_per_row = 22;
          }
        } else if (cmd >= 1 && cmd <= 32) {
          synth_trigger_sfx((int)cmd);
        }
      }
    }

    /* 2. Parent liveness check every 16 iterations */
    if ((++loop_cnt & 15) == 0) {
      unsigned now = get_vga_frame_counter();
      if ((int)(now - hb_ref) > HEARTBEAT_MAX_GAP) {
        audio_close();
        close(pipe_rd);
        exit(0);
      }
    }

    /* 3. Top up hardware PCM ring up to RING_TARGET_BYTES */
    int queued = audio_buffered();
    if (queued < 0) break;
    while (queued < RING_TARGET_BYTES) {
      render_audio_chunk(pcm);
      int wr = audio_write(pcm, CHUNK_BYTES);
      if (wr <= 0) break;
      queued += wr;
    }

    sleep(5);
  }

  audio_close();
  close(pipe_rd);
  exit(0);
}

/* ---- Parent-Process Audio Control API ---- */

/* Fork the Core 3 audio synthesizer process unless `silent` was requested. */
void audio_init(bool silent) {
  audio_silent = silent;
  if (silent) return;

  int fds[2];
  if (pipe(fds) < 0) return;

  int pid = fork();
  if (pid == 0) {
    close(fds[1]);
    audio_synth_process(fds[0]);
    exit(0);
  } else if (pid > 0) {
    close(fds[0]);
    pipe_wr = fds[1];
    audio_pid = pid;
    last_hb_frame = get_vga_frame_counter();
  } else {
    close(fds[0]);
    close(fds[1]);
  }
}

/* Cleanly shut down and reap the forked audio synthesizer process. */
void audio_shutdown(void) {
  if (pipe_wr >= 0) {
    unsigned char q = PKT_QUIT;
    write(pipe_wr, &q, 1);
    close(pipe_wr);
    pipe_wr = -1;
  }
  if (audio_pid > 0) {
    signal_child(audio_pid, SIGNAL_TERMINATE);
    wait_child(audio_pid);
    audio_pid = -1;
  }
}

/* Switch background soundtrack on Core 3 (`SONG_*`). */
void audio_play_song(int song_id) {
  if (pipe_wr < 0 || audio_silent) return;
  unsigned char b = (unsigned char)(PKT_SONG_BASE + (song_id & 7));
  write(pipe_wr, &b, 1);
}

/* Trigger a synthesized sound effect on Core 3 (`SFX_*`). */
void audio_play_sfx(int sfx_id) {
  if (pipe_wr < 0 || audio_silent) return;
  unsigned char b = (unsigned char)(sfx_id & 31);
  write(pipe_wr, &b, 1);
}

/* Send periodic liveness heartbeat so synth auto-exits if parent dies. */
void audio_tick_heartbeat(void) {
  if (pipe_wr < 0) return;
  unsigned now = get_vga_frame_counter();
  if ((int)(now - last_hb_frame) >= 30) {
    last_hb_frame = now;
    unsigned char b = PKT_ALIVE;
    write(pipe_wr, &b, 1);
  }
}
