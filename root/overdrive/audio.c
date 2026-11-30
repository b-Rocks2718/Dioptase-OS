/*
 * OVERDRIVE Dedicated 4th-Core 25 kHz PCM Audio Engine.
 *
 * Synthesizes simultaneously into Dioptase's 16-bit signed mono 25,000 Hz PCM
 * ring buffer:
 *   1. 6-channel mu-law sample-playback arcade music tracker (5 FM Radio tracks
 *      + Victory Anthem, zero-multiply inner loop via audio_mix_voice_asm).
 *   2. Real-time automotive DSP: 6-gear V10/flat-6 engine oscillator, turbo
 *      whine, filtered tire screech on drifts, and offroad gravel rumble.
 *   3. 4-voice polyphonic arcade SFX (countdown, drift chimes, boost, crash).
 *   4. Tunnel-aware damped comb reverb (audio_reverb_asm).
 */

#include "overdrive.h"

#ifndef HOST_TEST
#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/fcntl.h"
#endif

#define AUDIO_CHUNK 256        /* Samples rendered per mix batch (~10.2 ms) */
#define TARGET_BUF_BYTES 5120  /* ~102 ms queued in hardware ring */
#define MUSIC_CHANS 6
#define SFX_VOICES 4
#define REVERB_LEN 1400        /* ~56 ms tunnel/studio comb delay */

/* 4-byte command packet sent over the pipe from game -> audio child. */
#define ACMD_QUIT      0
#define ACMD_SONG      1
#define ACMD_SFX       2
#define ACMD_MUTE      3
#define ACMD_ENGINE    4
#define ACMD_HEARTBEAT 5

struct MusicVoice {
  int active;
  int inst;
  int phase;          /* 16.16 sample index */
  int step;           /* 16.16 sample step per output sample */
  int vol;            /* 0..63 */
  int env_ticks;      /* Release fade counter */
};

struct SfxVoice {
  int active;
  int kind;           /* 0=tone, 1=noise, 2=chord */
  int phase;
  int step;
  int step_delta;     /* Frequency sweep per chunk */
  int vol;
  int vol_decay;
  int samples_left;
  int hold_smp;       /* Sample-and-hold noise output for pitched whoosh/crash */
};

struct AudioEngineState {
  unsigned char* bank;
  int bank_loaded;
  int song_id;
  int order_pos;
  int row_pos;
  int step_rem;
  int muted;
  /* Engine & car telemetry */
  int eng_active;
  int eng_rpm;
  int eng_rpm_smooth;
  int eng_shift_cut;
  int eng_speed;
  int eng_drift;
  int eng_boost;
  int eng_offroad;
  int eng_tunnel;
  int eng_phase;
  int turbo_phase;
  unsigned noise_lfsr;
  int screech_lp;
  int gravel_lp;
  struct MusicVoice mvoices[MUSIC_CHANS];
  struct SfxVoice sfx[SFX_VOICES];
  int mix_buf[AUDIO_CHUNK];
  short out_buf[AUDIO_CHUNK];
  int reverb_buf[REVERB_LEN];
  int reverb_state[5];
};

static struct AudioEngineState g_ae;

static void ae_init_state(unsigned char* bank_ptr) {
  int i;
  g_ae.bank = bank_ptr;
  g_ae.bank_loaded = (bank_ptr != NULL);
  g_ae.song_id = 0;
  g_ae.order_pos = 0;
  g_ae.row_pos = 0;
  g_ae.step_rem = 0;
  g_ae.muted = 0;
  g_ae.eng_active = 0;
  g_ae.eng_rpm = 2200;
  g_ae.eng_rpm_smooth = 2200;
  g_ae.eng_shift_cut = 0;
  g_ae.eng_speed = 0;
  g_ae.eng_drift = 0;
  g_ae.eng_boost = 0;
  g_ae.eng_offroad = 0;
  g_ae.eng_tunnel = 0;
  g_ae.eng_phase = 0;
  g_ae.turbo_phase = 0;
  g_ae.noise_lfsr = 0xACE1u;
  g_ae.screech_lp = 0;
  g_ae.gravel_lp = 0;
  for (i = 0; i < MUSIC_CHANS; ++i) g_ae.mvoices[i].active = 0;
  for (i = 0; i < SFX_VOICES; ++i) g_ae.sfx[i].active = 0;
  for (i = 0; i < REVERB_LEN; ++i) g_ae.reverb_buf[i] = 0;
  g_ae.reverb_state[0] = REVERB_LEN;
  g_ae.reverb_state[1] = 0;
  g_ae.reverb_state[2] = 0;
  g_ae.reverb_state[3] = 4;
}

