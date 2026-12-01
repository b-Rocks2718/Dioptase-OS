/* User-mode sound board. The printed score and struck-metal samples live in
   the game ELF. Only this foreground process claims the PCM device. All ring
   ownership and byte counts go through the audio traps in docs/syscalls.md. */
#include "../crt/sys.h"
#include "hadal.h"
#include "cabinet.h"
#include "sounds.h"

#define CHUNK 384
#define QUEUE_BYTES 2432

extern const signed char groove[MUSIC_SAMPLES];
extern const signed char undertow[DEEP_SAMPLES];
extern const signed char salvage[SALVAGE_SAMPLES];
extern const signed char bellows[BELLOWS_SAMPLES];
extern const signed char strikes[STRIKE_SAMPLES];

/* Each voice can change playback rate without changing the other coils or the music. */
struct Voice {
    int pos;
    int end;
    int step;
    int gain;
};

static struct Voice voices[3];
static int next_voice;
static int music_pos;
static int enabled;
static int wanted_deck;
static int playing_deck;
static int music_gain=80;
static short pending[CHUNK];
static int pending_at;
static int pending_end;

/* The pause sheet reflects the actual claim, including release after a device error. */
int sound_enabled(void){ return enabled; }

/* Start or release the device, also dropping unpublished samples on a mute. */
int sound_enable(int on){
    if (on == enabled) return enabled;
    if (on && audio_open() < 0) return 0;
    if (!on) audio_close();
    enabled = on;
    pending_at = 0;
    pending_end = 0;
    for (int i = 0; i < 3; ++i) voices[i].pos = voices[i].end;
    return enabled;
}

/* Interleave short coil samples round-robin; pitch is in Q8 source samples per DAC sample. */
static void strike(int offset, int length, int step, int gain){
    struct Voice *v = &voices[next_voice];
    next_voice = (next_voice+1) % 3;
    v->pos = offset*256;
    v->end = (offset+length)*256;
    v->step = step;
    v->gain = gain;
}

/* Large bell intervals mark orders and jackpots; a flipper's dry clack remains distinct. */
void sound_event(int event, int pitch){
    if (!enabled) return;
    switch (event){
        case FLIP_SOUND: strike(FLIP_AT,FLIP_LEN,128,98); break;
        case LAUNCH: strike(SPRING_AT,SPRING_LEN,128,122); break;
        case PING: strike(BELL_AT,BELL_LEN,114+pitch*20,147); break;
        case SWEEP_HIT: case BLOOM: strike(CHIME_AT,CHIME_LEN,150,141); break;
        case DOG_DOWN: case KEY_STRIKE: strike(METAL_AT,METAL_LEN,175,142); break;
        case HATCH_OPEN: case IRIS_OPEN: strike(CHIME_AT,CHIME_LEN,155,149); break;
        case VENT_HIT: strike(METAL_AT,METAL_LEN,134,133); break;
        case CAUGHT: case SHOVE: strike(KICK_AT,KICK_LEN,121,132); break;
        case TILTED: case TILT_WARN: strike(BUZZ_AT,BUZZ_LEN,108,104); break;
        case BALL_LOST: strike(DRAIN_AT,DRAIN_LEN,110,134); break;
        case LOCK_BALL: strike(DIVE_AT,DIVE_LEN,108,137); break;
        case MULTIBALL: case JACKPOT: strike(PEARL_AT,PEARL_LEN,128,139); break;
        case FLOW_LIT: strike(BELL_AT,BELL_LEN,169,102); break;
        case BELL_ABOARD: case LENS_ABOARD: case ADD_BALL: case BELL_RESCUE:
        case SKILL: case ORDER_UP: case BALL_SAVED: strike(CHIME_AT,CHIME_LEN,128,125); break;
    }
}

/* The new deck takes over its own downbeat after the previous cue fades out. */
void sound_scene(int deck){ wanted_deck=deck; }

/* Upsample the music 2:1 at the documented 25,000 Hz, mix the coils, then saturate. */
static void synth(int count){
    if (!music_gain && wanted_deck!=playing_deck){
        music_pos=0;
        playing_deck=wanted_deck;
    }
    const signed char *track=groove;
    int length=MUSIC_SAMPLES;
    if (playing_deck==WRECK){ track=salvage; length=SALVAGE_SAMPLES; }
    if (playing_deck==GARDEN){ track=bellows; length=BELLOWS_SAMPLES; }
    if (playing_deck==VAULT){ track=undertow; length=DEEP_SAMPLES; }
    int goal=playing_deck==wanted_deck ? 80 : 0;
    for (int i = 0; i < count; ++i){
        if (!(i&7) && music_gain!=goal) music_gain += music_gain<goal ? 1 : -1;
        int j = music_pos/2;
        int sample = track[j]*music_gain;
        if (music_pos & 1){
            int next = j+1 == length ? 0 : j+1;
            sample = (track[j]+track[next])*music_gain/2;
        }
        if (++music_pos == length*2) music_pos=0;
        for (int ch = 0; ch < 3; ++ch){
            struct Voice *v = &voices[ch];
            if (v->pos < v->end){
                sample += strikes[v->pos/256]*v->gain;
                v->pos += v->step;
            }
        }
        if (sample > 32767) sample = 32767;
        if (sample < -32768) sample = -32768;
        pending[i] = sample;
    }
}

/* A short write leaves its uncommitted suffix queued for the
   next call, keeping notes continuous even when the device accepts a prefix. */
static void refill(int target){
    if (!enabled) return;
    int queued = audio_buffered();
    if (queued < 0){ sound_enable(0); return; }
    int need = (target - queued) / 2;
    while (need > 0){
        if (pending_at == pending_end){
            pending_at = 0;
            pending_end = need < CHUNK ? need : CHUNK;
            synth(pending_end);
        }
        int written = audio_write(pending+pending_at, (pending_end-pending_at)*2);
        if (written < 0){ sound_enable(0); return; }
        if (!written) break;
        pending_at += written/2;
        need -= written/2;
    }
}

/* Keep normal button-to-coil latency short while the table is in motion. */
void sound_pump(void){ refill(QUEUE_BYTES); }

/* A full plate change can fault in new ROM pages. Cover that transfer with queued music. */
void sound_bridge(void){ refill(6144); }
