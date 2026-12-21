#ifndef SILK_MUSIC_H
#define SILK_MUSIC_H
/* The foreground game owns the sequencer. Its only clock is PCM consumption. */
void score_init(unsigned char *data);
void score_scene(int index, int pressure);
void cue(int bits);
void mix_pcm(short *out, int count);
int sound_on(int enable);
int sound_pump(int saving);
#endif
