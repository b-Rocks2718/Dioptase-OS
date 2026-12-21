/* User-mode one-shot sampler and score. The guest produces signed 16-bit mono
   at 25 kHz. The kernel owns the device ring. No worker or raw MMIO is needed. */
#include "duel.h"
#include "atlas.h"
#include "music.h"
#ifndef HOST
#include "../crt/sys.h"
#endif

#define SAMPLE_RATE 25000
#define VOICES 10
#define ECHO 5321
#define UNITY 4096
#define BLOCK 512
/* The full emulator consumes audio in batches. Leave two extra 10 ms
   batches beyond the 70 ms that occasionally ran dry during a clash. */
#define LEAD (SAMPLE_RATE*90/1000)
#define SAVE_LEAD (SAMPLE_RATE/5)  /* 200 ms covers the first-file allocation on SD1. */

/* A nonzero remaining length owns a private Q12 playback cursor. */
struct Voice {
    short *pcm;
    int pos;
    int end;
    int step;
    int volume;
};

static const int starts[]={ SAMPLES };
static const int ratios[]={ PITCHES };
static struct Voice voices[VOICES];
static short *bank;
static int delay[ECHO];
static int cursor;
static int measure;
static int until;
static int tune=-1;
static int danger;
static int accents;
static int melody;

/* Point the bank into the lifetime-long read-only file mapping. */
void score_init(unsigned char *data) {
    bank=(short *)(data+WAVES);
}

/* Because each voice belongs to a part, a new note damps its predecessor.
   Dedicated effects voices keep a parry audible over a simultaneous drum. */
static void note(int channel, int instrument, int semitones, int volume) {
    struct Voice *v=&voices[channel];
    v->pcm=bank+starts[instrument];
    v->pos=0;
    v->end=(starts[instrument+1]-starts[instrument])*UNITY;
    v->step=ratios[between(semitones,-24,24)+24];
    v->volume=volume;
}

/* Preserve a final resonant tail while cutting the beat on a scene change. */
void score_scene(int index, int pressure) {
    danger=pressure;
    if (index==tune) return;
    tune=index;
    measure=0;
    until=0;
    for (int i=0;i<7;i++) voices[i].end=0;
}

/* Stagger closely spaced sounds and vary the pitch of repeated cuts. */
void cue(int bits) {
    static const int gains[]={49,81,61,39,125,115,81,68,102,112,78};
    for (int i=0;i<CUES;i++) if (bits & (1<<i)) {
        int pitch=(i==STEEL || i==WHOOSH || i==BLOW) ? accents%5-2 : 0;
        note(7+accents%3,i,pitch,gains[i]);
        accents=(accents+1)%15;
    }
}

/* Eighth-note phrases for the title, the five masks and the closing reprise.
   Each eight-bar cycle varies the answer, bass pedal and drum orchestration.
   The faster drum counter-rhythm enters at half health without resetting phase. */