static void ae_trigger_sfx(int id) {
  /* Pick free voice or steal voice 0 */
  int slot = 0, i;
  for (i = 0; i < SFX_VOICES; ++i) {
    if (!g_ae.sfx[i].active) { slot = i; break; }
  }
  {
    struct SfxVoice* v = &g_ae.sfx[slot];
    v->active = 1;
    v->phase = 0;
    v->hold_smp = 0;
    if (id == SFX_COUNTDOWN) {
      v->kind = 0; v->step = 4500; v->step_delta = 0; v->vol = 5200; v->vol_decay = 90; v->samples_left = 4200;
    } else if (id == SFX_GO) {
      v->kind = 2; v->step = 9000; v->step_delta = 40; v->vol = 6400; v->vol_decay = 60; v->samples_left = 7500;
    } else if (id == SFX_DRIFT_T1) {
      v->kind = 0; v->step = 6800; v->step_delta = 180; v->vol = 4400; v->vol_decay = 120; v->samples_left = 3000;
    } else if (id == SFX_DRIFT_T2) {
      v->kind = 0; v->step = 8600; v->step_delta = 240; v->vol = 4800; v->vol_decay = 110; v->samples_left = 3400;
    } else if (id == SFX_DRIFT_T3) {
      v->kind = 2; v->step = 11200; v->step_delta = 320; v->vol = 5800; v->vol_decay = 85; v->samples_left = 5000;
    } else if (id == SFX_BOOST) {
      v->kind = 1; v->step = 12000; v->step_delta = 1400; v->vol = 6600; v->vol_decay = 65; v->samples_left = 9000;
    } else if (id == SFX_BOOST_PAD) {
      v->kind = 2; v->step = 7400; v->step_delta = 360; v->vol = 5600; v->vol_decay = 90; v->samples_left = 5200;
    } else if (id == SFX_CHECKPOINT) {
      v->kind = 2; v->step = 6200; v->step_delta = 220; v->vol = 6200; v->vol_decay = 55; v->samples_left = 9500;
    } else if (id == SFX_NEAR_MISS) {
      v->kind = 1; v->step = 34000; v->step_delta = -1800; v->vol = 4400; v->vol_decay = 110; v->samples_left = 3600;
    } else if (id == SFX_CRASH) {
      v->kind = 1; v->step = 9600; v->step_delta = -320; v->vol = 7800; v->vol_decay = 130; v->samples_left = 5500;
    } else if (id == SFX_FORK) {
      v->kind = 2; v->step = 5400; v->step_delta = 190; v->vol = 5800; v->vol_decay = 60; v->samples_left = 7200;
    } else if (id == SFX_MENU_OK) {
      v->kind = 2; v->step = 8200; v->step_delta = 210; v->vol = 4600; v->vol_decay = 140; v->samples_left = 2800;
    } else { /* SFX_MENU_MOVE */
      v->kind = 0; v->step = 7600; v->step_delta = 60; v->vol = 3200; v->vol_decay = 220; v->samples_left = 1400;
    }
  }
}