static void beat(void) {
    static const int bpm[7]={76,114,96,133,118,142,82};
    static const int tonic[7]={0,0,-5,3,-2,0,0};
    static const int theme[7][16]={
        {12,14,15,19,22,19,15,14, 12,7,10,14,15,14,10,7},
        {0,7,12,14,15,14,12,7, 3,10,12,19,15,14,12,7},
        {0,1,7,8,7,1,0,7, -4,0,3,7,12,8,7,3},
        {12,7,0,7,10,14,17,19, 15,10,7,3,7,14,12,10},
        {0,7,12,16,14,7,4,7, 5,12,17,19,16,14,12,7},
        {0,7,13,12,7,8,12,15, 8,3,7,12,15,13,12,7},
        {12,14,16,19,21,19,16,14, 12,9,7,4,7,9,14,12}
    };
    static const int bass[8]={0,0,-4,-5,0,-2,-5,-5};
    static const int lead[8]={0,4,3,1,0,2,5,7};
    int bar=(measure/8)%8;
    int n=measure%8;
    int key=tonic[tune];
    int calm=!tune || tune==6;
    int pitch=theme[tune][(measure+(bar>=4 ? 8 : 0))%16]+key;
    int root=bass[bar]+key;
    if (n==0 || (n==5 && !calm))
        note(0,BASS,root-12,calm ? 29 : 51);
    if ((n%2==0 || (!calm && (bar%2 || danger))) && n!=6)
        note(1+(melody++%2),PLUCK,pitch, n%2 ? 27 : 45);
    if (n==0 || n==4 || (bar%2 && n==7)) {
        int k=lead[bar]+(n==4 ? 2 : n==7 ? 1 : 0);
        note(3,bar==3 || bar==7 ? BOWL : FLUTE,theme[tune][k]+key-12,calm ? 48 : 33);
    }
    if (calm) {
        if (bar%2==0 && !n) note(4,BOWL,pitch-12,27);
        if (n==0 && bar%4==0) note(5,DRUM,-6,35);
    } else {
        if (n==0 || n==4 || (n==3 && (danger || bar%2)) || (n==7 && bar%2))
            note(4,DRUM,n ? -2 : -5,n ? 56 : 77);
        if (n==2 || n==6 || (danger && (n==7 || n==1)))
            note(5,n%2 ? DRUM : RIM,n%2 ? 5 : -4,n%2 ? 47 : 35);
        if (n%2 || danger) note(6,HAT,n%2 ? 0 : 5,16);
    }
    measure=(measure+1)%64;
    until=30*SAMPLE_RATE/bpm[tune];
}

/* Work a voice at a time for TLB locality. Split at exact note boundaries
   so device polling jitter does not advance or retard the score. */
void mix_pcm(short *out, int count) {
    static int sum[BLOCK];
    while (count>0) {
        if (!until) beat();
        int n=between(count,1,BLOCK);
        if (n>until) n=until;
        for (int j=0;j<n;j++) sum[j]=0;
        for (int i=0;i<VOICES;i++) {
            struct Voice *v=&voices[i];
            int p=v->pos;
            int end=v->end;
            int step=v->step;
            int volume=v->volume;
            short *sample=v->pcm;
            for (int j=0;j<n && p<end;j++) {
                int value=sample[p>>12];
                sum[j]+=value*volume;
                p+=step;
            }
            v->pos=p;
        }
        for (int j=0;j<n;j++) {
            int dry=sum[j]>>8;
            int val=dry+(delay[cursor]>>2);
            delay[cursor]=val;
            if (++cursor>=ECHO) cursor=0;
            *out++=(short)between(val,-32767,32767);
        }
        count-=n;
        until-=n;
    }
}

#ifndef HOST
static int owns;
static short buf[BLOCK];

/* Playback is optional. A failed claim leaves another application's sound alone. */
int sound_on(int enable) {
    if (enable && !owns) {
        owns=audio_open()==0;
        /* Cues triggered while muted must not sound on the next unmute. */
        for (int i=0;i<VOICES;i++) voices[i].end=0;
        for (int i=0;i<ECHO;i++) delay[i]=0;
        until=0;
    }
    if (!enable && owns) {
        audio_close();
        owns=0;
    }
    return owns;
}

/* Keep about 90 ms of latency in the documented 16 KiB ring. Only this
   process produces audio, so room measured before mixing cannot shrink.
   If the owner is ever lost, gameplay continues in the muted state. */
int sound_pump(int saving) {
    if (!owns) return 0;
    int ready=audio_buffered();
    if (ready<0) { return sound_on(0); }
    int left=(saving ? SAVE_LEAD : LEAD)-ready/2;
    while (left>0) {
        int n=between(left,1,BLOCK);
        mix_pcm(buf,n);
        if (audio_write(buf,n*2)!=n*2) { return sound_on(0); }
        left-=n;
    }
    return 1;
}
#endif