/* Advance tracker by one 16th-note row. */
static void ae_step_song_row(void) {
  int sid = clamp_i(g_ae.song_id, 0, NUM_SONGS - 1);
  int step_s = g_song_meta[sid * 4 + 0];
  int ord_off = g_song_meta[sid * 4 + 1];
  int ord_len = g_song_meta[sid * 4 + 2];
  int loop_i = g_song_meta[sid * 4 + 3];
  int pat_idx, row_off, ch;

  if (ord_len <= 0) return;
  if (g_ae.order_pos >= ord_len) g_ae.order_pos = loop_i;
  pat_idx = g_song_orders[ord_off + g_ae.order_pos];
  row_off = pat_idx * PAT_BYTES + g_ae.row_pos * (MUSIC_CHANS * 3);

  for (ch = 0; ch < MUSIC_CHANS; ++ch) {
    unsigned char note = g_song_pats[row_off + ch * 3 + 0];
    unsigned char inst = g_song_pats[row_off + ch * 3 + 1];
    unsigned char vol  = g_song_pats[row_off + ch * 3 + 2];
    struct MusicVoice* mv = &g_ae.mvoices[ch];
    if (note == 255) {
      if (mv->active) mv->env_ticks = 1;
    } else if (note > 0 && inst < NUM_INSTRUMENTS) {
      int base_note = g_inst_meta[inst * 6 + 4];
      int rel = clamp_i((int)note - base_note + 60, 0, 127);
      mv->active = 1;
      mv->inst = inst;
      mv->phase = 0;
      mv->step = g_note_step[rel];
      mv->vol = clamp_i((int)vol, 0, 63);
      mv->env_ticks = 0;
    }
  }

  g_ae.row_pos++;
  if (g_ae.row_pos >= 16) {
    g_ae.row_pos = 0;
    g_ae.order_pos++;
    if (g_ae.order_pos >= ord_len) g_ae.order_pos = loop_i;
  }
  g_ae.step_rem = step_s;
}

/* Render AUDIO_CHUNK 16-bit PCM samples into out_buf (used by audio process & host tests). */
void audio_render_chunk(short* out_buf, int count) {
  int i, ch;
  int* mix = g_ae.mix_buf;

  for (i = 0; i < count; ++i) mix[i] = 0;

  if (g_ae.muted) {
    for (i = 0; i < count; ++i) out_buf[i] = 0;
    return;
  }

  /* 1. Music Tracker (6 sample-playback channels, stepped cleanly across sub-blocks) */
  if (g_ae.bank_loaded) {
    int done = 0;
    while (done < count) {
      int n;
      if (g_ae.step_rem <= 0) ae_step_song_row();
      n = count - done;
      if (n > g_ae.step_rem) n = g_ae.step_rem;
      if (n <= 0) break;

      for (ch = 0; ch < MUSIC_CHANS; ++ch) {
        struct MusicVoice* mv = &g_ae.mvoices[ch];
        int off, len, ls, le;
        int rem = n, pos = done;
        if (!mv->active || mv->vol <= 0) continue;
        off = g_inst_meta[mv->inst * 6 + 0];
        len = g_inst_meta[mv->inst * 6 + 1];
        ls  = g_inst_meta[mv->inst * 6 + 2];
        le  = g_inst_meta[mv->inst * 6 + 3];

        while (rem > 0 && mv->active) {
          int end_idx = (le > ls) ? le : len;
          int avail = ((end_idx << 16) - mv->phase + mv->step - 1) / mv->step;
          int run = rem;
          if (avail <= 0) {
            if (le > ls) {
              mv->phase -= ((le - ls) << 16);
              continue;
            } else {
              mv->active = 0;
              break;
            }
          }
          if (run > avail) run = avail;
          mv->phase = audio_mix_voice_asm(mix + pos, g_ae.bank + off,
                                          &g_mulaw_vol[mv->vol << 8],
                                          run, mv->phase, mv->step);
          pos += run;
          rem -= run;
          if ((mv->phase >> 16) >= end_idx) {
            if (le > ls) {
              mv->phase -= ((le - ls) << 16);
            } else {
              mv->active = 0;
            }
          }
        }
      }

      done += n;
      g_ae.step_rem -= n;
    }
    /* Smooth ~40 ms release ramp for released music notes (eliminates click pops!) */
    for (ch = 0; ch < MUSIC_CHANS; ++ch) {
      struct MusicVoice* mv = &g_ae.mvoices[ch];
      if (mv->active && mv->env_ticks > 0) {
        mv->vol -= 14;
        if (mv->vol <= 0) {
          mv->vol = 0;
          mv->active = 0;
          mv->env_ticks = 0;
        }
      }
    }
  }

  /* 2. Real-Time Automotive DSP (V10 Engine + 6-Gear Cut + 3x Turbo Whistle + Screech + Gravel) */
  if (g_ae.eng_active) {
    int rpm;
    int eng_step, eng_vol, turbo_step, screech_vol, gravel_vol;
    int ep, tp, slp, glp;
    unsigned lfsr;
    g_ae.eng_rpm_smooth += (g_ae.eng_rpm - g_ae.eng_rpm_smooth) >> 2;
    rpm = g_ae.eng_rpm_smooth;
    /* Map RPM (2000..9800) to fundamental ~52 Hz .. 245 Hz (256-entry wavetable @ 25 kHz) */
    eng_step = 32000 + ((rpm - 1800) * 18);
    eng_vol = 20 + (g_ae.eng_speed / 1200); /* Smoothly swells with throttle/speed */
    if (eng_vol > 52) eng_vol = 52;
    if (g_ae.eng_shift_cut > 0) {
      eng_vol >>= 1; /* Crisp ~50 ms 6-gear upshift ignition cut! */
      g_ae.eng_shift_cut--;
    }
    turbo_step = 780000 + rpm * 96; /* 3x higher genuine twin-turbo spool whistle! */
    screech_vol = g_ae.eng_drift > 0 ? (1100 + g_ae.eng_drift * 550) : 0;
    gravel_vol = g_ae.eng_offroad ? 1500 : 0;
    ep = g_ae.eng_phase;
    tp = g_ae.turbo_phase;
    lfsr = g_ae.noise_lfsr;
    slp = g_ae.screech_lp;
    glp = g_ae.gravel_lp;
    for (i = 0; i < count; ++i) {
      int idx = (ep >> 16) & 255;
      int s = (g_engine_wave[idx] * eng_vol) >> 7;
      ep += eng_step;

      /* High-frequency turbocharger whistle during boost surge */
      if (g_ae.eng_boost > 0) {
        int tidx = (tp >> 16) & 255;
        int tw = g_sin_lut[(tidx << 2) & TRIG_MASK] >> 6;
        s += (tw * (12 + g_ae.eng_boost * 6)) >> 5;
        tp += turbo_step;
      }

      /* Tire screech & offroad gravel noise */
      if (screech_vol > 0 || gravel_vol > 0) {
        int bit = ((lfsr >> 0) ^ (lfsr >> 2) ^ (lfsr >> 3) ^ (lfsr >> 5)) & 1;
        int raw_n;
        lfsr = (lfsr >> 1) | ((unsigned)bit << 15);
        raw_n = ((int)(lfsr & 0xFF) - 128);
        if (screech_vol > 0) {
          /* High-pitched resonant tire squeal */
          int hp = raw_n - slp;
          slp += (raw_n - slp) >> 2;
          s += (hp * screech_vol) >> 8;
        }
        if (gravel_vol > 0) {
          /* Low-passed gravel thump */
          glp += (raw_n - glp) >> 3;
          s += (glp * gravel_vol) >> 7;
        }
      }
      mix[i] += s;
    }
    g_ae.eng_phase = ep & 0x00FFFFFF;
    g_ae.turbo_phase = tp & 0x00FFFFFF;
    g_ae.noise_lfsr = lfsr;
    g_ae.screech_lp = slp;
    g_ae.gravel_lp = glp;
  }

  /* 3. 4-Voice Polyphonic Arcade SFX */
  for (ch = 0; ch < SFX_VOICES; ++ch) {
    struct SfxVoice* v = &g_ae.sfx[ch];
    int run;
    if (!v->active) continue;
    run = count < v->samples_left ? count : v->samples_left;
    for (i = 0; i < run; ++i) {
      int smp;
      if (v->kind == 1) {
        /* Pitched sample-and-hold LFSR noise (boost whoosh, near-miss Doppler, crash rumble!) */
        if (v->phase >= 65536) {
          v->phase &= 65535;
          {
            int bit = ((g_ae.noise_lfsr >> 0) ^ (g_ae.noise_lfsr >> 2) ^ (g_ae.noise_lfsr >> 3)) & 1;
            g_ae.noise_lfsr = (g_ae.noise_lfsr >> 1) | ((unsigned)bit << 15);
            v->hold_smp = ((int)(g_ae.noise_lfsr & 0xFF) - 128);
          }
        }
        smp = (v->hold_smp * v->vol) >> 7;
      } else if (v->kind == 2) {
        /* Bright fifth chord for triumphant chimes! */
        int p1 = (v->phase >> 8) & TRIG_MASK;
        int p2 = ((v->phase * 3) >> 9) & TRIG_MASK;
        smp = (((g_sin_lut[p1] + (g_sin_lut[p2] >> 1)) >> 10) * v->vol) >> 7;
      } else {
        int p1 = (v->phase >> 8) & TRIG_MASK;
        smp = ((g_sin_lut[p1] >> 9) * v->vol) >> 7;
      }
      mix[i] += smp;
      v->phase += v->step;
    }
    v->step += v->step_delta;
    if (v->step < 400) v->step = 400;
    v->vol -= v->vol_decay;
    v->samples_left -= run;
    if (v->samples_left <= 0 || v->vol <= 0) v->active = 0;
  }

  /* 4. Tunnel-Aware Comb Reverb + 16-bit Clamping */
  g_ae.reverb_state[3] = g_ae.eng_tunnel ? 2 : 4;
  audio_reverb_asm(mix, out_buf, count, g_ae.reverb_buf, g_ae.reverb_state);
}

#ifdef HOST_TEST

void audio_host_init(unsigned char* bank_ptr) { ae_init_state(bank_ptr); }
void audio_start(int silent) { (void)silent; }
void audio_stop(void) {}
void audio_set_song(int song_id) { g_ae.song_id = song_id; g_ae.order_pos = 0; g_ae.row_pos = 0; g_ae.step_rem = 0; }
void audio_play_sfx(int sfx_id) { ae_trigger_sfx(sfx_id); }
void audio_set_mute(int muted) { g_ae.muted = muted; }
void audio_update_engine(int rpm, int speed, int gear, int drift_tier, int boost, int offroad, int tunnel, int active) {
  static int s_host_gear = 1;
  if (active && gear > s_host_gear) g_ae.eng_shift_cut = 5;
  s_host_gear = gear;
  g_ae.eng_rpm = rpm; g_ae.eng_speed = speed; g_ae.eng_drift = drift_tier;
  g_ae.eng_boost = boost; g_ae.eng_offroad = offroad; g_ae.eng_tunnel = tunnel; g_ae.eng_active = active;
}
void audio_heartbeat(unsigned vga_frame) { (void)vga_frame; }

#else

static int g_audio_pipe_w = -1;
static int g_audio_child = -1;
static volatile int g_audio_term = 0;

static void audio_sigterm_handler(int sig) {
  (void)sig;
  g_audio_term = 1;
  sigreturn(0);
}

static void send_cmd4(unsigned char b0, unsigned char b1, unsigned char b2, unsigned char b3) {
  unsigned char pkt[4];
  if (g_audio_pipe_w < 0) return;
  pkt[0] = b0; pkt[1] = b1; pkt[2] = b2; pkt[3] = b3;
  if (write(g_audio_pipe_w, pkt, 4) < 0) {
    close(g_audio_pipe_w);
    g_audio_pipe_w = -1;
  }
}

static void audio_child_main(int pipe_r) {
  unsigned char* bank = NULL;
  int fd;
  unsigned last_hb = get_vga_frame_counter();
  int quiet_ticks = 0;

  /* Pin audio synthesizer to Core 3 (leaves Cores 0-2 free for 3D rendering!). */
  if (pin_core(3) < 0) pin_core(-1);
  register_handler(SIGNAL_TERMINATE, (void*)audio_sigterm_handler);

  if (audio_open() < 0) {
    close(pipe_r);
    exit(0);
  }

  /* Map pre-synthesized 25 kHz instrument sample bank (music.dat). */
  fd = open_existing("/overdrive/music.dat");
  if (fd < 0) fd = open_existing("music.dat");
  if (fd >= 0) {
    void* m = (void*)mmap(MUSIC_DAT_BYTES, fd, 0, MMAP_READ);
    close(fd);
    if ((int)m != -1 && m != NULL) bank = (unsigned char*)m;
  }

  ae_init_state(bank);

  while (!g_audio_term) {
    /* Drain all pending 4-byte command packets non-blockingly */
    int avail = fd_bytes_available(pipe_r);
    while (avail >= 4) {
      unsigned char pkt[4];
      if (read(pipe_r, pkt, 4) != 4) break;
      avail -= 4;
      if (pkt[0] == ACMD_QUIT) {
        g_audio_term = 1;
        break;
      } else if (pkt[0] == ACMD_SONG) {
        g_ae.song_id = pkt[1];
        g_ae.order_pos = 0;
        g_ae.row_pos = 0;
        g_ae.step_rem = 0;
      } else if (pkt[0] == ACMD_SFX) {
        ae_trigger_sfx(pkt[1]);
      } else if (pkt[0] == ACMD_MUTE) {
        g_ae.muted = pkt[1];
      } else if (pkt[0] == ACMD_ENGINE) {
        g_ae.eng_rpm = ((int)pkt[1]) * 40;
        g_ae.eng_speed = ((int)pkt[2]) * 160;
        g_ae.eng_drift = pkt[3] & 3;
        g_ae.eng_boost = (pkt[3] >> 2) & 3;
        g_ae.eng_offroad = (pkt[3] >> 4) & 1;
        g_ae.eng_tunnel = (pkt[3] >> 5) & 1;
        g_ae.eng_active = (pkt[3] >> 6) & 1;
        if (pkt[3] & 0x80) g_ae.eng_shift_cut = 5;
      } else if (pkt[0] == ACMD_HEARTBEAT) {
        last_hb = get_vga_frame_counter();
        quiet_ticks = 0;
      }
    }
    if (g_audio_term) break;

    /* Watchdog: exit cleanly if parent died without sending ACMD_QUIT */
    {
      unsigned now = get_vga_frame_counter();
      if ((int)(now - last_hb) > 240) {
        quiet_ticks++;
        if (quiet_ticks > 30) break;
      }
    }

    /* Keep ~100 ms buffered in the 16 KiB hardware PCM ring */
    {
      int buf_b = audio_buffered();
      if (buf_b < 0) break;
      if (buf_b < TARGET_BUF_BYTES) {
        audio_render_chunk(g_ae.out_buf, AUDIO_CHUNK);
        audio_write(g_ae.out_buf, AUDIO_CHUNK * 2);
      } else {
        sleep(1);
      }
    }
  }

  audio_close();
  close(pipe_r);
  exit(0);
}

void audio_start(int silent) {
  int fds[2];
  int child;
  g_audio_pipe_w = -1;
  g_audio_child = -1;
  if (silent) return;
  if (pipe(fds) < 0) return;
  child = fork();
  if (child == 0) {
    close(fds[1]);
    audio_child_main(fds[0]);
    exit(0);
  }
  close(fds[0]);
  if (child < 0) {
    close(fds[1]);
    return;
  }
  g_audio_pipe_w = fds[1];
  g_audio_child = child;
}

void audio_stop(void) {
  if (g_audio_pipe_w >= 0) {
    send_cmd4(ACMD_QUIT, 0, 0, 0);
    close(g_audio_pipe_w);
    g_audio_pipe_w = -1;
  }
  if (g_audio_child >= 0) {
    signal_child(g_audio_child, SIGNAL_TERMINATE);
    wait_child(g_audio_child);
    g_audio_child = -1;
  }
}

void audio_set_song(int song_id) {
  send_cmd4(ACMD_SONG, (unsigned char)clamp_i(song_id, 0, NUM_SONGS - 1), 0, 0);
}

void audio_play_sfx(int sfx_id) {
  send_cmd4(ACMD_SFX, (unsigned char)sfx_id, 0, 0);
}

void audio_set_mute(int muted) {
  send_cmd4(ACMD_MUTE, (unsigned char)(muted ? 1 : 0), 0, 0);
}

void audio_update_engine(int rpm, int speed, int gear, int drift_tier, int boost, int offroad, int tunnel, int active) {
  static int s_last_gear = 1;
  static unsigned char s_last_b1 = 255, s_last_b2 = 255, s_last_b3 = 255;
  int upshift = (active && gear > s_last_gear) ? 1 : 0;
  unsigned char b1 = (unsigned char)clamp_i(rpm / 40, 0, 255);
  unsigned char b2 = (unsigned char)clamp_i(speed / 160, 0, 255);
  unsigned char b3 = (unsigned char)((drift_tier & 3) | ((boost & 3) << 2) |
                                     ((offroad ? 1 : 0) << 4) | ((tunnel ? 1 : 0) << 5) |
                                     ((active ? 1 : 0) << 6) | (upshift << 7));
  s_last_gear = gear;
  if (!upshift && b1 == s_last_b1 && b2 == s_last_b2 && b3 == s_last_b3) return;
  s_last_b1 = b1; s_last_b2 = b2; s_last_b3 = b3;
  send_cmd4(ACMD_ENGINE, b1, b2, b3);
}

void audio_heartbeat(unsigned vga_frame) {
  send_cmd4(ACMD_HEARTBEAT, (unsigned char)(vga_frame & 0xFF), 0, 0);
}

#endif
